package io.github.alerrandrov.mindstone

import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.IOException
import java.io.InputStream
import java.net.HttpURLConnection
import java.net.URL
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

/** Games with http (SPEC 14.6), with another site in the real one's place. */
@RunWith(AndroidJUnit4::class)
class NetworkTest : UiTest() {
    private val dir = File(InstrumentationRegistry.getInstrumentation().targetContext.cacheDir, "rede").apply { mkdirs() }
    private val closed = CountDownLatch(1)

    @After fun clean() { dir.deleteRecursively() }

    private inner class Site(url: URL) : HttpURLConnection(url) {
        private val sent = ByteArrayOutputStream()
        // Java's own class does not know PATCH; Android's does (see below).
        override fun setRequestMethod(method: String) { this.method = method }
        override fun getOutputStream() = sent
        override fun getResponseCode() = 200
        override fun getHeaderFields() = mapOf<String?, List<String>>("X-Site" to listOf("sim"))
        override fun getInputStream(): InputStream {
            if (url.path != "/hang") return "$requestMethod ${getRequestProperty("X-Key")} $sent".byteInputStream()
            closed.await(20, TimeUnit.SECONDS)
            throw IOException("closed")
        }
        override fun connect() = Unit
        override fun usingProxy() = false
        override fun disconnect() { if (url.path == "/hang") closed.countDown() }
    }

    private fun game(text: String) = File(dir, "rede.ss").apply { writeText(text) }.let {
        NativeEngine.create(it.path, dir.path, dir.path, null, dir.path)
    }

    private fun threads() = Thread.getAllStackTraces().keys.count { it.name == GameNetwork.THREAD && it.isAlive }

    @Test
    fun theScriptGetsTheAnswer() {
        val handle = game("""
            var r = http.Request("PATCH", "https://a.example/x", "é😀", ["X-Key", "k"])
            ?r.done
              storage.Set("r", "" + r.ok + r.status + r.Header("x-site") + r.text + r.error)
              loc.Leave()
        """.trimIndent())
        val network = GameNetwork(handle, ::Site)
        try {
            assertEquals("", NativeEngine.loadErrors(handle))
            waitFor("resposta") {
                NativeEngine.step(handle)
                network.update()
                NativeEngine.quitRequested(handle)
            }
            assertEquals("", NativeEngine.errors(handle))
            val saved = dir.walk().filter { it.isFile && it.name != "rede.ss" }.joinToString { it.readText() }
            assertTrue(saved, "true200simPATCH k é😀" in saved)
        } finally {
            network.close()
            NativeEngine.destroy(handle)
        }
    }

    /** Opening does not connect yet. */
    @Test
    fun androidKnowsEveryMethod() {
        for (method in listOf("GET", "HEAD", "POST", "PUT", "PATCH", "DELETE")) {
            val c = URL("https://a.example/").openConnection() as HttpURLConnection
            c.requestMethod = method
            assertEquals(method, c.requestMethod)
        }
    }

    @Test
    fun leavingStopsWhatIsRunning() {
        val handle = game("var r = http.Get(\"https://a.example/hang\")\n")
        val network = GameNetwork(handle, ::Site)
        NativeEngine.step(handle)
        network.update()
        waitFor("pedido correndo") { threads() == 1 }
        network.close()
        NativeEngine.destroy(handle)
        assertTrue("the connection stayed open", closed.await(5, TimeUnit.SECONDS))
        waitFor("fim da thread") { threads() == 0 }
    }

    /** The app's whole way, without a site: nothing listens on this port. What the script saw goes to the console, as an error.
     *  It stays for 3 seconds, so that the test sees it open. */
    @Test
    fun aGameWithoutConnectionGoesOn() {
        val file = project("Rede", "main.ss" to """
            var r = http.Get("https://127.0.0.1:1/")
            ?r.done & time > 90
              loc.Leave()
              file.Size("" + http.available + " " + r.error)
        """.trimIndent()).file("main.ss")
        play(file)
        waitFor("erro no console") { "true sem conexão com o site" in ConsoleSession.transcript.text.toString() }
    }
}
