package io.github.alerrandrov.mindstone

import android.app.Activity
import android.content.Context
import android.os.Handler
import android.os.Looper
import android.text.format.Formatter
import java.io.File
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.atomic.AtomicInteger

/**
 * One command of the app's own, `mindstone` or `git`, run from either
 * terminal: [words] with its name first, in the folder [cwd]. [resolve] turns
 * a name typed there into a file. What it writes goes to [out], from any
 * thread. [screen] is the one that other screens open from, if it is there.
 */
class AppCommand(
    private val app: Context,
    private val words: List<String>,
    private val cwd: File,
    private val resolve: (String) -> File,
    private val screen: () -> Activity?,
    private val out: (String) -> Unit,
) {
    /** Whether the lines typed meanwhile are for it. */
    val reads = words.getOrNull(1) == "run" && "--text" in words

    private val typed = LinkedBlockingQueue<TextProgram.Typed>()
    @Volatile private var stop: (() -> Unit)? = null
    @Volatile private var stopped = false

    fun type(line: String) {
        typed.add(TextProgram.Typed(line))
    }

    /** No more lines will come. */
    fun endInput() {
        typed.add(TextProgram.Typed(null))
    }

    /** What uses the internet and the programs without a screen stop; the others go on to their end. */
    fun cancel() {
        stopped = true
        stop?.invoke()
    }

    /** Slow. Returns the exit status. */
    fun run(): Int = try {
        when (words[0]) {
            "git" -> git(words.drop(1))
            "wget", "curl" -> download()
            else -> mindstone(words.drop(1))
        }
    } catch (e: Throwable) {
        problem(e.message ?: e.toString())
    }

    private fun line(text: String): Int {
        out(text + "\n")
        return 0
    }

    private fun problem(text: String): Int {
        line(Transcript.red(text.trimEnd()))
        return 1
    }

    private fun cancelledBy(how: () -> Unit) {
        stop = how
        if (stopped) how()
    }

    private fun show(what: (Activity) -> Unit) {
        val from = screen() ?: throw ProjectException("abra o terminal na tela e tente de novo")
        Handler(Looper.getMainLooper()).post { what(from) }
    }

    private fun mindstone(args: List<String>): Int {
        fun file(): File {
            val path = args.getOrNull(1) ?: throw ProjectException("uso: mindstone ${args[0]} ARQUIVO")
            return resolve(path).also { if (!it.isFile) throw ProjectException("arquivo não encontrado: $path") }
        }
        when (args.firstOrNull()) {
            null, "help", "--help", "-h" -> out(HELP)
            "version", "--version" ->
                line("mindstone ${app.packageManager.getPackageInfo(app.packageName, 0).versionName} (Android)")
            "run" -> return start(args.drop(1))
            "check" -> {
                val f = file()
                val wrong = parseDiagnostics(NativeTools.check(f.readText()))
                if (wrong.isEmpty()) return line(Transcript.green("${f.name}: sem erros"))
                wrong.forEach { problem("${f.name}:${it.line}:${it.col}: ${it.message}") }
                return 1
            }
            "edit" -> edit(file())
            "console" -> show { (it as? ToolsActivity)?.showConsole() }
            "pkg" -> return pkg(args.drop(1))
            "build" -> return build(args.drop(1))
            "storage" -> {
                if (SharedFiles.allowed(app)) return line(FILES_OPEN)
                show { ShellSession.askForFiles(it) }
                line("Permita o acesso a todos os arquivos na tela do Android e volte.")
                line(Transcript.dim("Depois disso, os scripts que você rodar aqui também alcançam esses arquivos."))
            }
            else -> return problem("comando desconhecido: mindstone ${args[0]} (veja mindstone help)")
        }
        return 0
    }

    private fun start(args: List<String>): Int {
        val command = RunCommand.parse(args)
        val file = resolve(command.file)
        if (!file.isFile) throw ProjectException("arquivo não encontrado: ${command.file}")
        val folder = command.folder?.let(resolve)
        if (folder?.isDirectory == false) throw ProjectException("não é uma pasta: ${command.folder}")
        if (!command.text) {
            show { GameActivity.runFile(it, file, command.args, folder) }
            return 0
        }
        val program = TextProgram(app, file, command.args, folder, typed, out)
        cancelledBy(program::stop)
        val wrong = program.run()
        out(wrong)
        return if (wrong.isEmpty()) 0 else 1
    }

    private fun edit(file: File) {
        val project = ProjectStore.open(app).projectOf(file)
        val rel = project?.relative(file)
            ?: throw ProjectException("o editor abre só arquivos de projetos (~/projects); copie o arquivo para um deles com cp")
        if (project.kind(rel) == Project.Kind.OTHER) throw ProjectException("não é um texto que o editor possa abrir: ${file.name}")
        show { ProjectActivity.open(it, project.name, rel) }
    }

    private fun pkg(args: List<String>): Int {
        val list = args.toMutableList()
        // Beside the projects, a package would look like one of them and no script would find it.
        val changes = args.any { it in listOf("install", "add", "update", "upgrade") }
        if (changes && "-g" !in args && cwd.canonicalFile == ProjectStore.open(app).root.canonicalFile) {
            throw ProjectException("entre na pasta de um projeto (cd NOME) ou use -g, para todos os projetos")
        }
        // --index takes a path relative to the shell's folder, or an URL.
        val i = list.indexOf("--index")
        if (i >= 0 && i + 1 < list.size && !list[i + 1].contains("://")) list[i + 1] = resolve(list[i + 1]).path
        val (status, text, wrong) = NativeTools.pkg(list.toTypedArray(), cwd.path, File(app.filesDir, "packages").path, null, HttpFetcher())
        out(text)
        if (wrong.isNotEmpty()) problem(wrong)
        return status.toIntOrNull() ?: 1
    }

    /** The same as the "Gerar jogo" screen, with what is in project.cfg. */
    private fun build(args: List<String>): Int {
        if (args.any { it != "--web" }) throw ProjectException("uso: mindstone build [--web]")
        val store = ProjectStore.open(app)
        val project = store.projectOf(cwd) ?: throw ProjectException("entre na pasta de um projeto (cd NOME)")
        val result = GameBuilder(app, store).build(project, if (args.isEmpty()) BuildTarget.APK else BuildTarget.WEB)
        val notes = when (result) {
            is BuildOutcome.Done -> result.warnings
            is BuildOutcome.Failed -> result.problems
            BuildOutcome.MissingKey -> emptyList()
        }
        for (p in notes) {
            val text = "${p.file}:${p.line}:${p.col}: ${p.message}"
            if (p.warning) line(Transcript.dim("aviso: $text")) else problem(text)
        }
        when (result) {
            is BuildOutcome.Failed -> return problem(result.message)
            BuildOutcome.MissingKey -> return problem(app.getString(R.string.key_missing) + "\nEscolha em Gerar jogo, no menu do projeto.")
            is BuildOutcome.Done -> {
                val size = Formatter.formatShortFileSize(app, result.file.length())
                line(Transcript.green("gerado: ~/builds/${project.name}/${result.file.name} · $size"))
                GameEngineInfo.read(result.file)?.let { line(it.describe(app)) }
                line(Transcript.dim("para instalar ou compartilhar, abra Gerar jogo no menu do projeto"))
                if (result.newKey) line(Transcript.dim("uma chave de assinatura foi criada: salve uma cópia dela nessa tela"))
            }
        }
        return 0
    }

    /** For the project of the folder. */
    private fun git(args: List<String>): Int {
        val command = GitCommand.parse(args)
        if (command is GitCommand.Unknown) throw ProjectException(command.message)
        val store = ProjectStore.open(app)
        val remotes = Remotes(store, GitHub.of(app))
        val progress = GitProgress()
        cancelledBy(progress::cancel)
        if (command is GitCommand.Clone) return line(command.download(remotes, progress))
        val project = store.projectOf(cwd) ?: throw ProjectException("entre na pasta de um projeto (cd NOME)")
        val versions = Versions(store, project)
        if (!versions.started) throw ProjectException("este projeto ainda não guarda versões; comece em Versões, no menu do projeto")
        val pull = command is GitCommand.Pull
        if (pull) pulls.incrementAndGet()
        try {
            out(command.run(versions, remotes, progress) { path -> relative(project, path) })
        } finally {
            if (pull) pulls.decrementAndGet()
        }
        return 0
    }

    /** A path typed here, as one of the project. */
    private fun relative(project: Project, path: String): String {
        // Only the folder is followed: a link may be in the place of the file.
        val file = resolve(path).normalize()
        return project.relative(file.parentFile ?: file)?.let { if (it.isEmpty()) file.name else "$it/${file.name}" }
            ?: throw ProjectException("não é um arquivo deste projeto: $path")
    }

    /** `wget` and `curl`, which save only inside the project of the folder. */
    private fun download(): Int {
        val command = DownloadCommand.parse(words[0], words.drop(1))
        val project = ProjectStore.open(app).projectOf(cwd)
        val exchange = HttpExchange(seconds = 300)
        cancelledBy(exchange::cancel)
        out(command.run(exchange) { path ->
            if (project == null) throw ProjectException("para guardar um arquivo, entre na pasta de um projeto (cd NOME)")
            project.dir.resolve(relative(project, path))
        })
        return 0
    }

    companion object {
        private val pulls = AtomicInteger()

        /** A `git pull` is changing files that an editor may have open. */
        val receiving get() = pulls.get() > 0

        val FILES_OPEN = Transcript.green("os arquivos do celular estão em /sdcard")

        val HELP = """
            |Comandos do mindstone:
            |  mindstone run ARQUIVO [ARGUMENTOS]
            |                            roda o script como jogo; ele lê os argumentos em sys.args
            |  mindstone run --text ARQUIVO [ARGUMENTOS]
            |                            roda sem tela e mostra aqui o que ele escreve com >
            |                            (--files PASTA escolhe em que pasta ele lê e grava;
            |                            sys.ReadLine recebe o que você digitar)
            |  mindstone check ARQUIVO   procura erros de sintaxe
            |  mindstone edit ARQUIVO    abre no editor (textos de qualquer projeto)
            |  mindstone console         vai para o console StoneScript
            |  mindstone pkg COMANDO     pacotes: search, info, install, update, remove, list
            |                            (mindstone pkg help explica cada um)
            |  mindstone build           gera o app Android do projeto da pasta atual
            |  mindstone build --web     gera a página web
            |  mindstone storage         pede acesso aos arquivos do celular, em /sdcard
            |  mindstone version         mostra a versão
            |Versões do projeto da pasta atual:
            |${GitCommand.HELP.trimEnd().replace("\n", "\n            |")}
            |Os projetos ficam em ~/projects; ${'$'}MINDSTONE_PROJECT é a pasta do projeto atual.
            |Nomes com espaço vão entre aspas: mindstone run "Meu jogo/main.ss"
            |""".trimMargin()
    }
}
