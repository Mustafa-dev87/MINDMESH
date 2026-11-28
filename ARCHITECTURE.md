# MINDMESH Architecture (v1.1.0)

## Layers

- **Models** (`models.hpp`): plain Entity, Fact, Contradiction, and InferenceResult values.
- **KnowledgeGraph**: validates records, maintains ID indexes, supports relation lookups and bounded directed BFS paths.
- **ReasoningEngine**: applies a deliberately small explainable sample rule and groups candidate conflicts for explicitly functional predicates.
- **Storage**: SQLite persistence behind a small static API. Prepared statements bind every stored value. Writes occur inside a transaction in a temporary database; loads are validated into a separate graph before replacing the caller's graph.
- **CLI** (`app.cpp`): interactive local command interface.
- **Android** (`app/`): Compose UI → `MindMeshViewModel` → JNI → engine. Persists an encrypted JSON snapshot (not SQLite).

## Persistence schema

- `metadata(key,value)` records schema version.
- `entities(id,name,type)` has a primary key.
- `facts(id,subject_id,predicate,object_id,source,confidence,inferred)` has a primary key, foreign keys to entities, and confidence/inferred constraints.
- Indexes support subject, predicate, and object lookup.

## Design boundaries

The current graph remains an in-memory data structure. SQLite is used for durable storage, not as the live query engine. The reasoning engine is intentionally deterministic and rule-limited. No automatic web ingestion, LLM extraction, or probabilistic truth resolution is present in this release.
