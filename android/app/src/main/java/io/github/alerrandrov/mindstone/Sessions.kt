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
 * The simple terminal: Android's own shell (/system/bin/sh) in the project's
 * folder, line by line, with the app's commands. It is for phones where the
 * Linux (see [LinuxTerminal]) does not open, and for who prefers it.
 *
 * It is not a terminal for the programs: after each command, a marker with the
 * exit status and the folder tells when it ended.
 */
object ShellSession {
    val transcript = Transcript()
    val history = mutableListOf<String>()
    var busy = false
        private set
    private var command: AppCommand? = null  // one of the app's own is running
    private var askedForFiles = false
    private var toldOfFiles = false
    var cwd: File? = null
        private set
    var onPromptChanged: (() -> Unit)? = null

    private var process: Process? = null
    private var writer: OutputStreamWriter? = null
    private var app: Context? = null
    private var home: File? = null
    private var project: Project? = null
    private val main = Handler(Looper.getMainLooper())
    private const val MARK = '\u001e'
    // The separator goes in literally, so no printf escape handling is needed.
    private const val MARKER_CMD = "printf '$MARK%s$MARK%s$MARK' \"\$?\" \"\$PWD\"\n"

    /** Coming from another project changes the folder, unless a command is running. */
    fun ensure(context: Context, project: Project?) {
        val changed = project?.dir != this.project?.dir
        if (process != null) {
            if (!changed || busy || command != null) return
            this.project = project
            val dir = shellQuote(folder(context).path)
            busy = true
            send("cd $dir; export MINDSTONE_PROJECT=$dir MINDSTONE_SCRIPTS=$dir\n$MARKER_CMD")
            return
        }
        if (changed) cwd = null
        this.project = project
        val app = context.applicationContext
        this.app = app
        home = app.filesDir
        if (transcript.text.isEmpty()) {
            transcript.append(Transcript.dim("Terminal do Android na pasta do projeto. Digite help para os comandos do mindstone.\n"))
        }
        start(app, cwd ?: folder(app))
    }

    private fun folder(context: Context): File =
        project?.dir ?: ProjectStore.open(context).root.apply { mkdirs() }

    private fun start(context: Context, dir: File) {
        val pb = ProcessBuilder("/system/bin/sh").directory(if (dir.isDirectory) dir else context.filesDir)
            .redirectErrorStream(true)
        pb.environment().apply {
            put("HOME", context.filesDir.path)
            put("TMPDIR", context.cacheDir.path)
            put("TERM", "dumb")
            put("MINDSTONE_PROJECT", folder(context).path)
            put("MINDSTONE_SCRIPTS", folder(context).path)  // its name before projects
        }
        val p = try {
            pb.start()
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

    // Splits the output into text and markers (\036status\036pwd\036).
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
                val status = pending.substring(a + 1, b).toIntOrNull() ?: 0
                val dir = pending.substring(b + 1, c)
                pending.delete(0, c + 1)
                main.post { if (process === p) finished(status, dir) }
            }
        }
        main.post {
            if (process === p) {
                process = null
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
        cwd = File(dir)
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

    /** `mindstone storage`, from either terminal. */
    fun askForFiles(activity: Activity) {
        askedForFiles = true
        SharedFiles.ask(activity)
    }

    /** Back from Android's question. The shell starts over, since an old one may keep the old view of the files. */
    fun seeSharedFiles(activity: Activity) {
        if (!askedForFiles || !SharedFiles.allowed(activity)) return
        askedForFiles = false
        if (process == null) return  // asked from the Linux, which needs nothing
        transcript.append(AppCommand.FILES_OPEN + "\n")
        if (!busy && command == null) restart(activity, "shell reiniciado")
    }

    fun prompt(): String {
        if (command?.reads == false) return "… "
        if (busy || command != null) return "> "
        val dir = cwd?.path ?: "?"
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
        command?.let {
            if (it.reads) {
                transcript.append(line + "\n")
                it.type(line)
            } else {
                transcript.append(Transcript.dim("espere o comando anterior terminar") + "\n")
            }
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
        when (words.firstOrNull()) {
            null -> return
            "clear" -> { transcript.clear(); return }
            "exit" -> { restart(activity, "shell reiniciado"); return }
            "help" -> { transcript.append(HELP); return }
            "mindstone", "git", "wget", "curl" -> { run(activity, words); return }
        }
        lineOpen = true
        commandLine = line
        busy = true
        onPromptChanged?.invoke()
        send(line + "\n" + MARKER_CMD)
    }

    /** One of the app's own commands, off the main thread. */
    private fun run(activity: Activity, words: List<String>) {
        if (words[0] == "mindstone" && (words.size == 1 || words[1] in listOf("help", "--help", "-h"))) {
            transcript.append(HELP)
            return
        }
        val dir = cwd ?: folder(activity)
        val running = AppCommand(activity.applicationContext, words, dir, ::resolve, { activity }) { text ->
            main.post { transcript.append(text) }
        }
        command = running
        onPromptChanged?.invoke()
        thread(name = "mindstone-command", isDaemon = true) {
            val status = running.run()
            main.post {
                if (command !== running) return@post
                command = null
                if (status != 0) transcript.append(Transcript.dim("[saiu com $status]") + "\n")
                onPromptChanged?.invoke()
            }
        }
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
        p?.destroy()
    }

    /** Closes the shell and forgets its folder, history and text. */
    fun reset() {
        close()
        command?.cancel()
        command = null
        askedForFiles = false
        toldOfFiles = false
        history.clear()
        transcript.clear()
    }

    /** Stops what is running. Without a terminal there is no Ctrl+C to send, so the shell starts over. */
    fun interrupt(activity: Activity) {
        command?.let {
            transcript.append("^C\n")
            thread(name = "mindstone-cancel") { it.cancel() }
            return
        }
        if (!busy) return
        transcript.append("^C\n")
        restart(activity, "comando interrompido; o shell recomeçou em ${prompt().removeSuffix(" $ ")}")
    }

    private fun restart(activity: Activity, message: String) {
        val p = process
        process = null
        writer = null
        busy = false
        p?.destroy()
        transcript.append(Transcript.dim(message) + "\n")
        ensure(activity, project)
    }

    private fun resolve(path: String): File {
        val f = File(expandHome(path))
        return if (f.isAbsolute) f else File(cwd ?: File("."), f.path)
    }

    private fun expandHome(path: String): String {
        val h = home?.path ?: return path
        return if (path == "~") h else if (path.startsWith("~/")) h + path.substring(1) else path
    }

    private val HELP = AppCommand.HELP + """
        |Da internet:
        |${DownloadCommand.HELP.trimEnd().replace("\n", "\n        |")}
        |Deste terminal:
        |  clear      limpa a tela
        |  exit       reinicia o shell
        |  ^C         interrompe o comando (reinicia o shell)
        |Os outros comandos vão para o shell do Android (ls, cat, cp, mv, grep…).
        |""".trimMargin()
}

/** How late the sound of a game was, for the console; empty if it played none. */
fun soundReport(rate: Int, ahead: Int, total: Int, breaks: Int, fast: Boolean): String {
    if (rate == 0) return ""
    val heard = if (total > 0) ", $total ms até ouvir" else ""
    return "som: $ahead ms na fila$heard, $breaks falha(s), $rate Hz, modo ${if (fast) "rápido" else "comum"}"
}
