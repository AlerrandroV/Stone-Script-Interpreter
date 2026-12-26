package io.github.alerrandrov.mindstone

import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import java.io.File
import java.io.FileOutputStream
import java.security.KeyStore
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec
import org.json.JSONException
import org.json.JSONObject

data class GitHubUser(val id: Long, val login: String) {
    /** An address that GitHub knows to be this person's, and shows no other. */
    val privateEmail get() = "$id+$login@users.noreply.github.com"
}

/** [token] opens the account, until [expires] (milliseconds, 0 for never); [refresh] gets the next one. */
class Access(val user: GitHubUser, val token: String, val refresh: String?, val expires: Long) {
    override fun toString() = "Access"  // never the token, wherever it ends up
}

/** Makes data unreadable outside this phone. */
interface Sealer {
    fun seal(data: ByteArray): ByteArray
    fun open(data: ByteArray): ByteArray
}

/** With a key that Android keeps and never hands over. */
class KeystoreSealer : Sealer {
    private fun key(): SecretKey {
        val store = KeyStore.getInstance(STORE).apply { load(null) }
        (store.getKey(NAME, null) as? SecretKey)?.let { return it }
        val how = KeyGenParameterSpec.Builder(NAME, KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT)
            .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
            .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
            .build()
        return KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, STORE).apply { init(how) }.generateKey()
    }

    override fun seal(data: ByteArray): ByteArray {
        val cipher = Cipher.getInstance(CIPHER).apply { init(Cipher.ENCRYPT_MODE, key()) }
        return cipher.iv + cipher.doFinal(data)
    }

    override fun open(data: ByteArray): ByteArray {
        val cipher = Cipher.getInstance(CIPHER).apply { init(Cipher.DECRYPT_MODE, key(), GCMParameterSpec(128, data, 0, IV)) }
        return cipher.doFinal(data, IV, data.size - IV)
    }

    private companion object {
        const val STORE = "AndroidKeyStore"
        const val NAME = "github"
        const val CIPHER = "AES/GCM/NoPadding"
        const val IV = 12
    }
}

/** The access, in the app's private files: sealed, and out of backups. */
class GitHubAccess(files: File, private val sealer: Sealer) {
    private val file = File(files, "github/acesso")

    /** Null when nobody signed in, and also when the file is from another phone or damaged. */
    fun load(): Access? {
        if (!file.isFile) return null
        return try {
            val o = JSONObject(sealer.open(file.readBytes()).decodeToString())
            Access(
                GitHubUser(o.getLong("id"), o.getString("login")), o.getString("token"),
                o.optString("refresh").ifEmpty { null }, o.getLong("expires"),
            )
        } catch (e: Exception) {
            null
        }
    }

    /** All or nothing: the one before stays until the new one is written. */
    fun save(access: Access) {
        try {
            val text = JSONObject().put("id", access.user.id).put("login", access.user.login).put("token", access.token)
                .put("refresh", access.refresh.orEmpty()).put("expires", access.expires).toString()
            file.parentFile!!.mkdirs()
            val next = File(file.path + ".novo")
            FileOutputStream(next).use {
                it.write(sealer.seal(text.encodeToByteArray()))
                it.fd.sync()
            }
            if (!next.renameTo(file)) throw JSONException("")
        } catch (e: Exception) {
            throw ProjectException("Não foi possível guardar o acesso ao GitHub neste celular")
        }
    }

    fun forget() {
        file.delete()
    }
}
