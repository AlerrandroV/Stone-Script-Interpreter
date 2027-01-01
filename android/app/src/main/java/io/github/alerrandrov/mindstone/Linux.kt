package io.github.alerrandrov.mindstone

import android.content.Context
import android.net.ConnectivityManager
import android.os.Build
import java.io.File
import java.io.IOException
import java.security.MessageDigest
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
    class Base(val url: String, val sha256: String)

    private val dir = File(files, "linux")
    private val root = File(dir, "alpine")
    private val off = File(dir, "off")

    /** What is seen inside, besides Alpine. Never the folders of the signing key and of the GitHub account. */
    private val shared = listOf("projects", "builds").map { File(files, it) to "/root/$it" }

    val installed get() = File(root, "etc/alpine-release").isFile
    val version get() = File(root, "etc/alpine-release").readText().trim()

    /** Whether the terminal opens in it. */
    var on: Boolean
        get() = installed && !off.exists()
        set(value) { if (value) off.delete() else off.createNewFile() }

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

    /** By name only: most are links that lead nowhere outside. */
    fun has(program: String) = PATH.split(":").any { File(root, it).list()?.contains(program) == true }

    /** Slow. What goes wrong is a [ProjectException], and then nothing changes. */
    fun install(exchange: HttpExchange, base: Base) {
        val answer = exchange.run("GET", base.url, emptyArray(), ByteArray(0))
        if (answer.error.isNotEmpty()) throw ProjectException(answer.error)
        if (answer.status != 200) throw ProjectException("o site do Alpine respondeu ${answer.status}")
        val hash = MessageDigest.getInstance("SHA-256").digest(answer.body).joinToString("") { "%02x".format(it) }
        if (hash != base.sha256) throw ProjectException("o arquivo baixado não é o esperado; tente em outra rede")
        val fresh = File(dir, "novo")
        erase(fresh)
        fresh.mkdirs()
        try {
            val tar = ProcessBuilder("tar", "-xf", "-", "-C", fresh.path).redirectErrorStream(true).start()
            tar.outputStream.use { out -> GZIPInputStream(answer.body.inputStream()).use { it.copyTo(out) } }
            val said = tar.inputStream.bufferedReader().readText()
            if (tar.waitFor() != 0 || !File(fresh, "etc/alpine-release").isFile) throw IOException(said.trim())
            for ((_, name) in shared) File(fresh, name).mkdirs()
            erase(root)
            if (!fresh.renameTo(root)) throw IOException("")
        } catch (e: IOException) {
            erase(fresh)
            throw ProjectException("não foi possível instalar o Alpine; veja se há espaço no celular\n${e.message.orEmpty()}".trim())
        }
        on = true
    }

    /** Slow. Everything installed in it goes too; the projects are not in it. */
    fun remove() {
        erase(dir)
        if (root.exists()) throw ProjectException("não foi possível apagar tudo; feche os programas do Alpine e tente de novo")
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

    /** Alpine's shell, which starts in the folder [at]. */
    fun shell(at: String, project: String): ProcessBuilder {
        for ((folder, _) in shared) folder.mkdirs()
        val command = mutableListOf(File(programs, "libproot.so").path, "--kill-on-exit", "--link2symlink", "-L", "-0", "-r", root.path)
        for (same in ALIKE) if (File(same).exists()) command += listOf("-b", same)
        command += listOf("-b", "${root.path}/tmp:/dev/shm")  // Android has none
        for ((folder, name) in shared) command += listOf("-b", "${folder.path}:$name")
        command += listOf("-w", at, "/bin/sh")
        val builder = ProcessBuilder(command)
        builder.environment().apply {
            clear()
            put("PROOT_LOADER", File(programs, "libproot_loader.so").path)
            put("PROOT_TMP_DIR", cache.path)
            put("PATH", PATH)
            put("HOME", HOME)
            put("USER", "root")
            put("LANG", "C.UTF-8")
            put("TERM", "dumb")
            put("PYTHONUNBUFFERED", "1")  // or what it prints comes only at the end, without a real terminal
            put("MINDSTONE_PROJECT", project)
        }
        return builder
    }

    companion object {
        const val VERSION = "3.25.1"
        const val HOME = "/root"
        private const val PATH = "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin"

        /** Above the first folder there is only itself. */
        private val ABOVE = Regex("""^(/\.\.)+(?=/|$)""")

        /** With the same name inside and outside. */
        private val ALIKE = listOf("/dev", "/proc", "/sys", "/sdcard", "/storage")

        /** The SHA-256 of each is published beside it, in the same folder. */
        private val HASHES = mapOf(
            "arm64-v8a" to ("aarch64" to "ec3045bc27d4fdb0a6f4405f7f8a71058477832225c03f853f062e949d442964"),
            "armeabi-v7a" to ("armv7" to "8613f913a130001b88e2477f6c032da5c170eb7854aff9a5f3e25c6225235469"),
            "x86_64" to ("x86_64" to "b1382140c8e6c1b83d2aa7a1e2f1ea96d049110e9e75f79ea64af63ec0fa5a53"),
            "x86" to ("x86" to "791a9ba30055c227a16aa05a0a21fc8c5c25c148861b0ce238c6082ca892d17e"),
        )

        fun of(context: Context) =
            Linux(context.filesDir, context.cacheDir, File(context.applicationInfo.nativeLibraryDir))

        /** For this phone's processor. */
        fun base(): Base {
            val (arch, hash) = HASHES.getValue(Build.SUPPORTED_ABIS.first { it in HASHES })
            return Base("https://dl-cdn.alpinelinux.org/alpine/v${VERSION.substringBeforeLast('.')}/releases/$arch/" +
                "alpine-minirootfs-$VERSION-$arch.tar.gz", hash)
        }

        fun dns(context: Context): List<String> {
            val network = context.getSystemService(ConnectivityManager::class.java) ?: return emptyList()
            return network.getLinkProperties(network.activeNetwork)?.dnsServers.orEmpty().mapNotNull { it.hostAddress }
        }
    }
}
