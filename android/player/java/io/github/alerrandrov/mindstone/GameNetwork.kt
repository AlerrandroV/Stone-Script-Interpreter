package io.github.alerrandrov.mindstone

import java.net.HttpURLConnection
import java.net.URL

/** The network of a running game: each request the script makes has a thread, up to the engine's limit of 8. */
class GameNetwork(private val handle: Long, private val connect: ((URL) -> HttpURLConnection)? = null) {
    private val talking = HashMap<Int, HttpExchange>()
    private var closed = false

    /** After each frame, on the game's thread. */
    fun update() {
        val unwanted = NativeEngine.cancelledHttp(handle)
        synchronized(this) { unwanted.forEach { talking.remove(it)?.cancel() } }
        while (true) {
            val (words, body) = NativeEngine.takeHttp(handle) ?: return
            @Suppress("UNCHECKED_CAST")
            start(words as Array<String>, body as ByteArray)
        }
    }

    private fun start(words: Array<String>, body: ByteArray) {
        val id = words[0].toInt()
        val exchange = connect?.let { HttpExchange(it) } ?: HttpExchange()
        synchronized(this) { talking[id] = exchange }
        Thread({
            val answer = exchange.run(words[1], words[2], words.copyOfRange(3, words.size), body)
            // The engine may be gone once this is closed.
            synchronized(this) {
                talking.remove(id)
                if (!closed) NativeEngine.finishHttp(handle, id, answer.status, answer.headers, answer.body, answer.error)
            }
        }, THREAD).start()
    }

    /** Stops everything; after this the engine may be freed. */
    fun close() {
        val left = synchronized(this) {
            closed = true
            talking.values.toList().also { talking.clear() }
        }
        // Closing a connection may write to it, which the screen's thread must not do.
        if (left.isNotEmpty()) Thread { left.forEach { it.cancel() } }.start()
    }

    companion object {
        const val THREAD = "mindstone-http"
    }
}
