package io.github.alerrandrov.mindstone

import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.IOException
import java.io.InputStream
import java.net.ConnectException
import java.net.HttpURLConnection
import java.net.SocketTimeoutException
import java.net.URL
import java.net.UnknownHostException
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import javax.net.ssl.SSLHandshakeException
import kotlin.concurrent.thread
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

/** A request of a game's `http`, with another site in the real one's place. */
class HttpExchangeTest {
    private class Asked(val method: String, val url: String, val headers: Map<String, String>, val body: String?)

    private val asked = mutableListOf<Asked>()
    private val answers = ArrayDeque<(HttpURLConnection) -> Triple<Int, Map<String, List<String>>, InputStream?>>()
    private var closed = 0
    private var onClose = {}

    private fun says(code: Int, body: String = "", vararg headers: Pair<String, String>) {
        answers.add { Triple(code, headers.groupBy({ it.first }, { it.second }), body.byteInputStream()) }
    }
    private fun breaks(problem: Exception) = answers.add { throw problem }

    private fun connect(url: URL): HttpURLConnection = object : HttpURLConnection(url) {
        private val given = mutableMapOf<String, String>()
        private var sent: ByteArrayOutputStream? = null
        private val answer by lazy {
            asked += Asked(requestMethod, url.toString(), given, sent?.toString("UTF-8"))
            assertFalse(instanceFollowRedirects || useCaches)
            assertTrue(readTimeout in 1..30_000 && connectTimeout in 1..30_000)
            answers.removeFirst()(this)
        }
        override fun setRequestMethod(method: String) { this.method = method }  // Java's knows no PATCH; Android's does
        override fun setRequestProperty(key: String, value: String) { given[key] = value }
        override fun getOutputStream() = ByteArrayOutputStream().also { sent = it }
        override fun getResponseCode() = answer.first
        override fun getHeaderField(name: String) = answer.second[name]?.last()
        override fun getHeaderFields(): Map<String?, List<String>> =
            mapOf<String?, List<String>>(null to listOf("HTTP/1.1 200 OK"), "X-Android-Sent-Millis" to listOf("1")) + answer.second
        override fun getInputStream() = if (answer.first >= 400) throw IOException("error") else answer.third!!
        override fun getErrorStream() = answer.third
        override fun connect() = Unit
        override fun usingProxy() = false
        override fun disconnect() { closed++; onClose() }
    }

    private fun ask(method: String = "GET", url: String = "https://a.example/x", headers: List<String> = emptyList(), body: String = "") =
        HttpExchange(::connect).run(method, url, headers.toTypedArray(), body.toByteArray())

    private fun error(problem: Exception): String {
        breaks(problem)
        return ask().error
    }

    @Test
    fun askAndAnswer() {
        says(201, "olá", "X-A" to "1", "X-A" to "2")
        val r = ask("GET", headers = listOf("X-Key", "k"))
        assertEquals("", r.error)
        assertEquals(201, r.status)
        assertEquals("olá", String(r.body))
        assertArrayEquals(arrayOf("X-A", "1", "X-A", "2"), r.headers)
        assertEquals("GET", asked[0].method)
        assertEquals(mapOf("User-Agent" to "mindstone", "X-Key" to "k"), asked[0].headers)
        assertEquals(null, asked[0].body)
        assertEquals(1, closed)

        says(404, "nada")
        assertEquals("nada", String(ask().body))
        answers.add { Triple(500, emptyMap(), null) }
        assertEquals(500, ask().status)
        for ((method, body) in listOf("POST" to "x", "POST" to "", "PUT" to "", "PATCH" to "é", "DELETE" to "x")) {
            says(200)
            ask(method, body = body)
            assertEquals(method + body, asked.last().method + asked.last().body)
        }
        says(200)
        ask("DELETE")
        assertEquals(null, asked.last().body)
        says(200)
        ask(headers = listOf("user-agent", "outro"))
        assertEquals(mapOf("user-agent" to "outro"), asked.last().headers)
    }

    @Test
    fun redirects() {
        val key = listOf("Authorization", "segredo", "X-Key", "k")
        says(302, "", "Location" to "/y")
        says(200, "fim")
        assertEquals("fim", String(ask(headers = key).body))
        assertEquals("https://a.example/y", asked.last().url)
        assertEquals("segredo", asked.last().headers["Authorization"])

        for (other in listOf("https://b.example/", "https://a.example:444/")) {
            says(307, "", "Location" to other)
            says(200)
            ask("POST", headers = key, body = "x")
            assertEquals("POSTx", asked.last().method + asked.last().body)
            assertEquals(setOf("User-Agent", "X-Key"), asked.last().headers.keys)
        }
        for ((code, method, then) in listOf(Triple(301, "POST", "GET"), Triple(302, "PUT", "PUT"), Triple(303, "PUT", "GET"), Triple(303, "HEAD", "HEAD"))) {
            says(code, "", "Location" to "/y")
            says(200)
            ask(method)
            assertEquals(then, asked.last().method)
        }
        val before = asked.size
        says(302, "", "Location" to "http://a.example/")
        assertEquals("o site mandou para um endereço que não é https", ask().error)
        assertEquals(before + 1, asked.size)
        repeat(6) { says(302, "", "Location" to "/y") }
        assertEquals("o site redireciona demais", ask().error)
        assertTrue(answers.isEmpty())
        repeat(5) { says(302, "", "Location" to "/y") }
        says(200)
        assertEquals(200, ask().status)
        says(304)
        assertEquals(304, ask().status)
    }

    @Test
    fun problems() {
        assertEquals("endereço não encontrado: confira a internet e o nome do site", error(UnknownHostException("a.example")))
        assertEquals("sem conexão com o site", error(ConnectException()))
        assertEquals("o site demorou mais de 30 segundos", error(SocketTimeoutException()))
        assertEquals("a conexão segura com o site falhou", error(SSLHandshakeException("x")))
        assertEquals("a conexão caiu", error(IOException("segredo")))
        assertEquals("a conexão caiu", error(IllegalStateException("segredo")))
        assertEquals("este app não tem permissão para usar a internet", error(SecurityException()))
        answers.add { Triple(200, emptyMap(), object : InputStream() {
            override fun read() = 'x'.code
            override fun read(b: ByteArray, off: Int, len: Int) = len
        }) }
        assertEquals("a resposta passa de 16 MB", ask().error)
        answers.add { Triple(200, emptyMap(), ByteArrayInputStream(ByteArray(16 shl 20))) }
        assertEquals(16 shl 20, ask().body.size)
    }

    @Test
    fun tooSlow() {
        var now = 0L
        answers.add { Triple(200, emptyMap(), object : InputStream() {
            override fun read() = 'x'.code
            override fun read(b: ByteArray, off: Int, len: Int): Int { now += 10_000; return 1 }
        }) }
        assertEquals("o site demorou mais de 30 segundos", HttpExchange(::connect) { now }.run("GET", "https://a.example", emptyArray(), ByteArray(0)).error)
        assertEquals(30_000L, now)
    }

    @Test
    fun cancelling() {
        val reading = CountDownLatch(1)
        val stopped = CountDownLatch(1)
        answers.add { Triple(200, emptyMap(), object : InputStream() {
            override fun read(): Int {
                reading.countDown()
                stopped.await(10, TimeUnit.SECONDS)
                throw IOException("closed")
            }
            override fun read(b: ByteArray, off: Int, len: Int) = read()
        }) }
        onClose = stopped::countDown
        val exchange = HttpExchange(::connect)
        var answer: HttpExchange.Answer? = null
        val work = thread { answer = exchange.run("GET", "https://a.example", emptyArray(), ByteArray(0)) }
        assertTrue(reading.await(10, TimeUnit.SECONDS))
        exchange.cancel()
        work.join(5000)
        assertEquals("cancelado", answer?.error)
        // Cancelled before it starts: nothing leaves.
        val before = asked.size
        assertEquals("cancelado", HttpExchange(::connect).apply { cancel() }.run("GET", "https://a.example", emptyArray(), ByteArray(0)).error)
        assertEquals(before, asked.size)
    }
}
