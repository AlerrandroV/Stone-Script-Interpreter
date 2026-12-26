package io.github.alerrandrov.mindstone

import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL
import java.net.UnknownHostException
import java.security.MessageDigest
import java.util.zip.DeflaterOutputStream
import org.json.JSONArray
import org.json.JSONObject

/**
 * GitHub for the tests, inside the app: entering with a code, repositories,
 * and git over HTTP with versions made here. The person is always "ana", and
 * the access is made up.
 */
class FakeGitHub {
    class Repo(val private: Boolean) {
        internal val objects = LinkedHashMap<String, Pair<Int, ByteArray>>()

        /** The last version of the main branch; null while empty. */
        var main: String? = null

        /** A version with all of [files], after the last one. */
        fun commit(message: String, vararg files: Pair<String, String>): String {
            val tree = ByteArrayOutputStream()
            for ((name, text) in files.sortedBy { it.first }) {
                tree.write("100644 $name\u0000".toByteArray())
                tree.write(add(BLOB, text.toByteArray()).chunked(2).map { it.toInt(16).toByte() }.toByteArray())
            }
            val who = "Bia <bia@example.com> ${1_700_000_000 + objects.size} +0000"
            val parent = main?.let { "parent $it\n" }.orEmpty()
            val text = "tree ${add(TREE, tree.toByteArray())}\n${parent}author $who\ncommitter $who\n\n$message\n"
            return add(COMMIT, text.toByteArray()).also { main = it }
        }

        private fun add(type: Int, data: ByteArray): String {
            val head = "${listOf("commit", "tree", "blob")[type - 1]} ${data.size}\u0000".toByteArray()
            val id = MessageDigest.getInstance("SHA-1").digest(head + data).joinToString("") { "%02x".format(it) }
            objects[id] = type to data
            return id
        }

        /** Every object made here, as git packs them. */
        internal fun pack(): ByteArray {
            val out = ByteArrayOutputStream()
            fun number(n: Int) = repeat(4) { out.write(n ushr (24 - 8 * it)) }
            out.write("PACK".toByteArray())
            number(2)
            number(objects.size)
            for ((type, data) in objects.values) {
                var rest = data.size ushr 4
                var byte = (type shl 4) or (data.size and 15)
                while (rest > 0) {
                    out.write(byte or 0x80)
                    byte = rest and 0x7f
                    rest = rest ushr 7
                }
                out.write(byte)
                val packed = ByteArrayOutputStream()
                DeflaterOutputStream(packed).use { it.write(data) }
                out.write(packed.toByteArray())
            }
            out.write(MessageDigest.getInstance("SHA-1").digest(out.toByteArray()))
            return out.toByteArray()
        }
    }

    val repos = LinkedHashMap<String, Repo>()
    val asked = mutableListOf<String>()

    /** What happens instead of an answer to an address that contains the key. */
    val broken = mutableMapOf<String, () -> Nothing>()

    /** Answers that end in the middle, by a part of the address. */
    val cut = mutableSetOf<String>()

    /** While true, what is sent waits at the door. */
    @Volatile var holding = false

    /** The code was accepted at the site. */
    @Volatile var accepted = true

    fun offline(part: String = "") = broken.put(part) { throw UnknownHostException() }

    fun open(files: java.io.File, sealer: Sealer) =
        GitHub(files, "id-publico", sealer, ::connect, System::currentTimeMillis) { Thread.sleep(minOf(it, 50)) }

    fun connect(url: URL): HttpURLConnection = object : HttpURLConnection(url) {
        private val sent = ByteArrayOutputStream()
        private var key: String? = null
        @Volatile private var closed = false
        private val answer: Pair<Int, ByteArray> by lazy {
            synchronized(asked) { asked += "$requestMethod $url" }
            while (holding && "/git-receive-pack" in url.path) {
                if (closed) throw IOException("closed")
                Thread.sleep(20)
            }
            broken.entries.firstOrNull { it.key in url.toString() }?.value?.invoke()
            answer(requestMethod, url, sent.toByteArray(), key != null)
        }

        override fun setRequestProperty(name: String, value: String) { if (name == "Authorization") key = value }
        override fun getOutputStream() = sent
        override fun getResponseCode() = answer.first
        override fun getHeaderField(name: String): String? = null
        override fun getErrorStream() = ByteArrayInputStream(answer.second)
        override fun getInputStream() = object : ByteArrayInputStream(answer.second) {
            private val end = if (cut.any { it in url.toString() }) answer.second.size / 2 else -1
            override fun read(b: ByteArray, off: Int, len: Int): Int {
                if (end < 0) return super.read(b, off, len)
                if (pos >= end) throw IOException("cut")
                return super.read(b, off, minOf(len, end - pos))
            }
        }
        override fun connect() = Unit
        override fun usingProxy() = false
        override fun disconnect() { closed = true }
    }

    private fun answer(method: String, url: URL, body: ByteArray, signedIn: Boolean): Pair<Int, ByteArray> {
        fun json(o: Any, code: Int = 200) = code to o.toString().toByteArray()
        if (url.host == "api.github.com") {
            if (!signedIn) return 401 to ByteArray(0)
            return when {
                url.path == "/user" -> json(JSONObject().put("login", "ana").put("id", 42))
                url.path != "/user/repos" -> 404 to ByteArray(0)
                method == "GET" -> json(JSONArray(if ("page=1" in url.query.split('&')) repos.map { described(it.key) } else emptyList<Any>()))
                else -> {
                    val o = JSONObject(body.decodeToString())
                    val name = "ana/" + o.getString("name")
                    if (name in repos) return json(JSONObject().put("message", "name already exists on this account"), 422)
                    repos[name] = Repo(o.getBoolean("private"))
                    json(described(name), 201)
                }
            }
        }
        if (url.path == "/login/device/code") {
            return json(JSONObject().put("device_code", "d").put("user_code", "WDJB-MJHT").put("expires_in", 900).put("interval", 1))
        }
        if (url.path == "/login/oauth/access_token") {
            return json(if (accepted) JSONObject().put("access_token", "inventado").put("scope", "repo")
                else JSONObject().put("error", "authorization_pending"))
        }
        val name = url.path.trim('/').split('/').take(2).joinToString("/")
        val repo = repos[name] ?: return (if (signedIn) 404 else 401) to ByteArray(0)
        val sends = "git-receive-pack" in url.toString()
        if (!signedIn && (repo.private || sends)) return 401 to ByteArray(0)
        return 200 to when {
            method == "GET" -> refs(repo, sends)
            !sends -> line("NAK\n") + repo.pack()
            else -> {
                // "OLD NEW refs/heads/main\0…", and the versions, which are not looked at.
                val command = body.decodeToString(4, 200).substringBefore('\u0000').split(' ')
                check(command[0] == (repo.main ?: NONE)) { "over what is there" }
                repo.main = command[1]
                line("unpack ok\n") + line("ok ${command[2]}\n") + "0000".toByteArray()
            }
        }
    }

    private fun described(name: String) = JSONObject().put("full_name", name).put("private", repos.getValue(name).private)
        .put("description", JSONObject.NULL).put("permissions", JSONObject().put("push", true))

    private fun refs(repo: Repo, sends: Boolean): ByteArray {
        val service = line("# service=git-${if (sends) "receive" else "upload"}-pack\n") + "0000".toByteArray()
        val can = if (sends) "report-status" else "symref=HEAD:refs/heads/main"
        val list = repo.main.let {
            if (it == null) line("$NONE capabilities^{}\u0000$can\n")
            else if (sends) line("$it refs/heads/main\u0000$can\n")
            else line("$it HEAD\u0000$can\n") + line("$it refs/heads/main\n")
        }
        return service + list + "0000".toByteArray()
    }

    private fun line(text: String) = ("%04x".format(text.length + 4) + text).toByteArray()

    private companion object {
        const val COMMIT = 1
        const val TREE = 2
        const val BLOB = 3
        val NONE = "0".repeat(40)
    }
}

/** Not a secret, but not readable either. */
object ReversedSealer : Sealer {
    override fun seal(data: ByteArray) = data.reversedArray()
    override fun open(data: ByteArray) = data.reversedArray()
}
