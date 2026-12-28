package io.github.alerrandrov.mindstone

import java.io.ByteArrayOutputStream
import java.io.InputStream
import java.net.ConnectException
import java.net.HttpURLConnection
import java.net.NoRouteToHostException
import java.net.SocketTimeoutException
import java.net.URL
import java.net.UnknownHostException
import javax.net.ssl.SSLException

/**
 * One request of a script's `http` (SPEC 14.6), from the question to the whole
 * answer. What goes wrong is told in few words: never the address or what the
 * system says, which may have a key in it.
 */
class HttpExchange(
    private val connect: (URL) -> HttpURLConnection = { it.openConnection() as HttpURLConnection },
    private val seconds: Int = 30,
    private val clock: () -> Long = { System.nanoTime() / 1_000_000 },
) {
    /** [headers] are names and values in turns. */
    class Answer(val status: Int, val headers: Array<String>, val body: ByteArray, val error: String)

    private class Problem(message: String) : Exception(message)

    private val late = "o site demorou mais de $seconds segundos"
    @Volatile private var current: HttpURLConnection? = null
    @Volatile private var cancelled = false

    /** From any thread. */
    fun cancel() {
        cancelled = true
        current?.disconnect()
    }

    fun run(method: String, url: String, headers: Array<String>, body: ByteArray): Answer = try {
        talk(method, url, headers, body)
    } catch (e: Exception) {
        failed(if (cancelled) CANCELLED else reason(e))
    } catch (e: OutOfMemoryError) {
        failed("a resposta não cabe na memória")
    }

    private fun failed(why: String) = Answer(0, emptyArray(), ByteArray(0), why)

    private fun reason(e: Exception) = when (e) {
        is Problem -> e.message!!
        is UnknownHostException -> "endereço não encontrado: confira a internet e o nome do site"
        is ConnectException, is NoRouteToHostException -> "sem conexão com o site"
        is SocketTimeoutException -> late
        is SSLException -> "a conexão segura com o site falhou"
        is SecurityException -> "este app não tem permissão para usar a internet"
        else -> "a conexão caiu"
    }

    private fun talk(asked: String, address: String, headers: Array<String>, asBody: ByteArray): Answer {
        val end = clock() + seconds * 1000L
        var method = asked
        var body = asBody
        var url = URL(address)
        var secrets = true
        for (hop in 0..REDIRECTS) {
            val c = connect(url)
            current = c
            try {
                if (cancelled) throw Problem(CANCELLED)
                c.instanceFollowRedirects = false
                c.useCaches = false
                c.connectTimeout = left(end)
                c.readTimeout = left(end)
                c.requestMethod = method
                var named = false
                for (i in headers.indices step 2) {
                    val name = headers[i].lowercase()
                    if (name == "user-agent") named = true
                    if (secrets || (name != "authorization" && name != "cookie")) c.setRequestProperty(headers[i], headers[i + 1])
                }
                if (!named) c.setRequestProperty("User-Agent", "mindstone")
                if (body.isNotEmpty() || method == "POST" || method == "PUT" || method == "PATCH") {
                    c.doOutput = true
                    c.setFixedLengthStreamingMode(body.size)  // and never sent twice
                    c.outputStream.use { it.write(body) }
                }
                val status = c.responseCode
                val place = if (status in MOVED) c.getHeaderField("Location") else null
                if (place == null) {
                    val data = if (method == "HEAD") null else if (status >= 400) c.errorStream else c.inputStream
                    return Answer(status, answerHeaders(c), data?.use { read(it, end) } ?: ByteArray(0), "")
                }
                val next = URL(url, place)
                if (next.protocol != "https") throw Problem("o site mandou para um endereço que não é https")
                if (next.host != url.host || port(next) != port(url)) secrets = false
                if ((status == 303 && method != "HEAD") || (status <= 302 && method == "POST")) {
                    method = "GET"
                    body = ByteArray(0)
                }
                url = next
            } finally {
                c.disconnect()
            }
        }
        throw Problem("o site redireciona demais")
    }

    private fun port(url: URL) = if (url.port < 0) url.defaultPort else url.port

    /** What is left of the time, for one step of the conversation. */
    private fun left(end: Long): Int {
        val left = end - clock()
        if (left <= 0) throw Problem(late)
        return left.toInt()
    }

    private fun answerHeaders(c: HttpURLConnection): Array<String> {
        val out = ArrayList<String>()
        for ((name, values) in c.headerFields) {
            // The first line has no name, and Android adds some of its own.
            if (name == null || name.startsWith("X-Android-")) continue
            for (value in values) {
                out += name
                out += value
            }
        }
        return out.toTypedArray()
    }

    private fun read(input: InputStream, end: Long): ByteArray {
        val out = ByteArrayOutputStream()
        val part = ByteArray(16 shl 10)
        while (true) {
            val n = input.read(part)
            if (n < 0) return out.toByteArray()
            if (cancelled) throw Problem(CANCELLED)
            left(end)
            out.write(part, 0, n)
            if (out.size() > MAX_BODY) throw Problem("a resposta passa de 16 MB")
        }
    }

    private companion object {
        const val REDIRECTS = 5
        const val MAX_BODY = 16 shl 20
        const val CANCELLED = "cancelado"
        val MOVED = intArrayOf(301, 302, 303, 307, 308)
    }
}
