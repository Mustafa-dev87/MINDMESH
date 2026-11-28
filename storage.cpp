#include "mindmesh/storage.hpp"

#include <sqlite3.h>

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <cmath>
#include <limits>
#include <memory>
#include <sstream>
#include <system_error>

#ifndef _WIN32
#include <sys/stat.h>
#endif

namespace mindmesh {
namespace {
constexpr sqlite3_int64 kMaxDatabaseBytes = 256LL * 1024LL * 1024LL;
constexpr std::size_t kMaxEntities = 1'000'000;
constexpr std::size_t kMaxFacts = 5'000'000;
constexpr int kSchemaVersion = 1;

struct DbCloser { void operator()(sqlite3* db) const noexcept { if (db) sqlite3_close_v2(db); } };
struct StmtCloser { void operator()(sqlite3_stmt* stmt) const noexcept { if (stmt) sqlite3_finalize(stmt); } };
using Db = std::unique_ptr<sqlite3, DbCloser>;
using Stmt = std::unique_ptr<sqlite3_stmt, StmtCloser>;

std::string db_error(sqlite3* db, const std::string& action) {
    return action + ": " + (db ? sqlite3_errmsg(db) : "SQLite initialization failed");
}

bool exec(sqlite3* db, const char* sql, std::string& error) {
    char* message = nullptr;
    const int rc = sqlite3_exec(db, sql, nullptr, nullptr, &message);
    if (rc == SQLITE_OK) return true;
    error = message ? message : sqlite3_errmsg(db);
    sqlite3_free(message);
    return false;
}

bool prepare(sqlite3* db, const char* sql, Stmt& stmt, std::string& error) {
    sqlite3_stmt* raw = nullptr;
    const int rc = sqlite3_prepare_v3(db, sql, -1, SQLITE_PREPARE_PERSISTENT, &raw, nullptr);
    if (rc != SQLITE_OK) { error = db_error(db, "Could not prepare database statement"); return false; }
    stmt.reset(raw);
    return true;
}

bool bind_text(sqlite3_stmt* stmt, int index, const std::string& value) {
    return sqlite3_bind_text64(stmt, index, value.data(), static_cast<sqlite3_uint64>(value.size()), SQLITE_TRANSIENT, SQLITE_UTF8) == SQLITE_OK;
}

std::string column_text(sqlite3_stmt* stmt, int column) {
    const auto* value = sqlite3_column_text(stmt, column);
    const int bytes = sqlite3_column_bytes(stmt, column);
    if (!value || bytes <= 0) return {};
    return {reinterpret_cast<const char*>(value), static_cast<std::size_t>(bytes)};
}

bool replace_file(const std::filesystem::path& temp, const std::filesystem::path& target, std::string& error) {
    std::error_code ec;
    std::filesystem::rename(temp, target, ec);
    if (!ec) return true;
    const auto backup = target.parent_path() / (target.filename().string() + ".previous");
    std::error_code exists_error;
    const bool existed = std::filesystem::exists(target, exists_error) && !exists_error;
    if (existed) {
        std::filesystem::remove(backup, exists_error);
        exists_error.clear();
        std::filesystem::rename(target, backup, exists_error);
        if (exists_error) { error = "Could not preserve existing database: " + exists_error.message(); return false; }
    }
    ec.clear();
    std::filesystem::rename(temp, target, ec);
    if (ec) {
        if (existed) { std::error_code restore; std::filesystem::rename(backup, target, restore); }
        error = "Could not install new database: " + ec.message();
        return false;
    }
    if (existed) { std::error_code ignored; std::filesystem::remove(backup, ignored); }
    return true;
}

bool configure(sqlite3* db, std::string& error) {
    sqlite3_extended_result_codes(db, 1);
    sqlite3_busy_timeout(db, 5000);
    sqlite3_limit(db, SQLITE_LIMIT_LENGTH, 16 * 1024 * 1024);
    sqlite3_limit(db, SQLITE_LIMIT_SQL_LENGTH, 1024 * 1024);
    return exec(db, "PRAGMA trusted_schema=OFF; PRAGMA foreign_keys=ON; PRAGMA secure_delete=ON;", error);
}
}

bool Storage::save(const KnowledgeGraph& graph, const std::filesystem::path& file, std::string& error) {
    if (file.empty()) { error = "Database path is empty."; return false; }
    if (graph.entities().size() > kMaxEntities || graph.facts().size() > kMaxFacts) {
        error = "Graph exceeds supported database record limits."; return false;
    }
    if (!graph.validate(error)) return false;

    std::error_code ec;
    const auto parent = file.parent_path().empty() ? std::filesystem::current_path() : file.parent_path();
    std::filesystem::create_directories(parent, ec);
    if (ec) { error = "Could not create database directory: " + ec.message(); return false; }
    const auto temp = parent / (file.filename().string() + ".tmp.sqlite");
    std::filesystem::remove(temp, ec);

    sqlite3* raw = nullptr;
    const auto temp_string = temp.string();
    if (sqlite3_open_v2(temp_string.c_str(), &raw, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_EXCLUSIVE, nullptr) != SQLITE_OK) {
        error = db_error(raw, "Could not create temporary SQLite database");
        if (raw) sqlite3_close(raw);
        return false;
    }
    Db db(raw);
#ifndef _WIN32
    if (::chmod(temp.c_str(), S_IRUSR | S_IWUSR) != 0) {
        error = "Could not restrict database file permissions.";
        db.reset(); std::filesystem::remove(temp, ec); return false;
    }
#endif
    if (!configure(db.get(), error) || !exec(db.get(), "PRAGMA journal_mode=DELETE; BEGIN IMMEDIATE;", error)) {
        db.reset(); std::filesystem::remove(temp, ec); return false;
    }
    const char* schema =
        "CREATE TABLE metadata(key TEXT PRIMARY KEY, value TEXT NOT NULL);"
        "CREATE TABLE entities(id TEXT PRIMARY KEY, name TEXT NOT NULL, type TEXT NOT NULL);"
        "CREATE TABLE facts(id TEXT PRIMARY KEY, subject_id TEXT NOT NULL REFERENCES entities(id),"
        " predicate TEXT NOT NULL, object_id TEXT NOT NULL REFERENCES entities(id), source TEXT NOT NULL,"
        " confidence REAL NOT NULL CHECK(confidence >= 0.0 AND confidence <= 1.0),"
        " inferred INTEGER NOT NULL CHECK(inferred IN (0,1)));"
        "CREATE INDEX idx_facts_subject ON facts(subject_id);"
        "CREATE INDEX idx_facts_predicate ON facts(predicate);"
        "CREATE INDEX idx_facts_object ON facts(object_id);"
        "INSERT INTO metadata(key,value) VALUES('schema_version','1');";
    if (!exec(db.get(), schema, error)) {
        std::string ignored; exec(db.get(), "ROLLBACK;", ignored); db.reset(); std::filesystem::remove(temp, ec); return false;
    }

    Stmt entity_stmt, fact_stmt;
    // Statements must be finalized before the connection can close and the file can be moved.
    const auto abort_save = [&]() {
        entity_stmt.reset(); fact_stmt.reset();
        std::string ignored; exec(db.get(), "ROLLBACK;", ignored);
        db.reset(); std::filesystem::remove(temp, ec); return false;
    };
    if (!prepare(db.get(), "INSERT INTO entities(id,name,type) VALUES(?1,?2,?3)", entity_stmt, error) ||
        !prepare(db.get(), "INSERT INTO facts(id,subject_id,predicate,object_id,source,confidence,inferred) VALUES(?1,?2,?3,?4,?5,?6,?7)", fact_stmt, error)) {
        return abort_save();
    }
    for (const auto& e : graph.entities()) {
        sqlite3_reset(entity_stmt.get()); sqlite3_clear_bindings(entity_stmt.get());
        if (!bind_text(entity_stmt.get(), 1, e.id) || !bind_text(entity_stmt.get(), 2, e.name) ||
            !bind_text(entity_stmt.get(), 3, e.type) || sqlite3_step(entity_stmt.get()) != SQLITE_DONE) {
            error = db_error(db.get(), "Could not write entity");
            return abort_save();
        }
    }
    for (const auto& f : graph.facts()) {
        sqlite3_reset(fact_stmt.get()); sqlite3_clear_bindings(fact_stmt.get());
        if (!bind_text(fact_stmt.get(), 1, f.id) || !bind_text(fact_stmt.get(), 2, f.subject_id) ||
            !bind_text(fact_stmt.get(), 3, f.predicate) || !bind_text(fact_stmt.get(), 4, f.object_id) ||
            !bind_text(fact_stmt.get(), 5, f.source) || sqlite3_bind_double(fact_stmt.get(), 6, f.confidence) != SQLITE_OK ||
            sqlite3_bind_int(fact_stmt.get(), 7, f.inferred ? 1 : 0) != SQLITE_OK || sqlite3_step(fact_stmt.get()) != SQLITE_DONE) {
            error = db_error(db.get(), "Could not write fact");
            return abort_save();
        }
    }
    if (!exec(db.get(), "COMMIT; PRAGMA optimize;", error)) {
        return abort_save();
    }
    entity_stmt.reset(); fact_stmt.reset();
    db.reset();
    const auto bytes = std::filesystem::file_size(temp, ec);
    if (ec || bytes == 0 || bytes > static_cast<std::uintmax_t>(kMaxDatabaseBytes)) {
        error = "Created database is invalid or exceeds the 256 MiB limit.";
        std::filesystem::remove(temp, ec); return false;
    }
    if (!replace_file(temp, file, error)) { std::filesystem::remove(temp, ec); return false; }
    error.clear();
    return true;
}

bool Storage::load(KnowledgeGraph& graph, const std::filesystem::path& file, std::string& error) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(file, ec);
    if (ec) { error = "Could not inspect database file: " + ec.message(); return false; }
    if (size == 0 || size > static_cast<std::uintmax_t>(kMaxDatabaseBytes)) {
        error = "Database file is empty or exceeds the 256 MiB safety limit."; return false;
    }
    // Backward-compatible import for the v0.1/v0.2 line-based database format.
    {
        std::ifstream probe(file, std::ios::binary);
        std::string first_line;
        std::getline(probe, first_line);
        if (first_line == "MINDMESH_DB 1") {
            KnowledgeGraph legacy;
            std::string section;
            std::size_t count = 0;
            if (!(probe >> section >> count) || section != "ENTITIES" || count > kMaxEntities) {
                error = "Invalid legacy database entity section or count."; return false;
            }
            for (std::size_t i = 0; i < count; ++i) {
                Entity e;
                if (!(probe >> std::quoted(e.id) >> std::quoted(e.name) >> std::quoted(e.type)) ||
                    !legacy.add_entity(std::move(e))) {
                    error = "Invalid legacy entity record at index " + std::to_string(i); return false;
                }
            }
            if (!(probe >> section >> count) || section != "FACTS" || count > kMaxFacts) {
                error = "Invalid legacy database fact section or count."; return false;
            }
            for (std::size_t i = 0; i < count; ++i) {
                Fact f; int inferred = 0;
                if (!(probe >> std::quoted(f.id) >> std::quoted(f.subject_id) >> std::quoted(f.predicate)
                      >> std::quoted(f.object_id) >> std::quoted(f.source) >> f.confidence >> inferred) ||
                    (inferred != 0 && inferred != 1) || !std::isfinite(f.confidence) ||
                    !legacy.add_fact(Fact{std::move(f.id), std::move(f.subject_id), std::move(f.predicate),
                                          std::move(f.object_id), std::move(f.source), f.confidence, inferred == 1})) {
                    error = "Invalid legacy fact record at index " + std::to_string(i); return false;
                }
            }
            probe >> std::ws;
            if (!probe.eof()) { error = "Unexpected trailing data in legacy database."; return false; }
            if (!legacy.validate(error)) return false;
            graph = std::move(legacy);
            error.clear();
            return true;
        }
    }

    sqlite3* raw = nullptr;
    const auto path = file.string();
    if (sqlite3_open_v2(path.c_str(), &raw, SQLITE_OPEN_READONLY | SQLITE_OPEN_NOMUTEX, nullptr) != SQLITE_OK) {
        error = db_error(raw, "Could not open SQLite database");
        if (raw) sqlite3_close(raw);
        return false;
    }
    Db db(raw);
    if (!configure(db.get(), error)) return false;
    Stmt version_stmt;
    if (!prepare(db.get(), "SELECT value FROM metadata WHERE key='schema_version'", version_stmt, error)) return false;
    if (sqlite3_step(version_stmt.get()) != SQLITE_ROW || column_text(version_stmt.get(), 0) != std::to_string(kSchemaVersion)) {
        error = "Unsupported or missing MINDMESH database schema version."; return false;
    }

    KnowledgeGraph loaded;
    Stmt entities, facts;
    if (!prepare(db.get(), "SELECT id,name,type FROM entities ORDER BY rowid", entities, error) ||
        !prepare(db.get(), "SELECT id,subject_id,predicate,object_id,source,confidence,inferred FROM facts ORDER BY rowid", facts, error)) return false;
    std::size_t count = 0;
    int rc = SQLITE_ROW;
    while ((rc = sqlite3_step(entities.get())) == SQLITE_ROW) {
        if (++count > kMaxEntities) { error = "Entity count exceeds safety limit."; return false; }
        Entity e{column_text(entities.get(), 0), column_text(entities.get(), 1), column_text(entities.get(), 2)};
        if (!loaded.add_entity(std::move(e))) { error = "Invalid or duplicate entity in database."; return false; }
    }
    if (rc != SQLITE_DONE) { error = db_error(db.get(), "Could not read entities"); return false; }
    count = 0;
    while ((rc = sqlite3_step(facts.get())) == SQLITE_ROW) {
        if (++count > kMaxFacts) { error = "Fact count exceeds safety limit."; return false; }
        const double confidence = sqlite3_column_double(facts.get(), 5);
        const int inferred = sqlite3_column_int(facts.get(), 6);
        if ((inferred != 0 && inferred != 1) || !std::isfinite(confidence)) { error = "Invalid fact numeric value."; return false; }
        Fact f{column_text(facts.get(), 0), column_text(facts.get(), 1), column_text(facts.get(), 2),
               column_text(facts.get(), 3), column_text(facts.get(), 4), confidence, inferred == 1};
        if (!loaded.add_fact(std::move(f))) { error = "Invalid fact or broken entity reference in database."; return false; }
    }
    if (rc != SQLITE_DONE) { error = db_error(db.get(), "Could not read facts"); return false; }
    if (!loaded.validate(error)) return false;
    graph = std::move(loaded);
    error.clear();
    return true;
}
} // namespace mindmesh
