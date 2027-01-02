package io.github.alerrandrov.mindstone

import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.net.ConnectivityManager
import android.net.LinkProperties
import android.net.LocalServerSocket
import android.net.LocalSocket
import android.net.Network
import android.os.Process
import android.os.SystemClock
import android.util.Log
import com.termux.terminal.TerminalSession
import com.termux.terminal.TerminalSessionClient
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.IOException
import java.io.InputStream
import kotlin.concurrent.thread

/**
 * The terminal: a [Linux] shell for each project, in a real pseudo-terminal,
 * from Termux. They live as long as the app, so leaving the screen keeps them.
 * Only touched on the main thread, except [serve].
 */
object LinuxTerminal : TerminalSessionClient {
    private class Open(val project: File?, val since: Long)

    private val open = HashMap<TerminalSession, Open>()
    private var listening = false
    @Volatile private var panel: LinuxPanel? = null

    /** What the Linux said when it could not open. The simple terminal takes its place until the app closes. */
    var broken: String? = null
        private set

    fun show(panel: LinuxPanel) {
        this.panel = panel
        panel.view.attachSession(session(panel.context.applicationContext, panel.project))
    }

    fun hide(panel: LinuxPanel) {
        // A newer screen may have taken its place already.
        if (this.panel === panel) this.panel = null
    }

    private fun session(app: Context, project: Project?): TerminalSession {
        open.entries.firstOrNull { it.value.project == project?.dir }?.let { return it.key }
        listen(app)
        val network = app.getSystemService(ConnectivityManager::class.java)
        useDns(app, network?.getLinkProperties(network.activeNetwork))
        val linux = Linux.of(app)
        val folder = project?.dir ?: ProjectStore.open(app).root.apply { mkdirs() }
        val command = linux.shell(folder)
        return TerminalSession(command[0], app.filesDir.path, command, linux.environment(folder, socketName(app)), 5_000, this)
            .also { open[it] = Open(project?.dir, SystemClock.elapsedRealtime()) }
    }

    /** See [ConsoleSession.leave]. */
    fun leave(project: Project) = close { it.project == project.dir }

    /** Closes the shells, with what runs in them. */
    fun reset() {
        close { true }
        broken = null
    }

    private fun close(which: (Open) -> Boolean) {
        for (s in open.filterValues(which).keys) {
            open.remove(s)
            if (s.pid > 0) s.finishIfRunning()  // and proot takes the programs in it along
        }
    }

    override fun onSessionFinished(finishedSession: TerminalSession) {
        val it = open.remove(finishedSession) ?: return
        val shown = panel?.takeIf { p -> p.view.mTermSession === finishedSession } ?: return
        val lived = SystemClock.elapsedRealtime() - it.since
        if (lived < 1_000 || finishedSession.exitStatus != 0 && lived < 3_000) {  // nobody types `exit` that fast
            broken = finishedSession.emulator.screen.transcriptText
            shown.onBroken()
        } else {
            show(shown)  // `exit` starts over
        }
    }

    /** The phone's network knows the servers; Alpine reads them from a file. */
    private fun useDns(app: Context, properties: LinkProperties?) =
        Linux.of(app).useDns(properties?.dnsServers.orEmpty().mapNotNull { it.hostAddress })

    private fun socketName(app: Context) = "${app.packageName}.terminal"

    private fun listen(app: Context) {
        if (listening) return
        listening = true
        app.getSystemService(ConnectivityManager::class.java)
            ?.registerDefaultNetworkCallback(object : ConnectivityManager.NetworkCallback() {
                override fun onLinkPropertiesChanged(changed: Network, properties: LinkProperties) = useDns(app, properties)
            })
        val server = try {
            LocalServerSocket(socketName(app))
        } catch (e: IOException) {
            Log.w("mindstone", e)  // the terminal still opens, and `mindstone` says that nobody answers
            return
        }
        thread(name = "mindstone-terminal", isDaemon = true) {
            while (true) {
                val client = try {
                    server.accept()
                } catch (e: IOException) {
                    Log.w("mindstone", e)
                    SystemClock.sleep(1_000)
                    continue
                }
                thread(name = "mindstone-command", isDaemon = true) { client.use { serve(app, it) } }
            }
        }
    }

    /** `mindstone` and `git` inside the Linux. What is said is in src/main/cpp/linux/mindstone.c. */
    private fun serve(app: Context, client: LocalSocket) {
        try {
            if (client.peerCredentials.uid != Process.myUid()) return  // the name can be seen by other apps
            val input = client.inputStream.buffered()
            val output = client.outputStream
            val folder = word(input)
            val args = List(word(input).toInt()) { word(input) }
            val linux = Linux.of(app)
            val words = if (args.firstOrNull() == "git") args else listOf("mindstone") + args
            val command = AppCommand(app, words, linux.outside(folder),
                { linux.outside(File(folder).resolve(it).path) }, { panel?.activity }) { text ->
                try {
                    synchronized(output) { output.write(text.replace("\u0000", "").toByteArray()) }
                } catch (_: IOException) {
                    // Nobody is there to read it, and the thread below stops the command.
                }
            }
            thread(name = "mindstone-input", isDaemon = true) { type(input, command) }
            val status = command.run()
            synchronized(output) { output.write(byteArrayOf(0, status.toByte())) }
        } catch (_: IOException) {
            // It was closed in the middle.
        } catch (_: IllegalArgumentException) {
            // Not our command.
        }
    }

    private fun type(input: InputStream, command: AppCommand) {
        try {
            while (true) {
                val line = ByteArrayOutputStream()
                var c = input.read()
                while (c > 0 && c != '\n'.code) {
                    line.write(c)
                    c = input.read()
                }
                if (c < 0) break
                if (c > 0 || line.size() > 0) command.type(line.toString("UTF-8"))
                if (c == 0) command.endInput()
            }
        } catch (_: IOException) {
            // Closed.
        }
        command.cancel()
    }

    private fun word(input: InputStream): String {
        val word = ByteArrayOutputStream()
        while (true) {
            val c = input.read()
            if (c < 0) throw IOException()
            if (c == 0) return word.toString("UTF-8")
            word.write(c)
        }
    }

    override fun onTextChanged(changedSession: TerminalSession) {
        panel?.view?.let { if (it.mTermSession === changedSession) it.onScreenUpdated() }
    }

    override fun onColorsChanged(session: TerminalSession) = onTextChanged(session)

    override fun onCopyTextToClipboard(session: TerminalSession, text: String) {
        clipboard()?.setPrimaryClip(ClipData.newPlainText("terminal", text))
    }

    override fun onPasteTextFromClipboard(session: TerminalSession?) {
        val context = panel?.context ?: return
        val text = clipboard()?.primaryClip?.getItemAt(0)?.coerceToText(context)?.toString()
        if (!text.isNullOrEmpty()) panel?.view?.mEmulator?.paste(text)
    }

    private fun clipboard() = panel?.context?.getSystemService(ClipboardManager::class.java)

    override fun onTitleChanged(changedSession: TerminalSession) = Unit
    override fun onBell(session: TerminalSession) = Unit
    override fun onTerminalCursorStateChange(state: Boolean) = Unit
    override fun getTerminalCursorStyle(): Int? = null

    override fun logError(tag: String, message: String) { Log.e(tag, message) }
    override fun logWarn(tag: String, message: String) { Log.w(tag, message) }
    override fun logInfo(tag: String, message: String) = Unit
    override fun logDebug(tag: String, message: String) = Unit
    override fun logVerbose(tag: String, message: String) = Unit
    override fun logStackTraceWithMessage(tag: String, message: String, e: Exception) { Log.w(tag, message, e) }
    override fun logStackTrace(tag: String, e: Exception) { Log.w(tag, e) }
}
