package io.github.alerrandrov.mindstone

import java.io.ByteArrayOutputStream
import java.io.File
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder

/** `wget` and `curl` of the terminal, with another site in the real one's place. */
class DownloadCommandTest {
    @get:Rule val folder = TemporaryFolder()

    private val asked = mutableListOf<String>()
    private var status = 200
    private var body = "um\ndois".toByteArray()

    private fun connect(url: URL): HttpURLConnection = object : HttpURLConnection(url) {
        private val given = sortedMapOf<String, String>()
        private val sent = ByteArrayOutputStream()
        override fun setRequestMethod(method: String) { this.method = method }
        override fun setRequestProperty(key: String, value: String) { given[key] = value }
        override fun getOutputStream() = sent
        override fun getResponseCode() = status.also { asked += "$requestMethod $url ${given - "User-Agent"} $sent" }
        override fun getHeaderFields() = mapOf<String?, List<String>>(null to listOf("HTTP/1.1 $status"), "X-A" to listOf("1"))
        override fun getInputStream() = if (status >= 400) throw IOException() else body.inputStream()
        override fun getErrorStream() = body.inputStream()
        override fun connect() = Unit
        override fun usingProxy() = false
        override fun disconnect() = Unit
    }

    private fun run(line: String): String {
        val words = splitWords(line)
        val command = DownloadCommand.parse(words[0], words.drop(1))
        return command.run(HttpExchange(::connect)) { path ->
            if (path.startsWith("..")) throw ProjectException("não é um arquivo deste projeto: $path")
            File(folder.root, path)
        }
    }

    private fun problem(line: String): String {
        val before = asked.size
        try {
            run(line)
        } catch (e: ProjectException) {
            if (status == 200) assertEquals(line, before, asked.size)  // nothing left the phone
            return e.message!!
        }
        fail("accepted: $line")
        return ""
    }

    private fun files() = folder.root.list()!!.sorted()

    @Test
    fun wget() {
        assertTrue("fase 1.txt" in run("wget https://a.example/x/fase%201.txt?v=2"))
        assertEquals("GET https://a.example/x/fase%201.txt?v=2 {} ", asked.last())
        assertEquals("um\ndois", File(folder.root, "fase 1.txt").readText())
        run("wget -q https://a.example/")
        run("wget https://a.example -O outro.txt")
        assertEquals(listOf("fase 1.txt", "index.html", "outro.txt"), files())

        assertTrue("-O" in problem("wget https://b.example/index.html"))
        body = "novo".toByteArray()
        run("wget -O index.html https://b.example/")
        assertEquals("novo", File(folder.root, "index.html").readText())
        status = 404
        assertEquals("o site respondeu 404", problem("wget https://a.example/nada.txt"))
        assertEquals("o site respondeu 404", problem("wget -O index.html https://a.example/nada.txt"))
        assertEquals("novo", File(folder.root, "index.html").readText())
        assertEquals(listOf("fase 1.txt", "index.html", "outro.txt"), files())
    }

    @Test
    fun namesThatAreNotFiles() {
        for (path in listOf("%2e%2e", "a%2Fb", "%2e%2e%2Fx", ".x", "a%00b")) {
            assertTrue("-O" in problem("wget https://a.example/$path"))
        }
        assertEquals(emptyList<String>(), files())
    }

    @Test
    fun curl() {
        assertEquals("um\ndois\n", run("curl https://a.example/"))
        run("curl -sSL https://a.example/ -X put -H 'X-Key: k: v' -H Accept:x -d 'a=1&b=2'")
        assertEquals("PUT https://a.example/ {Accept=x, Content-Type=application/x-www-form-urlencoded, X-Key=k: v} a=1&b=2", asked.last())
        run("curl -d oi -H 'content-type: text/plain' https://a.example/")
        assertEquals("POST https://a.example/ {content-type=text/plain} oi", asked.last())
        assertEquals("200\nX-A: 1\n", run("curl -I https://a.example/"))
        assertTrue(asked.last().startsWith("HEAD "))

        assertTrue("a.txt" in run("curl -o a.txt https://a.example/"))
        run("curl -o a.txt https://a.example/")  // asked for by its name, it changes
        run("curl -O https://a.example/b.txt")
        assertEquals(listOf("a.txt", "b.txt"), files())

        status = 500
        assertEquals("um\ndois\n${Transcript.dim("[o site respondeu 500]")}\n", run("curl https://a.example/"))
        assertEquals("o site respondeu 500", problem("curl -o a.txt https://a.example/"))
    }

    @Test
    fun whatTheTerminalCannotShow() {
        body = byteArrayOf(1, 0, 2)
        try {
            run("curl https://a.example/")
            fail("showed it")
        } catch (e: ProjectException) {
            assertTrue("-o" in e.message!!)
        }
        body = "linha\n".repeat(3000).toByteArray()
        val shown = run("curl https://a.example/")
        assertTrue(shown.lines().size < 1010 && "-o" in shown)
        body = ByteArray(5_000_000) { 'x'.code.toByte() }
        assertTrue(run("curl https://a.example/").length < 200_000)
        body = ByteArray(0)
        assertEquals("", run("curl https://a.example/"))
    }

    @Test
    fun whatItDoesNotDo() {
        for (line in listOf("wget", "curl", "wget -r https://a.example/", "curl -k https://a.example/", "curl --data x https://a.example/",
            "wget -O", "curl https://a.example/ -H", "wget https://a.example/ https://b.example/", "curl -X TRACE https://a.example/",
            "curl -X GET -d x https://a.example/", "curl -H semvalor https://a.example/", "curl -H 'A: é' https://a.example/", "curl -d @a.txt https://a.example/")) {
            val message = problem(line)
            assertTrue("$line: $message", "wget LINK" in message && "curl LINK" in message)
        }
        assertTrue("-o" in problem("curl https://a.example/ | grep x"))
        assertTrue("-o" in problem("curl https://a.example/ > x"))
        for (url in listOf("http://a.example/", "a.example", "https://", "ftp://a.example", "https://u:p@a.example/", "https://a.example/é")) {
            assertTrue(url, "https://" in problem("wget $url"))
        }
        assertEquals("não é um arquivo deste projeto: ../x", problem("wget -O ../x https://a.example/"))
        assertEquals("não é um arquivo deste projeto: ../x", problem("curl -o ../x https://a.example/"))
        assertEquals(emptyList<String>(), files())
    }

    @Test
    fun cancelledLeavesNothing() {
        val exchange = HttpExchange(::connect).apply { cancel() }
        try {
            DownloadCommand.parse("wget", listOf("https://a.example/x")).run(exchange) { File(folder.root, it) }
            fail("went on")
        } catch (e: ProjectException) {
            assertEquals("cancelado", e.message)
        }
        assertFalse(folder.root.list()!!.isNotEmpty())
    }
}
