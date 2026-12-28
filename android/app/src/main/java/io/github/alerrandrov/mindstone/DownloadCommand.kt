package io.github.alerrandrov.mindstone

import java.io.File
import java.io.IOException
import java.net.URLDecoder

/** `wget` and `curl` in the terminal: what they do most, spelled as on a PC. */
class DownloadCommand private constructor(
    private val url: String,
    private val method: String,
    private val headers: Array<String>,
    private val body: String,
    private val file: String?,
    /** The file's name came from the address, so one that is there stays. */
    private val named: Boolean,
) {
    /** Slow. [resolve] turns a name into a file, or refuses it. Returns what to show; what went wrong is a [ProjectException]. */
    fun run(exchange: HttpExchange, resolve: (String) -> File): String {
        val target = file?.let(resolve)
        if (target != null && named && target.exists()) {
            throw ProjectException("${target.name} já existe; para trocá-lo, use wget -O ${target.name} LINK, ou outro nome depois de -O")
        }
        if (target?.isDirectory == true) throw ProjectException("${target.name} é uma pasta")
        val answer = exchange.run(method, url, headers, body.toByteArray())
        if (answer.error.isNotEmpty()) throw ProjectException(answer.error)
        val fine = answer.status in 200..299
        if (target != null) {
            if (!fine) throw ProjectException("o site respondeu ${answer.status}")
            save(target, answer.body)
            return Transcript.green("${target.name}: ${answer.body.size} bytes") + "\n"
        }
        if (method == "HEAD") {
            return "${answer.status}\n" + answer.headers.asList().chunked(2).joinToString("") { (name, value) -> "$name: $value\n" }
        }
        if (0 in answer.body) throw ProjectException("a resposta não é um texto; use curl -o ARQUIVO LINK para guardá-la")
        val end = if (fine) "" else Transcript.dim("[o site respondeu ${answer.status}]") + "\n"
        return shown(answer.body.toString(Charsets.UTF_8)) + end
    }

    private fun shown(text: String): String {
        if (text.isEmpty()) return ""
        val part = text.take(MAX_CHARS).lineSequence().take(MAX_LINES).joinToString("\n")
        val cut = if (part.length < text.length - 1) "\n" + Transcript.dim("… só o começo; use curl -o ARQUIVO LINK para guardar tudo") else ""
        return part.removeSuffix("\n") + cut + "\n"
    }

    private fun save(target: File, data: ByteArray) {
        val aside = File(target.parentFile, ".${target.name}.part")
        try {
            aside.writeBytes(data)
            if (!aside.renameTo(target)) throw IOException()
        } catch (e: IOException) {
            aside.delete()
            throw ProjectException("não foi possível gravar ${target.name}")
        }
    }

    companion object {
        /** What the terminal can hold without getting slow. */
        private const val MAX_LINES = 1_000
        private const val MAX_CHARS = 100_000
        private val METHODS = listOf("GET", "HEAD", "POST", "PUT", "PATCH", "DELETE")
        private val HEADER = Regex("""([!#$%&'*+.^_`|~0-9A-Za-z-]+):\s*([ -~]*)""")
        private val ADDRESS = Regex("""https://[^/?#@"\\`<>]+([/?#][!-~]*)?""", RegexOption.IGNORE_CASE)

        val HELP = """
            |  wget LINK [-O ARQUIVO]    baixa um arquivo para a pasta atual
            |  curl LINK [-o ARQUIVO]    mostra a resposta de um site, ou guarda num arquivo
            |       -X MÉTODO  -H "NOME: VALOR"  -d TEXTO  -I (só os cabeçalhos)
            |""".trimMargin()

        /** [args] without the command's [name]. What it does not know is a [ProjectException] with the help. */
        fun parse(name: String, args: List<String>): DownloadCommand {
            fun unknown(): Nothing = throw ProjectException("Aqui o wget e o curl têm só isto:\n$HELP".trimEnd())
            if (args.any { it == "|" || it.startsWith(">") }) {
                throw ProjectException("a resposta não vai para outro comando; guarde-a com curl -o ARQUIVO LINK e use o arquivo")
            }
            val wget = name == "wget"
            var url: String? = null
            var method: String? = null
            var file: String? = null
            var body: String? = null
            var remoteName = wget
            val headers = mutableListOf<String>()
            val left = ArrayDeque(args)
            while (left.isNotEmpty()) {
                val word = left.removeFirst()
                fun value() = left.removeFirstOrNull() ?: unknown()
                when {
                    !word.startsWith("-") -> if (url == null) url = word else unknown()
                    word == if (wget) "-O" else "-o" -> file = value()
                    wget -> if (word != "-q") unknown()
                    word == "-O" -> remoteName = true
                    word == "-I" -> method = "HEAD"
                    word == "-X" -> method = value().uppercase().takeIf { it in METHODS } ?: unknown()
                    word == "-d" -> body = value().takeIf { !it.startsWith("@") } ?: unknown()
                    word == "-H" -> headers += (HEADER.matchEntire(value()) ?: unknown()).destructured.toList()
                    !word.drop(1).all { it in "fsSL" } || word.length < 2 -> unknown()  // these are how it already works
                }
            }
            val address = url ?: unknown()
            if (!ADDRESS.matches(address)) throw ProjectException("o link precisa começar com https:// e não ter espaços nem acentos: $address")
            if (body != null) {
                if (method == "GET" || method == "HEAD") unknown()
                if (headers.filterIndexed { i, _ -> i % 2 == 0 }.none { it.equals("Content-Type", ignoreCase = true) }) {
                    headers += listOf("Content-Type", "application/x-www-form-urlencoded")
                }
            }
            val named = file == null && remoteName
            return DownloadCommand(address, method ?: if (body != null) "POST" else "GET", headers.toTypedArray(), body.orEmpty(),
                if (named) nameIn(address) else file, named && wget)
        }

        private fun nameIn(url: String): String {
            val path = url.substring(8).substringBefore('?').substringBefore('#')
            val last = path.substringAfter('/', "").substringAfterLast('/')
            val name = try { URLDecoder.decode(last.replace("+", "%2B"), "UTF-8") } catch (e: IllegalArgumentException) { "." }
            if (name.startsWith(".") || name.any { it == '/' || it == '\\' || it < ' ' }) {
                throw ProjectException("o link não termina com o nome de um arquivo; diga um com -O")
            }
            return name.ifEmpty { "index.html" }
        }
    }
}
