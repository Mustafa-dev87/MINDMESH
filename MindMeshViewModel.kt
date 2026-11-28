package com.mindmesh.app

import android.app.Application
import android.net.Uri
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import java.io.ByteArrayOutputStream
import java.util.UUID
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import org.json.JSONObject

data class EntityRow(val id: String, val name: String, val type: String)
data class FactRow(val id: String, val subject: String, val predicate: String, val obj: String, val source: String, val inferred: Boolean)
data class GraphData(val entities: List<EntityRow> = emptyList(), val facts: List<FactRow> = emptyList()) {
    private val names = entities.associate { it.id to it.name }
    fun name(id: String) = names[id] ?: id
}

/** Owns the native engine and the vault. Every change is serialized through one mutex. */
class MindMeshViewModel(app: Application) : AndroidViewModel(app) {
    private val engine = NativeMindMesh()
    private val vault = SecureStore(app)
    private val mutex = Mutex()

    var graph by mutableStateOf(GraphData()); private set
    var message by mutableStateOf("Preparing your encrypted knowledge vault…"); private set
    var busy by mutableStateOf(true); private set
    var healthy by mutableStateOf(true); private set
    /** Held only between the passphrase dialog and the file picker result. */
    var exportPassphrase: CharArray? = null

    init {
        task("Vault could not be opened. Editing is locked to protect the existing data.", onError = { healthy = false }) {
            val stored = withContext(Dispatchers.IO) { vault.load() }
            if (stored == null) "New encrypted workspace created. Add your first concept."
            else {
                check(withContext(Dispatchers.Default) { engine.restore(stored.toString(Charsets.UTF_8)) })
                "Encrypted knowledge vault loaded."
            }
        }
    }

    private fun task(failure: String, onError: () -> Unit = {}, block: suspend () -> String) {
        viewModelScope.launch {
            mutex.withLock {
                busy = true
                message = try { block() } catch (_: Exception) { onError(); failure }
                try { graph = withContext(Dispatchers.Default) { readGraph() } }
                catch (_: Exception) { healthy = false; message = "Could not read the graph. Editing is locked." }
                busy = false
            }
        }
    }

    private fun readGraph(): GraphData {
        val root = JSONObject(engine.snapshot())
        val e = root.getJSONArray("entities")
        val f = root.getJSONArray("facts")
        return GraphData(
            (0 until e.length()).map { i -> e.getJSONObject(i).let { EntityRow(it.getString("id"), it.getString("name"), it.getString("type")) } },
            (0 until f.length()).map { i -> f.getJSONObject(i).let { FactRow(it.getString("id"), it.getString("subject"), it.getString("predicate"), it.getString("object"), it.optString("source"), it.optBoolean("inferred")) } },
        )
    }

    private suspend fun persist() = withContext(Dispatchers.IO) { vault.save(engine.snapshot().toByteArray(Charsets.UTF_8)) }

    private fun change(success: String, rejected: String, op: () -> Boolean) {
        if (!healthy) return
        task("The change was applied but saving failed.") {
            if (!withContext(Dispatchers.Default) { op() }) rejected else { persist(); success }
        }
    }

    fun addEntity(name: String, type: String) = change("Entity saved.", "Could not add entity.") {
        engine.addEntity("e_${UUID.randomUUID()}", name.trim(), type.trim().ifEmpty { "Concept" })
    }

    fun updateEntity(id: String, name: String, type: String) = change("Entity updated.", "Could not update entity.") {
        engine.updateEntity(id, name.trim(), type.trim().ifEmpty { "Concept" })
    }

    fun addFact(subject: String, predicate: String, obj: String, source: String) = change("Relationship saved.", "Could not add relationship.") {
        engine.addFact("f_${UUID.randomUUID()}", subject, predicate.trim(), obj, source.trim())
    }

    fun removeEntity(id: String) = change("Entity deleted.", "Entity was not found.") { engine.removeEntity(id) }
    fun removeFact(id: String) = change("Relationship deleted.", "Relationship was not found.") { engine.removeFact(id) }

    fun infer() {
        if (!healthy) return
        task("Inference failed or could not be saved.") {
            val count = withContext(Dispatchers.Default) { engine.infer() }
            persist()
            "$count new inferred relationship(s)."
        }
    }

    fun exportBackup(uri: Uri) {
        val passphrase = exportPassphrase
        exportPassphrase = null
        if (passphrase == null || !healthy) { message = "Export was interrupted. Please start again."; return }
        task("Backup export failed. Do not rely on the selected file.") {
            try {
                withContext(Dispatchers.IO) {
                    val data = BackupCrypto.encrypt(engine.snapshot().toByteArray(Charsets.UTF_8), passphrase)
                    val out = getApplication<Application>().contentResolver.openOutputStream(uri, "wt") ?: error("No output stream")
                    out.use { it.write(data) }
                }
                "Encrypted backup exported. Keep the passphrase safe; it cannot be recovered."
            } finally { passphrase.fill('\u0000') }
        }
    }

    /** Replaces the current graph. The old graph is put back if the backup is rejected. */
    fun importBackup(uri: Uri, passphrase: CharArray) {
        if (!healthy) return
        task("Import failed: wrong passphrase or invalid file. Your data was not changed.") {
            try {
                val plain = withContext(Dispatchers.IO) { BackupCrypto.decrypt(readLimited(uri), passphrase) }
                val previous = engine.snapshot()
                if (!withContext(Dispatchers.Default) { engine.restore(plain.toString(Charsets.UTF_8)) }) {
                    if (!engine.restore(previous)) healthy = false
                    error("Rejected snapshot")
                }
                try { persist(); "Backup restored." }
                catch (_: Exception) { "Backup loaded but could not be saved to the vault." }
            } finally { passphrase.fill('\u0000') }
        }
    }

    private fun readLimited(uri: Uri): ByteArray {
        val input = getApplication<Application>().contentResolver.openInputStream(uri) ?: error("No input stream")
        return input.use {
            val out = ByteArrayOutputStream()
            val buffer = ByteArray(64 * 1024)
            while (true) {
                val read = it.read(buffer)
                if (read < 0) break
                require(out.size() + read <= BackupCrypto.MAX_BYTES) { "Backup is too large" }
                out.write(buffer, 0, read)
            }
            out.toByteArray()
        }
    }

    override fun onCleared() = engine.close()
}
