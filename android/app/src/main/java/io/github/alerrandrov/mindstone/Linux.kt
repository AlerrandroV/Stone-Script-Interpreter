package io.github.alerrandrov.mindstone

import android.content.Context
import android.os.Build
import java.io.File
import java.io.IOException
import java.io.InputStream
import java.util.zip.GZIPInputStream

/**
 * The Linux of the terminal: Alpine, without root. proot runs its programs
 * and, each time one names a file, changes the name to where the file is on
 * the phone. That is not a wall: what runs there has the app's permissions.
 *
 * Android runs programs only from [programs], where the app's libraries are,
 * so proot and its loader are there (see src/main/cpp/linux). Alpine's own
 * are loaded into memory by them.
 */
class Linux(files: File, private val cache: File, private val programs: File) {
    private val dir = File(files, "linux")
    private val root = File(dir, "alpine")
    private val off = File(dir, "off")

    /** What is seen inside, besides Alpine. Never the folders of the signing key and of the GitHub account. */
    private val shared = listOf("projects", "builds").map { File(files, it) to "/root/$it" }

    val installed get() = File(root, "etc/alpine-release").isFile

    /** Whether the terminal opens in it, as it does unless the person chose the simple one. */
    var on: Boolean
        get() = !off.exists()
        set(value) {
            if (value) off.delete() else { dir.mkdirs(); off.createNewFile() }
        }

    /** The name inside of a file of the phone, or null if it has none. */
    fun inside(file: File): String? {
        for ((folder, name) in shared) if (file.startsWith(folder)) return under(name, file.relativeTo(folder))
        if (file.startsWith(root)) return under("", file.relativeTo(root))
        return file.path.takeIf { ALIKE.any { same -> file.startsWith(File(same)) } }
    }

    /** The opposite of [inside], for the app's own commands. */
    fun outside(path: String): File {
        val file = File(File(File("/"), path).normalize().path.replace(ABOVE, "").ifEmpty { "/" })
        for ((folder, name) in shared) if (file.startsWith(File(name))) return folder.resolve(file.relativeTo(File(name))).normalize()
        if (ALIKE.any { file.startsWith(File(it)) }) return file
        return root.resolve(file.relativeTo(File("/"))).normalize()
    }

    private fun under(name: String, rest: File) = if (rest.path.isEmpty()) name.ifEmpty { "/" } else "$name/${rest.path}"

    /** Slow, and only the first time: unpacks [base], a .tar.gz. What goes wrong is a [ProjectException]. */
    fun install(base: () -> InputStream) = synchronized(LOCK) {
        if (installed) return@synchronized
        val fresh = File(dir, "novo")
        erase(fresh)
        fresh.mkdirs()
        try {
            // -o: Android 7's fails when it cannot give the files to root.
            val tar = ProcessBuilder("tar", "-x", "-o", "-f", "-", "-C", fresh.path).redirectErrorStream(true).start()
            tar.outputStream.use { out -> GZIPInputStream(base()).use { it.copyTo(out) } }
            val said = tar.inputStream.bufferedReader().readText()
            if (tar.waitFor() != 0 || !File(fresh, "etc/alpine-release").isFile) throw IOException(said.trim())
            for ((_, name) in shared) File(fresh, name).mkdirs()
            // proot puts the app's own over these.
            for (name in COMMANDS) File(fresh, name).apply { parentFile!!.mkdirs() }.writeText("")
            erase(root)
            if (!fresh.renameTo(root)) throw IOException("")
        } catch (e: IOException) {
            erase(fresh)
            throw ProjectException("não foi possível preparar o Linux; veja se há espaço no celular\n${e.message.orEmpty()}".trim())
        }
    }

    /** Slow. Everything installed in it goes too; the projects are not in it. */
    fun remove() = synchronized(LOCK) {
        erase(root)
        if (root.exists()) throw ProjectException("não foi possível apagar tudo; feche os programas do Linux e tente de novo")
    }

    // Not deleteRecursively, which goes into the folders that links lead to, such as /sdcard.
    private fun erase(folder: File) {
        ProcessBuilder("rm", "-rf", folder.path).start().waitFor()
    }

    /** The phone's network knows the servers; Alpine reads them from a file. */
    fun useDns(servers: List<String>) {
        if (servers.isEmpty()) return
        val text = servers.joinToString("") { "nameserver $it\n" }
        val file = File(root, "etc/resolv.conf")
        try {
            if (!file.isFile || file.readText() != text) file.writeText(text)
        } catch (_: IOException) {
            // Only the network is missing then, and the commands say so.
        }
    }

    /** The program and the arguments of a shell that starts in [folder]. */
    fun shell(folder: File): Array<String> {
        for ((place, _) in shared) place.mkdirs()
        try {
            File(root, "etc/profile.d/mindstone.sh").writeText(PROFILE)
        } catch (_: IOException) {
            // It opens without the greeting.
        }
        val command = mutableListOf(File(programs, "libproot.so").path, "--kill-on-exit", "--link2symlink", "-L", "-0", "-r", root.path)
        for (same in ALIKE) if (File(same).exists()) command += listOf("-b", same)
        command += listOf("-b", "${root.path}/tmp:/dev/shm")  // Android has none
        for ((place, name) in shared) command += listOf("-b", "${place.path}:$name")
        for (name in COMMANDS) command += listOf("-b", "${File(programs, "libmindstone_command.so").path}:/$name")
        command += listOf("-w", inside(folder) ?: HOME, "/bin/sh", "-l")
        return command.toTypedArray()
    }

    /** Everything its programs find in the environment. [socket] is where the app listens to `mindstone`. */
    fun environment(project: File, socket: String): Array<String> = arrayOf(
        "PROOT_LOADER=${File(programs, "libproot_loader.so").path}",
        "PROOT_TMP_DIR=${cache.path}",
        "PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin",
        "HOME=$HOME",
        "USER=root",
        "LANG=C.UTF-8",
        "TERM=xterm-256color",
        "COLORTERM=truecolor",
        "MINDSTONE_PROJECT=${inside(project) ?: HOME}",
        "MINDSTONE_SOCKET=$socket",
    )

    companion object {
        const val HOME = "/root"
        private val LOCK = Any()

        /** The app's own, see src/main/cpp/linux/mindstone.c. */
        private val COMMANDS = listOf("usr/local/bin/mindstone", "usr/local/bin/git")

        /** Above the first folder there is only itself. */
        private val ABOVE = Regex("""^(/\.\.)+(?=/|$)""")

        /** With the same name inside and outside. */
        private val ALIKE = listOf("/dev", "/proc", "/sys", "/sdcard", "/storage")

        /** Read by the shell when it opens. It clears the screen first: Android 7 warns about proot there. */
        private val PROFILE = """
            |PS1='\[\e[1;32m\]\w\[\e[0m\] \$ '
            |printf '\033[H\033[J\033[2mAlpine Linux %s. Para instalar programas: apk add NOME\nComandos do app: mindstone help\033[0m\n' "$(cat /etc/alpine-release)"
            |""".trimMargin()

        fun of(context: Context) =
            Linux(context.filesDir, context.cacheDir, File(context.applicationInfo.nativeLibraryDir))

        /** The one in the app for this phone's processor; build.gradle.kts has the version. */
        fun base(context: Context): InputStream {
            val names = context.assets.list("linux").orEmpty()
            val name = Build.SUPPORTED_ABIS.map { "$it.tgz" }.firstOrNull { it in names } ?: throw IOException("processador desconhecido")
            return context.assets.open("linux/$name")
        }
    }
}
