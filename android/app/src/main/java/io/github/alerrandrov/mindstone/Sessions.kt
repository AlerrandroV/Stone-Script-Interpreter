package io.github.alerrandrov.mindstone

import android.app.Activity
import android.content.Context
import android.os.Handler
import android.os.Looper
import android.text.format.Formatter
import java.io.File
import java.io.InputStreamReader
import java.io.OutputStreamWriter
import kotlin.concurrent.thread

/**
 * The StoneScript console: a [stone::Repl] kept for the life of the app, so
 * variables and history survive leaving the screen. Games run from the IDE
 * report here when they end, with their runtime errors.
 */
object ConsoleSession {
    val transcript = Transcript()
    val history = mutableListOf<String>()
    var prompt = "» "
        private set
    private var handle = 0L
    private var project: Project? = null

    /** Another project starts the console over, since its modules are others. */
    fun ensure(context: Context, project: Project?) {
        if (handle != 0L) {
            if (project?.dir == this.project?.dir) return
            this.project = project
            restart(context, project?.let { "console reiniciado no projeto ${it.name}" } ?: "console reiniciado, sem projeto")
            return
        }
        this.project = project
        create(context)
        transcript.append(Transcript.dim("mindstone — console StoneScript. Digite .help para ajuda.\n"))
    }

    private fun create(context: Context) {
        val store = ProjectStore.open(context)
        val p = project
        handle = NativeTools.replCreate(folder(store).path, (p?.saves ?: File(store.files, "storage")).path,
            p?.dir?.path, store.globalPackages.path)
    }

    private fun folder(store: ProjectStore): File = project?.dir ?: store.root

    private fun restart(context: Context, message: String) {
        NativeTools.replDestroy(handle)
        prompt = "» "
        create(context)
        transcript.append(Transcript.dim(message) + "\n")
    }

    fun submit(activity: Activity, line: String) {
        transcript.append(Transcript.dim(prompt) + line + "\n")
        val r = NativeTools.replFeed(handle, line)
        transcript.append(r[0])
        prompt = r[3]
        when (r[1]) {
            ".clear" -> transcript.clear()
            ".quit" -> restart(activity, "console reiniciado")
            ".run" -> {
                val dir = folder(ProjectStore.open(activity))
                val file = if (r[2].isEmpty()) null else File(r[2]).let { if (it.isAbsolute) it else File(dir, r[2]) }
                if (file == null || !file.isFile) {
                    transcript.append(Transcript.red("arquivo não encontrado: ${r[2]}") + "\n")
                } else {
                    GameActivity.runFile(activity, file)
                }
            }
        }
    }

    /**
     * The project's folder is about to be deleted, or has been renamed: what
     * runs here must not write to a new project with the same name.
     */
    fun leave(project: Project) {
        if (handle == 0L || project.dir != this.project?.dir) return
        NativeTools.replDestroy(handle)
        handle = 0L
        this.project = null
        prompt = "» "
    }

    /** Forgets everything: variables, history and text. */
    fun reset() {
        if (handle != 0L) NativeTools.replDestroy(handle)
        handle = 0L
        project = null
        prompt = "» "
        history.clear()
        transcript.clear()
    }

    /** A game started from the IDE ended. */
    fun gameEnded(name: String, loadErrors: String, errors: String, sound: String = "") {
        val text = StringBuilder(Transcript.dim("── $name terminou"))
        when {
            loadErrors.isNotBlank() -> text.append(Transcript.dim(":") + "\n" + Transcript.red(loadErrors.trimEnd()) + "\n")
            errors.isNotBlank() -> {
                val lines = errors.trimEnd().lines()
                text.append(Transcript.dim(" com ${lines.size} erro(s):") + "\n")
                lines.forEach { text.append(Transcript.red("  $it") + "\n") }
            }
            else -> text.append(Transcript.dim(" sem erros") + "\n")
        }
        if (sound.isNotEmpty()) text.append(Transcript.dim("  $sound") + "\n")
        transcript.append(text)
    }
}

/**
 * The terminal: Android's own shell (/system/bin/sh) in the project's folder,
 * plus the `mindstone` command. There is no pseudo-terminal, so programs see
 * pipes: line by line, without colors or full-screen programs. While a
 * command runs, typed lines go to its input. After each command the shell
 * prints a marker with the exit status and the folder, which updates the
 * prompt.
 */
object ShellSession {
    val transcript = Transcript()
    val history = mutableListOf<String>()
    var busy = false
        private set
    private var toolBusy = false  // a `mindstone pkg` is downloading
    private var cancelWork: (() -> Unit)? = null  // of a git or a download
    private var program: TextProgram? = null  // what is typed goes to it
    private var askedForFiles = false
    private var toldOfFiles = false

    /** A `git pull` is changing files that an editor may have open. */
    var receiving = false
        private set
    var cwd: File? = null
        private set
    var onPromptChanged: (() -> Unit)? = null
    var onSwitchToConsole: (() -> Unit)? = null

    private var process: Process? = null
    private var shellPid = 0
    private var linux: Linux? = null  // where the shell is running; null: in Android's own
    private var writer: OutputStreamWriter? = null
    private var app: Context? = null
    private var home: File? = null
    private var project: Project? = null
    private val main = Handler(Looper.getMainLooper())
    private const val MARK = '\u001e'
    // The separator goes in literally, so no printf escape handling is needed.
    private const val MARKER_CMD = "printf '$MARK%s$MARK%s$MARK' \"\$? \$$\" \"\$PWD\"\n"

    /** Coming from another project changes the folder, unless a command is running. */
    fun ensure(context: Context, project: Project?) {
        val changed = project?.dir != this.project?.dir
        if (process != null) {
            if (!changed || busy || toolBusy) return
            this.project = project
            val dir = shellQuote(named(folder(context)))
            busy = true
            send("cd $dir; export MINDSTONE_PROJECT=$dir MINDSTONE_SCRIPTS=$dir\n$MARKER_CMD")
            return
        }
        if (changed) cwd = null
        this.project = project
        val app = context.applicationContext
        this.app = app
        home = app.filesDir
        linux = Linux.of(app).takeIf { it.on }
        if (transcript.text.isEmpty()) {
            val system = linux?.let { "Alpine Linux ${it.version}" } ?: "Terminal do Android"
            transcript.append(Transcript.dim("$system na pasta do projeto. Digite help para os comandos do mindstone.\n"))
            if (linux == null) transcript.append(Transcript.dim("Para um Linux com Python, compiladores e mais: mindstone linux\n"))
        }
        start(app, cwd ?: folder(app))
    }

    /** As the shell calls it. */
    private fun named(file: File): String = linux.let { if (it == null) file.path else it.inside(file) ?: Linux.HOME }

    private fun folder(context: Context): File =
        project?.dir ?: ProjectStore.open(context).root.apply { mkdirs() }

    private fun start(context: Context, dir: File) {
        val at = if (dir.isDirectory) dir else context.filesDir
        val pb = linux?.shell(named(at), named(folder(context))) ?: ProcessBuilder("/system/bin/sh").directory(at).apply {
            environment().apply {
                put("HOME", context.filesDir.path)
                put("TMPDIR", context.cacheDir.path)
                put("TERM", "dumb")
                put("MINDSTONE_PROJECT", folder(context).path)
                put("MINDSTONE_SCRIPTS", folder(context).path)  // its name before projects
            }
        }
        linux?.useDns(Linux.dns(context))
        val p = try {
            pb.redirectErrorStream(true).start()
        } catch (e: Exception) {
            transcript.append(Transcript.red("não foi possível abrir o shell: ${e.message}") + "\n")
            return
        }
        process = p
        writer = OutputStreamWriter(p.outputStream, Charsets.UTF_8)
        busy = true
        thread(name = "mindstone-shell", isDaemon = true) { read(p) }
        send(MARKER_CMD)
    }

    // Splits the output into text and markers (\036status pid\036pwd\036).
    private fun read(p: Process) {
        val reader = InputStreamReader(p.inputStream, Charsets.UTF_8)
        val buf = CharArray(4096)
        val pending = StringBuilder()
        while (true) {
            val n = try { reader.read(buf) } catch (e: Exception) { -1 }
            if (n < 0) break
            pending.append(buf, 0, n)
            while (true) {
                val a = pending.indexOf(MARK.toString())
                if (a < 0) {
                    emit(p, pending.toString())
                    pending.setLength(0)
                    break
                }
                if (a > 0) emit(p, pending.substring(0, a))
                val b = pending.indexOf(MARK.toString(), a + 1)
                val c = if (b < 0) -1 else pending.indexOf(MARK.toString(), b + 1)
                if (c < 0) {
                    pending.delete(0, a)  // wait for the rest of the marker
                    break
                }
                val numbers = pending.substring(a + 1, b).split(' ')
                val status = numbers[0].toIntOrNull() ?: 0
                val pid = numbers.getOrNull(1)?.toIntOrNull() ?: 0
                val dir = pending.substring(b + 1, c)
                pending.delete(0, c + 1)
                main.post {
                    if (process === p) {
                        shellPid = pid
                        finished(status, dir)
                    }
                }
            }
        }
        main.post {
            if (process === p) {
                process = null
                shellPid = 0
                writer = null
                busy = false
                transcript.append(Transcript.dim("\n[o shell terminou; o próximo comando abre outro]\n"))
                onPromptChanged?.invoke()
            }
        }
    }

    // Output of a shell that was replaced is dropped.
    private fun emit(p: Process, text: String) {
        if (text.isNotEmpty()) main.post { if (process === p) transcript.append(text) }
    }

    private var lineOpen = false
    private var commandLine = ""

    private fun finished(status: Int, dir: String) {
        val tail = transcript.text
        if (tail.isNotEmpty() && tail[tail.length - 1] != '\n') transcript.append("\n")
        if (status != 0 && lineOpen) transcript.append(Transcript.dim("[saiu com $status]") + "\n")
        lineOpen = false
        cwd = linux?.outside(dir) ?: File(dir)
        busy = false
        hintFiles("$dir $commandLine")
        onPromptChanged?.invoke()
    }

    /** Without the permission, Android shows these folders empty or half empty. Said once. */
    private fun hintFiles(text: String) {
        val context = app ?: return
        if (toldOfFiles || !SharedFiles.mentioned(text) || SharedFiles.allowed(context)) return
        toldOfFiles = true
        transcript.append(Transcript.dim("o Android esconde os arquivos do celular deste app; para liberar: mindstone storage") + "\n")
    }

    /** `mindstone storage`. */
    private fun askForFiles(activity: Activity) {
        if (SharedFiles.allowed(activity)) {
            transcript.append(FILES_OPEN)
            return
        }
        transcript.append("Permita o acesso a todos os arquivos na tela do Android e volte.\n" +
            Transcript.dim("Depois disso, os scripts que você rodar aqui também alcançam esses arquivos.") + "\n")
        askedForFiles = true
        SharedFiles.ask(activity)
    }

    /** Back from Android's question. The shell starts over, since an old one may keep the old view of the files. */
    fun seeSharedFiles(activity: Activity) {
        if (!askedForFiles || !SharedFiles.allowed(activity)) return
        askedForFiles = false
        transcript.append(FILES_OPEN)
        if (!busy && !toolBusy) restart(activity, "shell reiniciado")
    }

    fun prompt(): String {
        if (toolBusy && program == null) return "… "
        if (busy || toolBusy) return "> "
        val dir = cwd?.let(::named) ?: "?"
        if (linux != null) return "alpine " + (if (dir == Linux.HOME || dir.startsWith(Linux.HOME + "/")) "~" + dir.removePrefix(Linux.HOME) else dir) + " $ "
        // The app's files folder is ~, under either of its names
        // (/data/data/PKG and /data/user/N/PKG are the same folder).
        val h = home
        val homes = listOfNotNull(h?.path, h?.let { "/data/data/" + it.parentFile?.name + "/" + it.name })
        val base = homes.firstOrNull { dir == it || dir.startsWith("$it/") }
        val shown = if (base != null) "~" + dir.removePrefix(base) else dir
        return "$shown $ "
    }

    private fun send(text: String) {
        try {
            writer?.apply {
                write(text)
                flush()
            }
        } catch (e: Exception) {
            transcript.append(Transcript.red("o shell não aceitou a entrada: ${e.message}") + "\n")
        }
    }

    fun submit(activity: Activity, line: String) {
        ensure(activity, project)
        program?.let {
            transcript.append(line + "\n")
            it.type(line)
            return
        }
        if (toolBusy) {
            transcript.append(Transcript.dim("espere o comando anterior terminar") + "\n")
            return
        }
        if (busy) {
            // A command is running: the line is its input.
            transcript.append(line + "\n")
            send(line + "\n")
            return
        }
        transcript.append(Transcript.dim(prompt()) + line + "\n")
        val words = splitWords(line)
        val first = words.firstOrNull()
        when (if (first in REPLACED && linux?.has(first!!) == true) "" else first) {
            null -> return
            "clear" -> { transcript.clear(); return }
            "exit" -> { restart(activity, "shell reiniciado"); return }
            "help" -> { transcript.append(HELP); return }
            "mindstone" -> { mindstone(activity, words.drop(1)); return }
            "git" -> { git(activity, words.drop(1)); return }
            "wget", "curl" -> { download(activity, words); return }
        }
        linux?.useDns(Linux.dns(activity))
        lineOpen = true
        commandLine = line
        busy = true
        onPromptChanged?.invoke()
        send(line + "\n" + MARKER_CMD)
    }

    /** See [ConsoleSession.leave]. The shell itself stays in the folder, whatever its name becomes, so it closes. */
    fun leave(project: Project) {
        val inside = cwd?.canonicalFile?.startsWith(project.dir.canonicalFile) == true
        if (inside || project.dir == this.project?.dir) close()
    }

    private fun close() {
        val p = process
        process = null
        writer = null
        busy = false
        lineOpen = false
        cwd = null
        project = null
        end(p)
    }

    /** proot takes no notice of destroy(), and ends with its shell. So does what ran in it. */
    private fun end(p: Process?) {
        if (p != null && linux != null && shellPid > 0) android.os.Process.killProcess(shellPid)
        shellPid = 0
        p?.destroy()
    }

    /** Closes the shell and forgets its folder, history and text. */
    fun reset() {
        close()
        program?.stop()
        program = null
        toolBusy = false
        askedForFiles = false
        toldOfFiles = false
        history.clear()
        transcript.clear()
    }

    /** Stops what is running. Without a terminal there is no Ctrl+C to send, so the shell starts over. */
    fun interrupt(activity: Activity) {
        cancelWork?.let { cancel ->
            transcript.append("^C\n")
            thread(name = "mindstone-cancel") { cancel() }
            return
        }
        if (!busy) return
        transcript.append("^C\n")
        restart(activity, "comando interrompido; o shell recomeçou em ${prompt().removeSuffix(" $ ")}")
    }

    private fun restart(context: Context, message: String) {
        val p = process
        process = null
        writer = null
        busy = false
        end(p)
        transcript.append(Transcript.dim(message) + "\n")
        ensure(context, project)
    }

    /** `mindstone linux`. */
    private fun linux(activity: Activity, args: List<String>) {
        val app = activity.applicationContext
        val alpine = Linux.of(app)
        fun move(on: Boolean, message: String) {
            alpine.on = on
            cwd = null  // a folder of one may not exist in the other
            restart(app, message)
        }
        fun enter() = move(true, "Alpine Linux ${alpine.version}: apk add NOME instala um programa, apk search procura. Para voltar: mindstone linux off")
        when (args.singleOrNull() ?: if (args.isEmpty()) "on" else "") {
            "on" -> if (alpine.installed) enter() else {
                transcript.append("baixando o Alpine Linux ${Linux.VERSION} (4 MB)…\n")
                val exchange = HttpExchange(seconds = 300)
                work(exchange::cancel, then = ::enter) { alpine.install(exchange, Linux.base()); "" }
            }
            "off" -> if (alpine.on) move(false, "de volta ao shell do Android; mindstone linux volta ao Alpine")
            "remove" -> {
                if (alpine.on) move(false, "de volta ao shell do Android")
                work({}) { alpine.remove(); Transcript.green("Alpine removido, com os programas instalados nele") + "\n" }
            }
            else -> transcript.append(Transcript.red("uso: mindstone linux [off|remove]") + "\n")
        }
    }

    private fun resolve(path: String): File {
        val f = File(expandHome(path))
        return if (!f.isAbsolute) File(cwd ?: File("."), f.path) else linux?.outside(f.path) ?: f
    }

    private fun expandHome(path: String): String {
        val h = (if (linux != null) Linux.HOME else home?.path) ?: return path
        return if (path == "~") h else if (path.startsWith("~/")) h + path.substring(1) else path
    }

    /** `mindstone pkg`: the package manager, run off the main thread. */
    private fun pkg(activity: Activity, args: List<String>) {
        val app = activity.applicationContext
        val dir = cwd ?: folder(app)
        val list = args.toMutableList()
        // Beside the projects, a package would look like one of them and no script would find it.
        val changes = args.any { it in listOf("install", "add", "update", "upgrade") }
        if (changes && "-g" !in args && dir.canonicalFile == ProjectStore.open(app).root.canonicalFile) {
            transcript.append(Transcript.red("entre na pasta de um projeto (cd NOME) ou use -g, para todos os projetos") + "\n")
            return
        }
        // --index takes a path relative to the shell's folder, or an URL.
        val i = list.indexOf("--index")
        if (i >= 0 && i + 1 < list.size && !list[i + 1].contains("://")) list[i + 1] = resolve(list[i + 1]).path
        toolBusy = true
        onPromptChanged?.invoke()
        thread(name = "mindstone-pkg", isDaemon = true) {
            val r = try {
                NativeTools.pkg(list.toTypedArray(), dir.path, File(app.filesDir, "packages").path, null, HttpFetcher())
            } catch (e: Throwable) {
                arrayOf("1", "", "mindstone pkg: ${e.message}\n")
            }
            main.post {
                toolBusy = false
                transcript.append(r[1])
                if (r[2].isNotEmpty()) transcript.append(Transcript.red(r[2].trimEnd()) + "\n")
                if (r[0] != "0") transcript.append(Transcript.dim("[saiu com ${r[0]}]") + "\n")
                onPromptChanged?.invoke()
            }
        }
    }

    /** `mindstone build`: the same as the "Gerar jogo" screen, with what is in project.cfg. */
    private fun build(activity: Activity, args: List<String>) {
        fun problem(text: String) = transcript.append(Transcript.red(text) + "\n")
        if (args.any { it != "--web" }) return problem("uso: mindstone build [--web]")
        val app = activity.applicationContext
        val store = ProjectStore.open(app)
        val project = store.projectOf(cwd ?: folder(app)) ?: return problem("entre na pasta de um projeto (cd NOME)")
        val target = if (args.isEmpty()) BuildTarget.APK else BuildTarget.WEB
        toolBusy = true
        onPromptChanged?.invoke()
        thread(name = "mindstone-build", isDaemon = true) {
            val r = try {
                GameBuilder(app, store).build(project, target)
            } catch (e: Throwable) {
                BuildOutcome.Failed("Não foi possível gerar o jogo: ${e.message}")
            }
            val done = (r as? BuildOutcome.Done)?.file
            val engine = done?.let { GameEngineInfo.read(it)?.describe(app) }
            val size = done?.let { Formatter.formatShortFileSize(app, it.length()) }
            main.post {
                toolBusy = false
                val problems = when (r) {
                    is BuildOutcome.Done -> r.warnings
                    is BuildOutcome.Failed -> r.problems
                    BuildOutcome.MissingKey -> emptyList()
                }
                for (p in problems) {
                    val line = "${p.file}:${p.line}:${p.col}: ${p.message}"
                    if (p.warning) transcript.append(Transcript.dim("aviso: $line") + "\n") else problem(line)
                }
                when (r) {
                    is BuildOutcome.Failed -> problem(r.message)
                    BuildOutcome.MissingKey -> problem(app.getString(R.string.key_missing) + "\nEscolha em Gerar jogo, no menu do projeto.")
                    is BuildOutcome.Done -> {
                        transcript.append(Transcript.green("gerado: ~/builds/${project.name}/${r.file.name} · $size") + "\n")
                        engine?.let { transcript.append(it + "\n") }
                        transcript.append(Transcript.dim("para instalar ou compartilhar, abra Gerar jogo no menu do projeto") + "\n")
                        if (r.newKey) transcript.append(Transcript.dim("uma chave de assinatura foi criada: salve uma cópia dela nessa tela") + "\n")
                    }
                }
                onPromptChanged?.invoke()
            }
        }
    }

    /** `git`, for the project of the shell's folder. */
    private fun git(activity: Activity, args: List<String>) {
        fun problem(text: String) = transcript.append(Transcript.red(text.trimEnd()) + "\n")
        val command = GitCommand.parse(args)
        if (command is GitCommand.Unknown) return problem(command.message)
        val app = activity.applicationContext
        val store = ProjectStore.open(app)
        val dir = cwd ?: folder(app)
        val remotes = Remotes(store, GitHub.of(app))
        val progress = GitProgress()
        if (command is GitCommand.Clone) return work(progress::cancel) { command.download(remotes, progress) + "\n" }
        val project = store.projectOf(dir) ?: return problem("entre na pasta de um projeto (cd NOME)")
        val versions = Versions(store, project)
        if (!versions.started) return problem("este projeto ainda não guarda versões; comece em Versões, no menu do projeto")
        work(progress::cancel, changesFiles = command is GitCommand.Pull) {
            command.run(versions, remotes, progress) { path -> relative(project, path) }
        }
    }

    /** A path typed here, as one of the project. */
    private fun relative(project: Project, path: String): String {
        // Only the folder is followed: a link may be in the place of the file.
        val file = resolve(path).normalize()
        return project.relative(file.parentFile ?: file)?.let { if (it.isEmpty()) file.name else "$it/${file.name}" }
            ?: throw ProjectException("não é um arquivo deste projeto: $path")
    }

    /** `wget` and `curl`, which save only inside the project of the shell's folder. */
    private fun download(activity: Activity, words: List<String>) {
        val command = try {
            DownloadCommand.parse(words[0], words.drop(1))
        } catch (e: ProjectException) {
            transcript.append(Transcript.red(e.message.orEmpty()) + "\n")
            return
        }
        val app = activity.applicationContext
        val project = ProjectStore.open(app).projectOf(cwd ?: folder(app))
        val exchange = HttpExchange(seconds = 300)
        work(exchange::cancel) {
            command.run(exchange) { path ->
                if (project == null) throw ProjectException("para guardar um arquivo, entre na pasta de um projeto (cd NOME)")
                project.dir.resolve(relative(project, path))
            }
        }
    }

    /** Runs [work] off the main thread and shows what it returns; [then] comes after, if all went well. ^C calls [cancel]. */
    private fun work(cancel: () -> Unit, changesFiles: Boolean = false, then: () -> Unit = {}, work: () -> String) {
        toolBusy = true
        cancelWork = cancel
        receiving = changesFiles
        onPromptChanged?.invoke()
        thread(name = "mindstone-work", isDaemon = true) {
            var error: String? = null
            val text = try {
                work()
            } catch (e: Throwable) {
                error = e.message ?: e.toString()
                ""
            }
            main.post {
                toolBusy = false
                program = null
                cancelWork = null
                receiving = false
                transcript.append(text)
                error?.let { transcript.append(Transcript.red(it.trimEnd()) + "\n") } ?: then()
                onPromptChanged?.invoke()
            }
        }
    }

    private fun mindstone(activity: Activity, args: List<String>) {
        fun out(s: String) = transcript.append(s + "\n")
        fun needFile(): File? {
            val path = args.getOrNull(1)
            if (path == null) {
                out(Transcript.red("uso: mindstone ${args[0]} ARQUIVO"))
                return null
            }
            val f = resolve(path)
            if (!f.isFile) {
                out(Transcript.red("arquivo não encontrado: $path"))
                return null
            }
            return f
        }
        when (args.firstOrNull()) {
            null, "help", "--help", "-h" -> transcript.append(HELP)
            "version", "--version" -> {
                val v = activity.packageManager.getPackageInfo(activity.packageName, 0).versionName
                out("mindstone $v (Android)")
            }
            "run" -> run(activity, args.drop(1))
            "check" -> needFile()?.let { f ->
                val diags = parseDiagnostics(NativeTools.check(f.readText()))
                if (diags.isEmpty()) out(Transcript.green("${f.name}: sem erros"))
                diags.forEach { out(Transcript.red("${f.name}:${it.line}:${it.col}: ${it.message}")) }
            }
            "edit" -> needFile()?.let { f ->
                val p = ProjectStore.open(activity).projectOf(f)
                val rel = p?.relative(f)
                when {
                    p == null || rel == null ->
                        out(Transcript.red("o editor abre só arquivos de projetos (~/projects); copie o arquivo para um deles com cp"))
                    p.kind(rel) == Project.Kind.OTHER -> out(Transcript.red("não é um texto que o editor possa abrir: ${args[1]}"))
                    else -> ProjectActivity.open(activity, p.name, rel)
                }
            }
            "console" -> onSwitchToConsole?.invoke()
            "pkg" -> pkg(activity, args.drop(1))
            "build" -> build(activity, args.drop(1))
            "storage" -> askForFiles(activity)
            "linux" -> linux(activity, args.drop(1))
            else -> out(Transcript.red("comando desconhecido: mindstone ${args[0]} (veja mindstone help)"))
        }
    }

    private fun run(activity: Activity, words: List<String>) {
        fun problem(text: String) = transcript.append(Transcript.red(text) + "\n")
        val command = try {
            RunCommand.parse(words)
        } catch (e: ProjectException) {
            return problem(e.message.orEmpty())
        }
        val file = resolve(command.file)
        if (!file.isFile) return problem("arquivo não encontrado: ${command.file}")
        val folder = command.folder?.let(::resolve)
        if (folder?.isDirectory == false) return problem("não é uma pasta: ${command.folder}")
        if (!command.text) return GameActivity.runFile(activity, file, command.args, folder)
        val program = TextProgram(activity.applicationContext, file, command.args, folder) { text ->
            main.post { transcript.append(text) }
        }
        this.program = program
        work(program::stop, work = program::run)
    }

    /** The app has its own, for when the Linux does not. */
    private val REPLACED = listOf("git", "wget", "curl")
    private val FILES_OPEN = Transcript.green("os arquivos do celular estão em /sdcard") + "\n"

    private val HELP = """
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
        |  mindstone linux           instala o Alpine Linux e passa o terminal para ele: lá,
        |                            apk add NOME instala Python, compiladores e outros
        |  mindstone linux off       volta ao shell do Android (remove: apaga o Alpine)
        |  mindstone storage         pede acesso aos arquivos do celular, em /sdcard
        |  mindstone version         mostra a versão
        |Versões do projeto da pasta atual:
        |${GitCommand.HELP.trimEnd().replace("\n", "\n        |")}
        |Da internet:
        |${DownloadCommand.HELP.trimEnd().replace("\n", "\n        |")}
        |Do terminal:
        |  clear      limpa a tela
        |  exit       reinicia o shell
        |  ^C         interrompe o comando (reinicia o shell)
        |Os outros comandos vão para o shell do Android ou do Alpine (ls, cat, cp, mv, grep…).
        |No Alpine, git, wget e curl são os dele, se estiverem instalados.
        |Os projetos ficam em ~/projects; ${'$'}MINDSTONE_PROJECT é a pasta do projeto atual.
        |Nomes com espaço vão entre aspas: mindstone run "Meu jogo/main.ss"
        |""".trimMargin()
}

/** How late the sound of a game was, for the console; empty if it played none. */
fun soundReport(rate: Int, ahead: Int, total: Int, breaks: Int, fast: Boolean): String {
    if (rate == 0) return ""
    val heard = if (total > 0) ", $total ms até ouvir" else ""
    return "som: $ahead ms na fila$heard, $breaks falha(s), $rate Hz, modo ${if (fast) "rápido" else "comum"}"
}
