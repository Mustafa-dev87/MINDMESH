package com.mindmesh.app

import android.content.Context
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import java.io.File
import java.security.KeyStore
import java.nio.file.Files
import java.nio.file.StandardCopyOption
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec

/** AES-256-GCM encrypted app-private snapshot. The key never leaves Android Keystore. */
class SecureStore(context: Context) {
    private val file = File(context.filesDir, "mindmesh.vault")
    private val alias = "mindmesh_local_vault_v1"
    private val magic = byteArrayOf(0x4d, 0x4d, 0x45, 0x31) // MME1

    private fun key(): SecretKey {
        val store = KeyStore.getInstance("AndroidKeyStore").apply { load(null) }
        (store.getKey(alias, null) as? SecretKey)?.let { return it }
        val generator = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore")
        generator.init(KeyGenParameterSpec.Builder(alias, KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT)
            .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
            .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
            .setKeySize(256)
            .setRandomizedEncryptionRequired(true)
            .build())
        return generator.generateKey()
    }

    @Synchronized fun save(plain: ByteArray) {
        require(plain.size <= 32 * 1024 * 1024) { "Local vault exceeds 32 MB limit" }
        val cipher = Cipher.getInstance("AES/GCM/NoPadding")
        cipher.init(Cipher.ENCRYPT_MODE, key())
        val iv = cipher.iv
        val encrypted = cipher.doFinal(plain)
        val payload = magic + byteArrayOf(iv.size.toByte()) + iv + encrypted
        val temp = File(file.parentFile, "${file.name}.tmp")
        temp.outputStream().use { it.write(payload); it.fd.sync() }
        try {
            Files.move(temp.toPath(), file.toPath(), StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING)
        } catch (_: Exception) {
            try { Files.move(temp.toPath(), file.toPath(), StandardCopyOption.REPLACE_EXISTING) }
            catch (e: Exception) { temp.delete(); throw e }
        }
    }

    @Synchronized fun load(): ByteArray? {
        if (!file.exists()) return null
        require(file.length() in 22L..(32L * 1024 * 1024 + 64L)) { "Invalid vault size" }
        val payload = file.readBytes()
        require(payload.copyOfRange(0, 4).contentEquals(magic)) { "Unknown vault format" }
        val ivLength = payload[4].toInt() and 0xff
        require(ivLength == 12 && payload.size > 5 + ivLength + 16) { "Invalid encrypted vault header" }
        val iv = payload.copyOfRange(5, 5 + ivLength)
        val encrypted = payload.copyOfRange(5 + ivLength, payload.size)
        val cipher = Cipher.getInstance("AES/GCM/NoPadding")
        cipher.init(Cipher.DECRYPT_MODE, key(), GCMParameterSpec(128, iv))
        return cipher.doFinal(encrypted) // GCM verifies integrity before returning plaintext.
    }

    fun exists(): Boolean = file.exists()
}
