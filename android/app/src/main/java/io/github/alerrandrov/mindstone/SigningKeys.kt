package io.github.alerrandrov.mindstone

import java.io.ByteArrayOutputStream
import java.io.File
import java.io.IOException
import java.io.InputStream
import java.io.OutputStream
import java.security.KeyFactory
import java.security.KeyStore
import java.security.MessageDigest
import java.security.PrivateKey
import java.security.cert.CertificateFactory
import java.security.cert.X509Certificate
import java.security.interfaces.RSAPrivateCrtKey
import java.security.interfaces.RSAPublicKey
import java.security.spec.PKCS8EncodedKeySpec
import kotlin.io.encoding.Base64
import kotlin.io.encoding.ExperimentalEncodingApi

/**
 * The key that signs every game made here, in the app's private [files].
 * Android only updates a game signed with the same key, so it must outlive
 * the phone: a copy is a .p12 file with a password, which the tools of a PC
 * open too. Messages never carry the password nor the library's own text.
 */
@OptIn(ExperimentalEncodingApi::class)
class SigningKeys(files: File) {
    /** The engine's own format (see signing_key_to_pem in src/crypto.cpp); it makes the file at the first APK. */
    val file = File(files, GameBuilder.KEY)
    private val mark = File(file.parentFile, "copia-salva")

    val exists: Boolean get() = file.isFile

    /** A copy of this very key was saved, or it came from one. */
    val backedUp: Boolean get() = mark.isFile && fingerprint() == mark.readText()

    /** After the file with the copy was written where the user chose. */
    fun markBackedUp() {
        fingerprint()?.let { mark.writeText(it) }
    }

    fun forgetBackup() {
        mark.delete()
    }

    /** SHA-256 of the certificate, which is what Android compares. Null without a key. */
    fun fingerprint(): String? = if (exists) fingerprint(load().second) else null

    /** Writes the copy to [out], after checking that it opens again. */
    fun export(password: CharArray, out: OutputStream) {
        if (!exists) throw ProjectException("Ainda não há uma chave: ela é criada no primeiro APK")
        if (password.size < MIN_PASSWORD) throw ProjectException("Use uma senha de pelo menos $MIN_PASSWORD caracteres")
        val (key, certificate) = load()
        val bytes = ByteArrayOutputStream()
        val store = KeyStore.getInstance("PKCS12")
        store.load(null, null)
        store.setKeyEntry("mindstone", key, password, arrayOf(certificate))
        store.store(bytes, password)
        if (read(bytes.toByteArray().inputStream(), password).fingerprint != fingerprint(certificate)) {
            throw ProjectException("Não foi possível fazer a cópia da chave")
        }
        out.write(bytes.toByteArray())
        out.flush()
    }

    /** A key read from a copy, to be confirmed before [replace]. */
    class Restored internal constructor(internal val pem: String, val fingerprint: String)

    /** Opens a copy; nothing changes yet. */
    fun read(input: InputStream, password: CharArray): Restored {
        val bytes = input.buffered().readUpTo(MAX_COPY)
        val key: PrivateKey?
        val certificate: X509Certificate?
        try {
            val store = KeyStore.getInstance("PKCS12")
            store.load(bytes.inputStream(), password)
            val alias = store.aliases().toList().firstOrNull { store.isKeyEntry(it) }
            key = alias?.let { store.getKey(it, password) as? PrivateKey }
            certificate = alias?.let { store.getCertificate(it) as? X509Certificate }
        } catch (e: Exception) {
            // Each Android says it in its own way, and none tells one case from the other.
            throw ProjectException("A senha está errada ou o arquivo não é uma cópia da chave")
        }
        if (key == null || certificate == null) throw ProjectException("O arquivo não tem uma chave de assinatura")
        val public = certificate.publicKey as? RSAPublicKey
        if (key !is RSAPrivateCrtKey || public == null) throw ProjectException("Só chaves RSA servem para assinar os jogos")
        if (key.modulus != public.modulus) throw ProjectException("A chave e o certificado do arquivo não combinam")
        return Restored(pem("PRIVATE KEY", key.encoded) + pem("CERTIFICATE", certificate.encoded), fingerprint(certificate))
    }

    /** From now on, games are signed with this key. */
    fun replace(key: Restored) {
        val folder = file.parentFile!!
        val tmp = File(folder, ".${file.name}.tmp")
        try {
            if (!folder.isDirectory && !folder.mkdirs()) throw IOException("a pasta não pôde ser criada")
            tmp.delete()
            if (!tmp.createNewFile()) throw IOException("o arquivo não pôde ser criado")
            // Closed to others before there is anything to read.
            tmp.setReadable(false, false)
            tmp.setWritable(false, false)
            tmp.setReadable(true, true)
            tmp.setWritable(true, true)
            tmp.writeText(key.pem)
            if (!tmp.renameTo(file)) throw IOException("a pasta não aceitou o arquivo")
        } catch (e: IOException) {
            throw ProjectException("Não foi possível guardar a chave: ${e.message}")
        } finally {
            tmp.delete()
        }
        markBackedUp()
    }

    private fun load(): Pair<PrivateKey, X509Certificate> = try {
        val text = file.readText()
        val key = KeyFactory.getInstance("RSA").generatePrivate(PKCS8EncodedKeySpec(block(text, "PRIVATE KEY")))
        val certificate = CertificateFactory.getInstance("X.509")
            .generateCertificate(block(text, "CERTIFICATE").inputStream()) as X509Certificate
        key to certificate
    } catch (e: Exception) {
        throw ProjectException("A chave de assinatura guardada no app não pôde ser lida")
    }

    private fun block(text: String, name: String): ByteArray {
        val body = text.substringAfter("-----BEGIN $name-----", "").substringBefore("-----END $name-----")
        return Base64.decode(body.filterNot { it.isWhitespace() })
    }

    private fun pem(name: String, der: ByteArray) =
        "-----BEGIN $name-----\n" + Base64.encode(der).chunked(64).joinToString("\n") + "\n-----END $name-----\n"

    private fun fingerprint(certificate: X509Certificate) =
        MessageDigest.getInstance("SHA-256").digest(certificate.encoded).joinToString("") { "%02x".format(it) }

    private fun InputStream.readUpTo(limit: Int): ByteArray {
        val out = ByteArrayOutputStream()
        val buffer = ByteArray(16 * 1024)
        while (out.size() <= limit) {
            val n = read(buffer)
            if (n < 0) return out.toByteArray()
            out.write(buffer, 0, n)
        }
        throw ProjectException("O arquivo é grande demais para ser uma cópia da chave")
    }

    companion object {
        const val MIN_PASSWORD = 8
        private const val MAX_COPY = 1_000_000
    }
}
