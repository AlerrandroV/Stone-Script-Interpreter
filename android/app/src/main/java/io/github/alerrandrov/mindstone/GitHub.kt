package io.github.alerrandrov.mindstone

import android.content.Context
import androidx.annotation.VisibleForTesting
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.IOException
import java.io.InputStream
import java.net.HttpURLConnection
import java.net.SocketTimeoutException
import java.net.URL
import java.net.URLEncoder
import java.net.UnknownHostException
import kotlin.io.encoding.Base64
import kotlin.io.encoding.ExperimentalEncodingApi
import org.json.JSONArray
import org.json.JSONException
import org.json.JSONObject

data class GitHubRepo(val fullName: String, val private: Boolean, val description: String?, val canPush: Boolean)

/** The person types [userCode] at [page], where GitHub asks whether this app may enter. */
class DeviceCode(val userCode: String, val page: String, internal val device: String, val expires: Long, internal val interval: Long)

/**
 * The person's account at GitHub: entering with a code, which leaves the
 * password between them and the site; the repositories; and the requests of
 * git. All of it is slow, so off the main thread. A problem is a
 * [ProjectException], whose message never has the access, nor what the
 * libraries say, which might.
 */
class GitHub(
    files: File,
    private val clientId: String,
    sealer: Sealer,
    private val connect: (URL) -> HttpURLConnection,
    private val now: () -> Long,
    private val sleep: (Long) -> Unit,
) {
    private val store = GitHubAccess(files, sealer)

    /** False in an app built without a Client ID. */
    val available get() = clientId.isNotEmpty()

    /** Who signed in here; null if nobody did. */
    val user: GitHubUser? get() = synchronized(LOCK) { store.load()?.user }

    fun signOut() = synchronized(LOCK) { store.forget() }

    // --- entering ---

    fun startLogin(): DeviceCode {
        if (!available) throw ProjectException("Este app foi compilado sem o cadastro no GitHub")
        val o = form("$SITE/login/device/code", "client_id" to clientId, "scope" to "repo offline_access")
        o.optString("error").ifEmpty { null }?.let { throw refused(it) }
        return understood {
            // The page comes from the site, but the person will trust it: only this one.
            DeviceCode(o.getString("user_code"), "$SITE/login/device", o.getString("device_code"),
                now() + o.getLong("expires_in") * 1000, o.optLong("interval", 5) * 1000)
        }
    }

    /** Waits for the person to answer at the site; false if [cancelled] first. */
    fun waitFor(code: DeviceCode, cancelled: () -> Boolean): Boolean {
        var interval = code.interval
        while (!cancelled()) {
            if (now() + interval >= code.expires) throw refused("expired_token")
            sleep(interval)
            if (cancelled()) break
            val o = try {
                form("$SITE/login/oauth/access_token", "client_id" to clientId, "device_code" to code.device,
                    "grant_type" to "urn:ietf:params:oauth:grant-type:device_code")
            } catch (e: OfflineException) {
                continue  // changing networks, with the browser in front
            }
            when (val error = o.optString("error")) {
                "authorization_pending" -> Unit
                "slow_down" -> interval = maxOf(interval + 1000, o.optLong("interval") * 1000)
                "" -> {
                    if ("repo" !in o.optString("scope").split(',', ' ')) {
                        throw ProjectException("O GitHub não deu a permissão de usar os repositórios. Entre de novo e aceite-a")
                    }
                    val token = understood { o.getString("access_token") }
                    val who = understood { JSONObject(send("GET", "$API/user", bearer(token)).body).let { GitHubUser(it.getLong("id"), it.getString("login")) } }
                    synchronized(LOCK) { store.save(access(who, o)) }
                    return true
                }
                else -> throw refused(error)
            }
        }
        return false
    }

    private fun access(who: GitHubUser, o: JSONObject) = understood {
        val seconds = o.optLong("expires_in")
        Access(who, o.getString("access_token"), o.optString("refresh_token").ifEmpty { null }, if (seconds > 0) now() + seconds * 1000 else 0)
    }

    private fun refused(error: String) = ProjectException(when (error) {
        "expired_token", "incorrect_device_code" -> "O código venceu. Peça outro"
        "access_denied" -> "A entrada foi recusada no site do GitHub"
        "device_flow_disabled" -> "O cadastro deste app no GitHub não aceita entrar por código: falta marcar Enable Device Flow"
        "incorrect_client_credentials", "Not Found" -> "O GitHub não conhece o Client ID deste app"
        else -> "O GitHub não deixou entrar ($error)"
    })

    /**
     * The access, renewed when it is about to end; null if nobody signed in.
     * One at a time: renewing twice would leave a dead one behind.
     */
    private fun token(): String? = synchronized(LOCK) {
        val access = store.load() ?: return null
        if (access.expires == 0L || now() < access.expires - MARGIN) return access.token
        val o = access.refresh?.let {
            form("$SITE/login/oauth/access_token", "client_id" to clientId, "grant_type" to "refresh_token", "refresh_token" to it)
        }
        if (o == null || o.has("error")) {
            store.forget()
            throw ProjectException(AGAIN)
        }
        val next = access(access.user, o)
        store.save(next)
        next.token
    }

    // --- repositories ---

    /** The person's, those changed last first, by pages from 1; an empty one is the end. */
    fun repos(page: Int): List<GitHubRepo> {
        val list = send("GET", "$API/user/repos?sort=pushed&per_page=50&page=$page", signed())
        return understood { JSONArray(list.body).let { a -> List(a.length()) { repo(a.getJSONObject(it)) } } }
    }

    /** An empty one, in the person's own account. */
    fun createRepo(name: String, private: Boolean): GitHubRepo {
        val body = "{\"name\":${JSONObject.quote(name)},\"private\":$private}"
        val reply = send("POST", "$API/user/repos", signed(), body, "application/json", also = 422)
        if (reply.code == 422) {
            throw ProjectException(
                if ("already exists" in reply.body) "Já existe um repositório \"$name\" na sua conta. Use outro nome"
                else "O GitHub não aceitou o nome \"$name\"",
            )
        }
        return understood { repo(JSONObject(reply.body)) }
    }

    private fun repo(o: JSONObject) = GitHubRepo(
        o.getString("full_name"), o.getBoolean("private"), if (o.isNull("description")) null else o.getString("description"),
        o.optJSONObject("permissions")?.optBoolean("push") == true,
    )

    private fun signed() = bearer(token() ?: throw ProjectException("Entre no GitHub antes"))

    private fun bearer(token: String) = "Bearer $token"

    // --- requests ---

    private class Reply(val code: Int, val body: String)

    private fun form(url: String, vararg fields: Pair<String, String>): JSONObject {
        val body = fields.joinToString("&") { (k, v) -> "$k=${URLEncoder.encode(v, "UTF-8")}" }
        val reply = send("POST", url, null, body, "application/x-www-form-urlencoded", also = 400)
        return understood { JSONObject(reply.body) }
    }

    /** One request with a small answer. A code of error is a problem, but for [also]. */
    private fun send(method: String, url: String, authorization: String?, body: String? = null, type: String? = null, also: Int = 0): Reply {
        val c = begin(url, method, authorization)
        return online {
            c.setRequestProperty("Accept", if (url.startsWith(API)) "application/vnd.github+json" else "application/json")
            try {
                if (body != null) {
                    c.doOutput = true
                    c.setRequestProperty("Content-Type", type!!)
                    c.outputStream.use { it.write(body.encodeToByteArray()) }
                }
                val code = c.responseCode
                if (code != also) problem(c, code, authorization != null)?.let { throw it }
                Reply(code, (if (code >= 400) c.errorStream else c.inputStream)?.use { limited(it) }.orEmpty())
            } finally {
                c.disconnect()
            }
        }
    }

    private fun limited(input: InputStream): String {
        val out = ByteArrayOutputStream()
        val part = ByteArray(16 * 1024)
        while (true) {
            val n = input.read(part)
            if (n < 0) return out.toByteArray().decodeToString()
            out.write(part, 0, n)
            if (out.size() > MAX_ANSWER) throw IOException()
        }
    }

    internal fun begin(url: String, method: String, authorization: String?): HttpURLConnection {
        val c = connect(GitHubUrl.checked(url))
        c.requestMethod = method
        c.connectTimeout = 20_000
        c.readTimeout = 60_000
        c.instanceFollowRedirects = false
        c.useCaches = false
        // GitHub answers git by this name.
        c.setRequestProperty("User-Agent", "git/2.0 (mindstone)")
        if (authorization != null) c.setRequestProperty("Authorization", authorization)
        return c
    }

    /** What a code of error means; null if it is not one. */
    internal fun problem(c: HttpURLConnection, code: Int, signedIn: Boolean): ProjectException? = when {
        code in 200..299 -> null
        code == 401 && signedIn -> ProjectException(AGAIN)
        code == 401 -> ProjectException("Repositório não encontrado, ou privado. Se ele for seu, entre no GitHub antes")
        code == 429 || (code == 403 && c.getHeaderField("x-ratelimit-remaining") == "0") ->
            ProjectException("O GitHub pediu para esperar: foram pedidos demais. Tente daqui a alguns minutos")
        code == 403 -> ProjectException("Sua conta não tem permissão para isso neste repositório")
        code == 404 -> ProjectException("O GitHub não encontrou o repositório. Ele pode ter sido apagado, ou ser privado de outra conta")
        else -> ProjectException("O GitHub respondeu com um problema ($code). Tente mais tarde")
    }

    /** Requests for git, which asks for them one after the other. */
    @OptIn(ExperimentalEncodingApi::class)
    fun connection() = GitHubConnection(this) { token()?.let { "Basic " + Base64.encode("x-access-token:$it".encodeToByteArray()) } }

    /** The id of the newest version in a branch of a repository; "" if there is none. */
    internal fun lastVersion(connection: GitHubConnection, url: String, branch: String): String {
        connection.open("$url/info/refs?service=git-upload-pack", "")
        val out = ByteArrayOutputStream()
        val part = ByteArray(16 * 1024)
        while (true) {
            val n = connection.read(part)
            if (n == 0) break
            out.write(part, 0, n)
            if (out.size() > MAX_ANSWER) throw ProjectException("O repositório tem ramos demais")
        }
        val line = Regex("([0-9a-f]{40}) ${Regex.escape("refs/heads/$branch")}[\\n\u0000]")
        return line.find(out.toByteArray().decodeToString())?.groupValues?.get(1).orEmpty()
    }

    companion object {
        private const val MAX_ANSWER = 8 shl 20

        /** In the place of the real one, in the tests of the screens. */
        @VisibleForTesting
        internal var instead: GitHub? = null

        fun of(context: Context): GitHub = instead ?: GitHub(
            context.applicationContext.filesDir, context.getString(R.string.github_client_id), KeystoreSealer(),
            { it.openConnection() as HttpURLConnection }, System::currentTimeMillis, Thread::sleep,
        )

        private const val SITE = "https://github.com"
        private const val API = "https://api.github.com"
        private const val MARGIN = 5 * 60_000L
        private const val AGAIN = "O acesso ao GitHub venceu ou foi cancelado. Entre de novo"
        private val LOCK = Any()

        /** Makes messages of what goes wrong on the way. */
        internal fun <T> online(work: () -> T): T = try {
            work()
        } catch (e: UnknownHostException) {
            throw OfflineException("Sem internet, ou o GitHub está fora do ar")
        } catch (e: SocketTimeoutException) {
            throw OfflineException("O GitHub demorou demais para responder")
        } catch (e: IOException) {
            throw OfflineException("A conexão com o GitHub caiu")
        }

        private fun <T> understood(work: () -> T): T = try {
            work()
        } catch (e: JSONException) {
            throw ProjectException("O GitHub respondeu de um jeito que este app não entende")
        }
    }
}

/** The network, not GitHub, is the problem. */
class OfflineException(message: String) : ProjectException(message)
