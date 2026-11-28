package com.mindmesh.app

import org.json.JSONObject

/** JNI facade for the C++20 knowledge engine. */
class NativeMindMesh : AutoCloseable {
    private var handle: Long
    init { System.loadLibrary("mindmesh_jni"); handle = nativeCreate() }
    private external fun nativeCreate(): Long
    private external fun nativeDestroy(handle: Long)
    private external fun nativeAddEntity(handle: Long, id: String, name: String, type: String): Boolean
    private external fun nativeAddFact(handle: Long, id: String, subject: String, predicate: String, obj: String, source: String, confidence: Double, inferred: Boolean): Boolean
    private external fun nativeUpdateEntity(handle: Long, id: String, name: String, type: String): Boolean
    private external fun nativeRemoveFact(handle: Long, id: String): Boolean
    private external fun nativeRemoveEntity(handle: Long, id: String): Boolean
    private external fun nativeRunInference(handle: Long): Int
    private external fun nativeSummary(handle: Long): String
    private external fun nativeSnapshot(handle: Long): String
    private external fun nativeClear(handle: Long)
    @Synchronized fun addEntity(id: String, name: String, type: String) = nativeAddEntity(handle, id, name, type)
    @Synchronized fun updateEntity(id: String, name: String, type: String) = nativeUpdateEntity(handle, id, name, type)
    @Synchronized fun removeFact(id: String) = nativeRemoveFact(handle, id)
    @Synchronized fun removeEntity(id: String) = nativeRemoveEntity(handle, id)
    @Synchronized fun addFact(id: String, subject: String, predicate: String, obj: String, source: String = "user", confidence: Double = 1.0, inferred: Boolean = false) = nativeAddFact(handle, id, subject, predicate, obj, source, confidence, inferred)
    @Synchronized fun summary(): Pair<Int, Int> = nativeSummary(handle).split('|').let { (it[0].toIntOrNull() ?: 0) to (it.getOrNull(1)?.toIntOrNull() ?: 0) }
    @Synchronized fun infer(): Int = nativeRunInference(handle)
    @Synchronized fun snapshot(): String { check(handle != 0L) { "Engine is closed" }; return nativeSnapshot(handle) }
    @Synchronized fun restore(json: String): Boolean = runCatching {
        val root = JSONObject(json)
        require(root.optInt("version") == 1) { "Unsupported backup version" }
        val entitiesJson = root.getJSONArray("entities")
        val factsJson = root.getJSONArray("facts")
        require(entitiesJson.length() <= 100_000 && factsJson.length() <= 500_000) { "Backup exceeds record limits" }
        val entities = (0 until entitiesJson.length()).map { i ->
            entitiesJson.getJSONObject(i).let { Triple(it.getString("id"), it.getString("name"), it.getString("type")) }
        }
        val entityIds = entities.map { it.first }.toSet()
        require(entityIds.size == entities.size)
        entities.forEach { (id, name, type) -> require(id.isNotBlank() && name.isNotBlank() && type.isNotBlank() && listOf(id, name, type).all { it.toByteArray(Charsets.UTF_8).size <= 16_384 && '\u0000' !in it }) }
        val facts = (0 until factsJson.length()).map { i ->
            factsJson.getJSONObject(i).let { f ->
                arrayOf(f.getString("id"), f.getString("subject"), f.getString("predicate"), f.getString("object"), f.optString("source", "backup")) to Pair(f.optDouble("confidence", 1.0), f.optBoolean("inferred", false))
            }
        }
        val factIds = facts.map { it.first[0] }.toSet()
        require(factIds.size == facts.size)
        facts.forEach { (fields, metadata) ->
            require(fields[0].isNotBlank() && fields[2].isNotBlank() && fields[1] in entityIds && fields[3] in entityIds)
            require(fields.all { it.toByteArray(Charsets.UTF_8).size <= 16_384 && '\u0000' !in it })
            require(metadata.first.isFinite() && metadata.first in 0.0..1.0)
        }
        // Only mutate the live graph after the complete snapshot passes structural validation.
        nativeClear(handle)
        entities.forEach { (id, name, type) -> require(nativeAddEntity(handle, id, name, type)) }
        facts.forEach { (fields, metadata) -> require(nativeAddFact(handle, fields[0], fields[1], fields[2], fields[3], fields[4], metadata.first, metadata.second)) }
        true
    }.getOrDefault(false)
    @Synchronized fun reset() = nativeClear(handle)
    @Synchronized override fun close() { if (handle != 0L) { nativeDestroy(handle); handle = 0L } }
}
