package com.mindmesh.app

import java.security.SecureRandom
import javax.crypto.Cipher
import javax.crypto.SecretKeyFactory
import javax.crypto.spec.GCMParameterSpec
import javax.crypto.spec.PBEKeySpec
import javax.crypto.spec.SecretKeySpec

/** Portable passphrase-encrypted backup: "MMB1" | salt(16) | iv(12) | AES-256-GCM ciphertext. */
object BackupCrypto {
    const val MIN_PASSPHRASE = 8
    const val MAX_BYTES = 32 * 1024 * 1024 + 64
    private const val ITERATIONS = 600_000
    private const val HEADER = 4 + 16 + 12
    private val magic = byteArrayOf(0x4d, 0x4d, 0x42, 0x31)

    private fun cipher(mode: Int, passphrase: CharArray, salt: ByteArray, iv: ByteArray): Cipher {
        val spec = PBEKeySpec(passphrase, salt, ITERATIONS, 256)
        val key = try {
            SecretKeyFactory.getInstance("PBKDF2WithHmacSHA256").generateSecret(spec).encoded
        } finally { spec.clearPassword() }
        return Cipher.getInstance("AES/GCM/NoPadding").apply {
            init(mode, SecretKeySpec(key, "AES"), GCMParameterSpec(128, iv))
            updateAAD(magic)
            key.fill(0)
        }
    }

    fun encrypt(plain: ByteArray, passphrase: CharArray): ByteArray {
        require(passphrase.size >= MIN_PASSPHRASE) { "Passphrase is too short" }
        require(plain.size <= MAX_BYTES - HEADER - 16) { "Data is too large to back up" }
        val random = SecureRandom()
        val salt = ByteArray(16).also(random::nextBytes)
        val iv = ByteArray(12).also(random::nextBytes)
        return magic + salt + iv + cipher(Cipher.ENCRYPT_MODE, passphrase, salt, iv).doFinal(plain)
    }

    /** Throws if the file is not a backup, was modified, or the passphrase is wrong. */
    fun decrypt(data: ByteArray, passphrase: CharArray): ByteArray {
        require(data.size in (HEADER + 16)..MAX_BYTES) { "Invalid backup size" }
        require(data.copyOfRange(0, 4).contentEquals(magic)) { "Not a MINDMESH backup" }
        val salt = data.copyOfRange(4, 20)
        val iv = data.copyOfRange(20, HEADER)
        return cipher(Cipher.DECRYPT_MODE, passphrase, salt, iv).doFinal(data, HEADER, data.size - HEADER)
    }
}
