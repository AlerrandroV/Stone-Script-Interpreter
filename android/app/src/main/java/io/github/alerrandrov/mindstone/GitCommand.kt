package io.github.alerrandrov.mindstone

import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

/** `git` in the terminal: the Versões screen in a few commands, spelled as on a PC. */
sealed interface GitCommand {
    data object Status : GitCommand
    data class Diff(val path: String?) : GitCommand
    data object Log : GitCommand
    data class Commit(val message: String) : GitCommand
    data class Restore(val path: String) : GitCommand
    data class Unknown(val message: String) : GitCommand

    /** Slow. [relative] turns a path typed in the terminal into one of the project. Returns what to show. */
    fun run(versions: Versions, relative: (String) -> String): String = buildString {
        fun line(text: String) = append(text).append('\n')
        when (val command = this@GitCommand) {
            Status -> {
                val changes = versions.changes()
                if (changes.isEmpty()) line("nenhuma mudança desde a última versão")
                for (c in changes) line(when (c.kind) {
                    'N' -> Transcript.green("novo:    ${c.path}")
                    'D' -> Transcript.red("apagado: ${c.path}")
                    else -> "mudou:   ${c.path}"
                })
            }
            is Diff -> {
                val paths = command.path?.let { listOf(relative(it)) } ?: versions.changes().map { it.path }.filter { !it.endsWith("/") }
                var left = MAX_LINES
                for (path in paths) {
                    if (left <= 0) {
                        line(Transcript.dim("… há mais mudanças; use git diff ARQUIVO"))
                        break
                    }
                    val diff = versions.diff(null, path)
                    if (diff.lines.isEmpty() && !diff.binary) continue
                    line(Transcript.dim("── $path"))
                    if (diff.binary) line("não é texto, ou é grande demais")
                    for (l in diff.lines.take(left)) line(when (l.kind) {
                        '+' -> Transcript.green("+ ${l.text}")
                        '-' -> Transcript.red("- ${l.text}")
                        '@' -> Transcript.dim("@ linha ${l.new}")
                        else -> "  ${l.text}"
                    })
                    if (diff.cut || diff.lines.size > left) line(Transcript.dim("… só as primeiras linhas"))
                    left -= diff.lines.size
                }
                if (isEmpty()) line("nenhuma linha diferente")
            }
            Log -> {
                val history = versions.history()
                if (history.isEmpty()) line("nenhuma versão ainda")
                val day = SimpleDateFormat("dd/MM/yyyy HH:mm", Locale.ROOT)
                for (v in history) line("${v.id.take(7)}  ${day.format(Date(v.time * 1000))}  ${v.title}")
                if (history.size == Versions.PAGE) line(Transcript.dim("… as mais antigas estão em Versões, no menu do projeto"))
            }
            is Commit -> {
                val paths = versions.changes().map { it.path }
                if (paths.isEmpty()) throw ProjectException("nada mudou desde a última versão")
                val id = versions.save(paths, command.message)
                line(Transcript.green("versão ${id.take(7)} salva, com ${paths.size} arquivo(s)"))
            }
            is Restore -> {
                val path = relative(command.path)
                // As git does. In no version, it would be gone for good.
                if (versions.changes().any { it.path == path && it.kind == 'N' }) {
                    throw ProjectException("$path é novo e não está em nenhuma versão; para apagá-lo, use rm ${command.path}")
                }
                versions.discard(path)
                line(Transcript.green("$path está como na última versão"))
            }
            is Unknown -> throw ProjectException(command.message)
        }
    }

    companion object {
        /** Text the terminal can hold without getting slow. */
        private const val MAX_LINES = 1_000

        val HELP = """
            |  git status                mostra o que mudou desde a última versão
            |  git diff [ARQUIVO]        mostra as linhas que mudaram
            |  git log                   lista as versões, da mais nova à mais antiga
            |  git commit -m "TEXTO"     salva uma versão com tudo que mudou
            |  git restore ARQUIVO       desfaz as mudanças de um arquivo que já está numa versão
            |""".trimMargin()

        fun parse(args: List<String>): GitCommand {
            // "--" only says that what follows is a file.
            val dashes = args.indexOf("--")
            val rest = args.drop(1).toMutableList().apply { if (dashes == 1) removeAt(0) }
            val isFile = rest.size == 1 && (dashes == 1 || !rest[0].startsWith("-"))
            return when {
                args == listOf("status") -> Status
                args == listOf("log") -> Log
                args == listOf("diff") -> Diff(null)
                args.firstOrNull() == "diff" && isFile -> Diff(rest[0])
                args.firstOrNull() == "restore" && isFile -> Restore(rest[0])
                args.size == 3 && args[0] == "commit" && args[1] in listOf("-m", "-am") && args[2].isNotBlank() -> Commit(args[2])
                else -> Unknown("Aqui o git tem só estes comandos:\n$HELP")
            }
        }
    }
}
