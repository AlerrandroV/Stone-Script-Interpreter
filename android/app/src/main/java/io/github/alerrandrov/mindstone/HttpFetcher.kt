package io.github.alerrandrov.mindstone

import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL

/** Downloads for `mindstone pkg`, called from C++ (see mindstone_jni.cpp). */
class HttpFetcher {
    @Throws(IOException::class)
    fun fetch(url: String): ByteArray {
        if (!url.startsWith("https://")) throw IOException("só endereços https:// são aceitos: $url")
        var current = URL(url)
        repeat(5) {
            val c = current.openConnection() as HttpURLConnection
            c.connectTimeout = 20_000
            c.readTimeout = 60_000
            c.instanceFollowRedirects = false
            c.setRequestProperty("User-Agent", "mindstone-pkg")
            try {
                val code = c.responseCode
                if (code in 300..399) {
                    val next = c.getHeaderField("Location") ?: throw IOException("redirecionamento sem destino em $current")
                    current = URL(current, next)
                    if (current.protocol != "https") throw IOException("redirecionamento para fora de https: $current")
                    return@repeat
                }
                if (code != 200) throw IOException("o servidor respondeu $code para $current")
                val length = c.contentLengthLong
                if (length > MAX) throw IOException("$current passa de 64 MB")
                c.inputStream.use { input ->
                    val out = java.io.ByteArrayOutputStream()
                    val buf = ByteArray(16384)
                    while (true) {
                        val n = input.read(buf)
                        if (n < 0) break
                        out.write(buf, 0, n)
                        if (out.size() > MAX) throw IOException("$current passa de 64 MB")
                    }
                    return out.toByteArray()
                }
            } finally {
                c.disconnect()
            }
        }
        throw IOException("redirecionamentos demais em $url")
    }

    private companion object {
        const val MAX = 64L shl 20
    }
}
