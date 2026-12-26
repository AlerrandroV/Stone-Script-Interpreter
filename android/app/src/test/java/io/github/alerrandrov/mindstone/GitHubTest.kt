package io.github.alerrandrov.mindstone

import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.IOException
import java.net.HttpURLConnection
import java.net.SocketTimeoutException
import java.net.URL
import java.net.UnknownHostException
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder

/** Talking to GitHub, with another site in its place. No token here is real. */
class GitHubTest {
    @get:Rule val folder = TemporaryFolder()

    /** What a site answers, in order; and what was asked. */
    private class FakeSite {
        class Asked(val method: String, val url: String, val headers: Map<String, String>, val body: String)
        class Answer(val code: Int, val body: String = "", val headers: Map<String, String> = emptyMap(), val problem: IOException? = null)

        val asked = mutableListOf<Asked>()
        val answers = ArrayDeque<Answer>()
        var closed = 0

        fun says(code: Int, body: String = "", vararg headers: Pair<String, String>) = answers.add(Answer(code, body, headers.toMap()))
        fun breaks(problem: IOException) = answers.add(Answer(0, problem = problem))

        fun connect(url: URL): HttpURLConnection = object : HttpURLConnection(url) {
            private val sent = ByteArrayOutputStream()
            private val given = mutableMapOf<String, String>()
            private val answer by lazy {
                asked += Asked(requestMethod, url.toString(), given, sent.toString("UTF-8"))
                val next = answers.removeFirst()
                next.problem?.let { throw it }
                next
            }

            override fun setRequestProperty(key: String, value: String) { given[key] = value }
            override fun getOutputStream() = sent
            override fun getResponseCode() = answer.code
            override fun getHeaderField(name: String) = answer.headers[name]
            override fun getInputStream() = if (answer.code >= 400) throw IOException("error") else ByteArrayInputStream(answer.body.toByteArray())
            override fun getErrorStream() = ByteArrayInputStream(answer.body.toByteArray())
            override fun connect() = Unit
            override fun usingProxy() = false
            override fun disconnect() { closed++ }
        }
    }

    private val site = FakeSite()
    private var now = 1_000_000L
    private val slept = mutableListOf<Long>()
    private val reversed = object : Sealer {
        override fun seal(data: ByteArray) = data.reversedArray()
        override fun open(data: ByteArray) = data.reversedArray()
    }
    private val github by lazy {
        GitHub(folder.root, "id-publico", reversed, site::connect, { now }, { slept += it; now += it })
    }

    private fun problem(work: () -> Unit): String {
        try {
            work()
        } catch (e: ProjectException) {
            assertFalse("the access is in the message", "segredo" in e.message!!)
            assertNull("the library's own error goes along", e.cause)
            return e.message!!
        }
        fail("nothing was wrong")
        throw AssertionError()
    }

    private fun code(interval: Int = 5) =
        """{"device_code":"dispositivo","user_code":"WDJB-MJHT","verification_uri":"https://github.com/login/device","expires_in":900,"interval":$interval}"""

    private fun signIn(expires: Long = 28800) {
        site.says(200, code())
        site.says(200, """{"access_token":"segredo1","refresh_token":"segredo-r1","expires_in":$expires,"scope":"repo","token_type":"bearer"}""")
        site.says(200, """{"login":"ana","id":42}""")
        assertTrue(github.waitFor(github.startLogin()) { false })
        site.asked.clear()
        slept.clear()
    }

    @Test
    fun signsInWithACode() {
        assertNull(github.user)
        site.says(200, code())
        site.says(200, """{"error":"authorization_pending"}""")
        site.says(200, """{"error":"slow_down","interval":10}""")
        site.breaks(UnknownHostException())  // the phone changes networks while the browser is open
        site.says(200, """{"access_token":"segredo1","scope":"repo","token_type":"bearer"}""")
        site.says(200, """{"login":"ana","id":42}""")
        val code = github.startLogin()
        assertEquals("WDJB-MJHT", code.userCode)
        assertTrue(github.waitFor(code) { false })
        assertEquals(listOf(5000L, 5000L, 10000L, 10000L), slept)
        assertEquals("ana", github.user?.login)
        assertEquals("42+ana@users.noreply.github.com", github.user?.privateEmail)
        val (start, ask) = site.asked
        assertEquals("https://github.com/login/device/code", start.url)
        assertEquals("client_id=id-publico&scope=repo+offline_access", start.body)
        assertEquals("https://github.com/login/oauth/access_token", ask.url)
        assertTrue("device_code=dispositivo" in ask.body && "client_secret" !in ask.body)
        assertEquals("Bearer segredo1", site.asked.last().headers["Authorization"])
        // Still in after the app closes.
        assertEquals("ana", GitHub(folder.root, "id-publico", reversed, site::connect, { now }, {}).user?.login)
        github.signOut()
        assertNull(github.user)
        assertEquals(emptyList<File>(), File(folder.root, "github").listFiles().orEmpty().toList())
    }

    @Test
    fun loginProblemsAreExplained() {
        val said = listOf("expired_token", "access_denied", "device_flow_disabled", "incorrect_client_credentials").map {
            site.says(200, code())
            site.says(200, """{"error":"$it"}""")
            problem { github.waitFor(github.startLogin()) { false } }
        }
        assertEquals(said.toString(), 4, said.toSet().size)
        // The person took the permission away on the site.
        site.says(200, code())
        site.says(200, """{"access_token":"segredo1","scope":"","token_type":"bearer"}""")
        assertTrue("permissão" in problem { github.waitFor(github.startLogin()) { false } })
        // Nobody typed the code.
        site.says(200, code(interval = 400))
        repeat(3) { site.says(200, """{"error":"authorization_pending"}""") }
        assertTrue("venceu" in problem { github.waitFor(github.startLogin()) { false } })
        assertNull(github.user)
    }

    @Test
    fun loginStopsWhenAsked() {
        site.says(200, code())
        val code = github.startLogin()
        assertFalse(github.waitFor(code) { true })
        assertEquals(1, site.asked.size)
    }

    @Test
    fun withoutAClientIdThereIsNoGitHub() {
        val none = GitHub(folder.root, "", reversed, site::connect, { now }, {})
        assertFalse(none.available)
        assertTrue("GitHub" in problem { none.startLogin() })
        assertEquals(0, site.asked.size)
    }

    @Test
    fun anOldAccessIsRenewedOnce() {
        signIn()
        now += 28800_000L - 299_000L
        site.says(200, """{"access_token":"segredo2","refresh_token":"segredo-r2","expires_in":28800,"scope":"repo"}""")
        site.says(200, "[]")
        site.says(200, "[]")
        github.repos(1)
        github.repos(2)
        assertEquals(3, site.asked.size)
        assertTrue("grant_type=refresh_token" in site.asked[0].body && "refresh_token=segredo-r1" in site.asked[0].body)
        assertEquals(listOf("Bearer segredo2", "Bearer segredo2"), site.asked.drop(1).map { it.headers["Authorization"] })
        // Written down before it was used: the old one no longer works.
        assertEquals("ana", GitHub(folder.root, "id-publico", reversed, site::connect, { now }, {}).user?.login)
        assertEquals(listOf("acesso"), File(folder.root, "github").list()!!.toList())
    }

    @Test
    fun aRefusedRenewalAsksToSignInAgain() {
        signIn()
        now += 30000_000L
        site.says(200, """{"error":"bad_refresh_token"}""")
        assertTrue("Entre de novo" in problem { github.repos(1) })
        assertNull(github.user)
        // Without internet it is another thing: the access stays.
        signIn()
        now += 30000_000L
        site.breaks(UnknownHostException())
        assertTrue("internet" in problem { github.repos(1) })
        assertEquals("ana", github.user?.login)
    }

    @Test
    fun aDamagedFileIsNotSignedIn() {
        signIn()
        File(folder.root, "github/acesso").writeText("lixo")
        assertNull(GitHub(folder.root, "id-publico", reversed, site::connect, { now }, {}).user)
    }

    @Test
    fun listsAndMakesRepositories() {
        signIn()
        site.says(200, """[{"full_name":"ana/jogo","private":true,"description":null,"permissions":{"push":true}},
            {"full_name":"bia/outro","private":false,"description":"Um jogo","permissions":{"push":false}}]""")
        assertEquals(
            listOf(GitHubRepo("ana/jogo", true, null, true), GitHubRepo("bia/outro", false, "Um jogo", false)),
            github.repos(1),
        )
        site.says(201, """{"full_name":"ana/novo","private":true,"permissions":{"push":true}}""")
        assertEquals("ana/novo", github.createRepo("novo", true).fullName)
        assertEquals("https://api.github.com/user/repos", site.asked.last().url)
        assertEquals("""{"name":"novo","private":true}""", site.asked.last().body)
        site.says(422, """{"message":"Repository creation failed.","errors":[{"message":"name already exists on this account"}]}""")
        assertTrue("Já existe" in problem { github.createRepo("novo", true) })
    }

    @Test
    fun problemsWithTheSiteAreExplained() {
        signIn()
        val said = listOf<() -> Unit>(
            { site.says(401) }, { site.says(403) }, { site.says(403, "", "x-ratelimit-remaining" to "0") }, { site.says(404) },
            { site.says(503) }, { site.breaks(UnknownHostException()) }, { site.breaks(SocketTimeoutException()) },
        ).map {
            it()
            problem { github.repos(1) }
        }
        assertEquals(said.toString(), said.size, said.toSet().size)
    }

    // --- git ---

    private val repo = "https://github.com/ana/jogo"

    private fun read(c: GitHubConnection): String {
        val out = ByteArrayOutputStream()
        val part = ByteArray(5)
        while (true) {
            val n = c.read(part)
            if (n == 0) return out.toString("UTF-8")
            out.write(part, 0, n)
        }
    }

    @Test
    fun gitAsksAndSends() {
        signIn()
        val c = github.connection()
        site.says(200, "referencias")
        c.open("$repo/info/refs?service=git-receive-pack", "")
        assertEquals("referencias", read(c))
        c.close()
        site.says(200, "ok")
        c.open("$repo/git-receive-pack", "application/x-git-receive-pack-request")
        c.write("pac".toByteArray())
        c.write("ote".toByteArray())
        assertEquals("ok", read(c))
        c.close()
        val (get, post) = site.asked
        assertEquals("GET", get.method)
        assertEquals("POST", post.method)
        assertEquals("pacote", post.body)
        assertEquals("application/x-git-receive-pack-request", post.headers["Content-Type"])
        val basic = java.util.Base64.getEncoder().encodeToString("x-access-token:segredo1".toByteArray())
        assertEquals(listOf("Basic $basic", "Basic $basic"), site.asked.map { it.headers["Authorization"] })
    }

    @Test
    fun aPublicRepositoryNeedsNoAccess() {
        site.says(200, "x")
        github.connection().open("$repo/info/refs?service=git-upload-pack", "")
        assertNull(site.asked.single().headers["Authorization"])
        site.says(401)
        assertTrue("entre no GitHub" in problem { github.connection().open("$repo/info/refs?service=git-upload-pack", "") })
    }

    @Test
    fun theAccessGoesOnlyToGitHub() {
        signIn()
        for (url in listOf(
            "http://github.com/ana/jogo", "https://github.com.evil.com/ana/jogo", "https://evil.com/github.com/jogo",
            "https://x@evil.com/ana/jogo", "https://github.com:8443/ana/jogo",
            "https://github.com@evil.com/ana/jogo", "https://github.com\\@evil.com/ana/jogo", "https://evilgithub.com/ana/jogo",
            "file:///data/x", "https://gist.github.com/ana/jogo", "ftp://github.com/x", "",
        )) {
            problem { github.connection().open("$url/info/refs?service=git-upload-pack", "") }
        }
        assertEquals("a connection was opened", 0, site.asked.size)
        for (to in listOf("https://evil.com/ana/jogo", "http://github.com/ana/jogo", "//evil.com/ana/jogo")) {
            site.says(301, "", "Location" to "$to/info/refs?service=git-upload-pack")
            problem { github.connection().open("$repo/info/refs?service=git-upload-pack", "") }
        }
        assertEquals("followed out", 3, site.asked.size)
    }

    /** Neither the name nor the password of an address from a PC goes out: only this app's access, to the plain address. */
    @Test
    fun anAddressFromAPcIsAskedPlain() {
        signIn()
        for (url in listOf("https://ana:1@github.com/ana/jogo", "https://ana@github.com/ana/jogo.git", "git@github.com:ana/jogo.git")) {
            site.says(200, "x")
            github.connection().open("$url/info/refs?service=git-upload-pack", "")
            assertEquals("https://github.com/ana/jogo/info/refs?service=git-upload-pack", site.asked.last().url)
        }
    }

    @Test
    fun aRenamedRepositoryIsFollowed() {
        signIn()
        val c = github.connection()
        site.says(301, "", "Location" to "https://github.com/ana/novo/info/refs?service=git-upload-pack")
        site.says(200, "x")
        c.open("$repo/info/refs?service=git-upload-pack", "")
        site.says(200, "y")
        c.open("$repo/git-upload-pack", "application/x-git-upload-pack-request")
        assertEquals("y", read(c))
        assertEquals("https://github.com/ana/novo/git-upload-pack", site.asked.last().url)
        repeat(9) { site.says(301, "", "Location" to "https://github.com/ana/jogo/info/refs?service=git-upload-pack") }
        problem { github.connection().open("$repo/info/refs?service=git-upload-pack", "") }
    }

    @Test
    fun cancelClosesTheConnection() {
        val c = github.connection()
        site.says(200, "x")
        c.open("$repo/info/refs?service=git-upload-pack", "")
        c.cancel()
        assertEquals(1, site.closed)
        assertEquals("Cancelado", problem { c.open("$repo/git-upload-pack", "tipo") })
    }

    @Test
    fun readsLinksToARepository() {
        for (text in listOf(
            "https://github.com/ana/jogo", "https://github.com/ana/jogo.git", "https://github.com/ana/jogo/", " github.com/ana/jogo ",
            "https://www.github.com/ana/jogo", "https://GitHub.com/ana/jogo", "ana/jogo", "https://tok@github.com/ana/jogo.git",
            "git@github.com:ana/jogo.git", "ssh://git@github.com/ana/jogo.git",
        )) assertEquals(text, "ana/jogo", GitHubUrl.parse(text))
        for (text in listOf(
            "", "jogo", "git@evil.com:ana/jogo.git", "git@github.com.evil.com:ana/jogo", "https://gitlab.com/ana/jogo", "https://github.com/ana", "https://github.com/ana/jogo/tree/main",
            "https://github.com/ana/..", "https://evil.com/github.com/ana/jogo", "ana/jo go", "http://github.com/ana/jogo",
        )) assertNull(text, GitHubUrl.parse(text))
        assertEquals("https://github.com/ana/jogo", GitHubUrl.of("ana/jogo"))
        assertEquals("Meu-Jogo-acao", GitHubUrl.suggest("Meu Jogo ação"))
        assertEquals("jogo", GitHubUrl.suggest("日本"))
    }
}
