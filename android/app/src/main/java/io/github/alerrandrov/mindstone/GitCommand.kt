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
    data object Push : GitCommand
    data object Pull : GitCommand

    /** The only one outside a project: it makes one of [repo], "ana/jogo". */
    data class Clone(val repo: String) : GitCommand
    data class Unknown(val message: String) : GitCommand

    /** Slow. [relative] turns a path typed in the terminal into one of the project. Returns what to show. */
    fun run(versions: Versions, remotes: Remotes, progress: GitProgress, relative: (String) -> String): String = buildString {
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
                        '@' -> Transcript.dim("@ linha ${maxOf(l.new, 1)}")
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
            Push -> {
                val n = connected(versions, remotes).toSend
                remotes.send(versions.project, progress)
                line(when (n) {
                    0 -> "nada para enviar: tudo o que está salvo já está no GitHub"
                    1 -> Transcript.green("1 versão enviada")
                    else -> Transcript.green("$n versões enviadas")
                })
            }
            Pull -> {
                connected(versions, remotes)
                val before = versions.history().firstOrNull()?.id
                val asked = remotes.receive(versions.project, emptyMap(), progress)
                if (asked.isNotEmpty()) {
                    throw ProjectException("nada mudou: aqui e no GitHub, os mesmos trechos são diferentes em\n" +
                        asked.joinToString("") { "  ${it.path}\n" } + "para escolher qual fica, abra Versões, no menu do projeto, e toque em Receber")
                }
                if (versions.history().firstOrNull()?.id == before) line("nada novo no GitHub")
                else line(Transcript.green("recebido: os arquivos do projeto estão atualizados"))
            }
            is Clone -> line(download(remotes, progress))
            is Unknown -> throw ProjectException(command.message)
        }
    }

    private fun connected(versions: Versions, remotes: Remotes): GitRemote = remotes.state(versions.project)
        ?: throw ProjectException("este projeto não está no GitHub; publique-o em Versões, no menu do projeto")

    companion object {
        /** Text the terminal can hold without getting slow. */
        private const val MAX_LINES = 1_000

        val HELP = """
            |  git status                mostra o que mudou desde a última versão
            |  git diff [ARQUIVO]        mostra as linhas que mudaram
            |  git log                   lista as versões, da mais nova à mais antiga
            |  git commit -m "TEXTO"     salva uma versão com tudo que mudou
            |  git restore ARQUIVO       desfaz as mudanças de um arquivo que já está numa versão
            |  git push                  envia ao GitHub as versões salvas
            |  git pull                  recebe do GitHub as versões novas
            |  git clone LINK            baixa um repositório do GitHub como projeto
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
                args == listOf("push") -> Push
                args == listOf("pull") -> Pull
                args.firstOrNull() == "clone" -> args.getOrNull(1)?.takeIf { args.size == 2 }?.let { GitHubUrl.parse(it) }?.let { Clone(it) }
                    ?: Unknown("Diga qual repositório do GitHub baixar: git clone https://github.com/NOME/JOGO")
                else -> Unknown("Aqui o git tem só estes comandos:\n$HELP")
            }
        }
    }
}

/** The end of `git clone`, in words. */
fun GitCommand.Clone.download(remotes: Remotes, progress: GitProgress): String {
    val project = remotes.download(repo, progress)
    return Transcript.green("projeto criado: ${project.name}") + "\n" + Transcript.dim("para entrar nele: cd ~/projects/\"${project.name}\"")
}
