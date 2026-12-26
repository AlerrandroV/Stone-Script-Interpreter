package io.github.alerrandrov.mindstone

import java.io.InputStream
import java.net.HttpURLConnection
import java.net.URL

/**
 * What git asks of a site, one request at a time: called from C++ (see
 * git_jni.cpp), which never sees the access. A [ProjectException] is what
 * to tell the person.
 */
class GitHubConnection(private val github: GitHub, private val authorization: () -> String?) {
    @Volatile private var current: HttpURLConnection? = null
    @Volatile private var cancelled = false
    private var answer: InputStream? = null
    private var signedIn = false
    private var type = ""

    // A repository that changed its name: what comes after the first request goes to the new one.
    private var from = ""
    private var to = ""

    /** A GET if [type] is empty; otherwise a POST of that, whose body comes by [write]. */
    fun open(asked: String, type: String) = step {
        close()
        val url = GitHubUrl.plain(asked)
        this.type = type
        val key = authorization()
        signedIn = key != null
        var address = if (from.isNotEmpty() && url.startsWith("$from/")) to + url.removePrefix(from) else url
        repeat(4) {
            val c = github.begin(address, if (type.isEmpty()) "GET" else "POST", key)
            current = c
            if (type.isNotEmpty()) {
                c.doOutput = true
                c.setChunkedStreamingMode(0)
                c.setRequestProperty("Content-Type", type)
                c.setRequestProperty("Accept", type.removeSuffix("-request") + "-result")
                return@step
            }
            val code = c.responseCode
            if (code !in REDIRECTS) {
                github.problem(c, code, signedIn)?.let { throw it }
                answer = c.inputStream
                return@step
            }
            val next = URL(URL(address), c.getHeaderField("Location").orEmpty()).toString()
            c.disconnect()
            GitHubUrl.checked(next)
            val end = "/info/refs" + url.substringAfter("/info/refs", "")
            if (!url.endsWith(end) || !next.endsWith(end)) throw ProjectException("O GitHub mandou para um endereço que não é de um repositório")
            from = url.removeSuffix(end)
            to = next.removeSuffix(end)
            address = next
        }
        throw ProjectException("O GitHub manda de um endereço para outro sem parar")
    }

    fun write(data: ByteArray) = step { current!!.outputStream.write(data) }

    /** Reads some of the answer; 0 at its end. */
    fun read(data: ByteArray): Int = step {
        val input = answer ?: current!!.let { c ->
            c.outputStream.close()
            github.problem(c, c.responseCode, signedIn)?.let { throw it }
            c.inputStream.also { answer = it }
        }
        input.read(data).coerceAtLeast(0)
    }

    fun close() {
        current?.disconnect()
        current = null
        answer = null
    }

    /** From any thread: what is waiting for the site stops. */
    fun cancel() {
        cancelled = true
        current?.disconnect()
    }

    private fun <T> step(work: () -> T): T {
        if (cancelled) throw ProjectException("Cancelado")
        try {
            return GitHub.online(work)
        } catch (e: Exception) {
            // Whatever it is goes to the person, so nothing of it but what this app wrote.
            throw if (cancelled) ProjectException("Cancelado") else e as? ProjectException ?: ProjectException("A conexão com o GitHub falhou")
        }
    }

    private companion object {
        val REDIRECTS = listOf(301, 302, 303, 307, 308)
    }
}
