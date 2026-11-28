#include "mindmesh/reasoning_engine.hpp"
#include "mindmesh/storage.hpp"

#include <sqlite3.h>

#include <filesystem>
#include <iostream>
#include <array>
#include <limits>
#include <fstream>
#include <stdexcept>

using namespace mindmesh;

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void test_graph_validation_and_path() {
    KnowledgeGraph graph;
    require(graph.add_entity({"a", "A", "Person"}), "entity A should be added");
    require(graph.add_entity({"b", "B", "Organization"}), "entity B should be added");
    require(graph.add_entity({"c", "C", "Location"}), "entity C should be added");
    require(!graph.add_entity({"a", "Duplicate", "Person"}), "duplicate entity ID must fail");
    require(graph.add_fact({"f1", "a", "WORKS_AT", "b", "test", 1.0, false}), "fact f1 should be added");
    require(graph.add_fact({"f2", "b", "LOCATED_IN", "c", "test", 1.0, false}), "fact f2 should be added");
    require(graph.find_path("a", "c").size() == 2, "two-hop path should be found");
    require(!graph.add_fact({"bad", "missing", "REL", "c", "test", 1.0, false}), "unknown entity reference must fail");
    require(!graph.add_fact({"nan", "a", "REL", "c", "test", std::numeric_limits<double>::quiet_NaN(), false}), "NaN confidence must fail");
    require(!graph.add_fact({"inf", "a", "REL", "c", "test", std::numeric_limits<double>::infinity(), false}), "infinite confidence must fail");
    require(graph.find_path("a", "c", 1).empty(), "path depth limit must be enforced");
}

void test_graph_deletion_keeps_indexes_consistent() {
    KnowledgeGraph graph;
    require(graph.add_entity({"a", "A", "Concept"}), "entity a should be added");
    require(graph.add_entity({"b", "B", "Concept"}), "entity b should be added");
    require(graph.add_entity({"c", "C", "Concept"}), "entity c should be added");
    require(graph.add_fact({"f1", "a", "LINKS_TO", "b", "test", 1.0, false}), "fact f1 should be added");
    require(graph.add_fact({"f2", "b", "LINKS_TO", "c", "test", 1.0, false}), "fact f2 should be added");
    require(graph.remove_fact("f1"), "existing fact should be removable");
    require(!graph.find_fact("f1") && graph.find_fact("f2"), "fact index should be rebuilt after deletion");
    require(graph.add_fact({"f1", "a", "LINKS_TO", "c", "test", 1.0, false}), "deleted fact ID should be reusable");
    require(graph.remove_entity("b"), "existing entity should be removable");
    require(graph.find_entity("b") == nullptr, "deleted entity should be absent");
    require(graph.facts().size() == 1 && graph.find_fact("f1"), "entity deletion should cascade only to attached facts");
    std::string error;
    require(graph.validate(error), "indexes should remain valid after deletions");
}

void test_inference_and_contradictions() {
    KnowledgeGraph graph;
    graph.add_entity({"p", "Person", "Person"});
    graph.add_entity({"o", "Org", "Organization"});
    graph.add_entity({"x", "Place X", "Location"});
    graph.add_entity({"y", "Place Y", "Location"});
    graph.add_fact({"f1", "p", "WORKS_AT", "o", "source A", 0.9, false});
    graph.add_fact({"f2", "o", "LOCATED_IN", "x", "source B", 0.8, false});
    graph.add_fact({"f3", "o", "LOCATED_IN", "y", "source C", 0.7, false});
    ReasoningEngine engine;
    const auto inferred = engine.run_rules(graph);
    require(inferred.new_facts.size() == 2, "two distinct location inferences expected");
    require(graph.facts_for_relation("WORKS_IN").size() == 2, "inferred facts should be stored");
    const auto contradictions = engine.detect_contradictions(graph, {"LOCATED_IN"});
    require(contradictions.size() == 1, "one functional-property contradiction expected");
    require(contradictions.front().conflicting_facts.size() == 2, "both conflicting claims should be retained");
}

void test_failed_load_does_not_mutate_graph() {
    KnowledgeGraph graph;
    require(graph.add_entity({"keep", "Keep", "Test"}), "seed entity should be added");
    const auto path = std::filesystem::temp_directory_path() / "mindmesh_invalid_test.db";
    { std::ofstream out(path, std::ios::binary); out << "MINDMESH_DB 1\nENTITIES 999999999\n"; }
    std::string error;
    require(!Storage::load(graph, path, error), "oversized record count must be rejected");
    require(graph.entities().size() == 1 && graph.find_entity("keep"), "failed load must preserve existing graph");
    std::filesystem::remove(path);
}

void test_invalid_database_trailing_data() {
    KnowledgeGraph graph;
    const auto path = std::filesystem::temp_directory_path() / "mindmesh_trailing_test.db";
    { std::ofstream out(path, std::ios::binary); out << "MINDMESH_DB 1\nENTITIES 0\nFACTS 0\nmalicious-trailing-data"; }
    std::string error;
    require(!Storage::load(graph, path, error), "unexpected trailing data must be rejected");
    std::filesystem::remove(path);
}



void test_legacy_database_import() {
    const auto path = std::filesystem::temp_directory_path() / "mindmesh_legacy_import.db";
    {
        std::ofstream out(path, std::ios::binary);
        out << "MINDMESH_DB 1\nENTITIES 2\n"
            << std::quoted(std::string("p")) << ' ' << std::quoted(std::string("Person")) << ' ' << std::quoted(std::string("Person")) << '\n'
            << std::quoted(std::string("c")) << ' ' << std::quoted(std::string("City")) << ' ' << std::quoted(std::string("Location")) << '\n'
            << "FACTS 1\n"
            << std::quoted(std::string("f")) << ' ' << std::quoted(std::string("p")) << ' '
            << std::quoted(std::string("LIVES_IN")) << ' ' << std::quoted(std::string("c")) << ' '
            << std::quoted(std::string("old import")) << " 0.9 0\n";
    }
    KnowledgeGraph loaded;
    std::string error;
    require(Storage::load(loaded, path, error), "legacy v1 database should import");
    require(loaded.entities().size() == 2 && loaded.facts().size() == 1, "legacy import should preserve records");
    const auto upgraded = path.string() + ".sqlite";
    require(Storage::save(loaded, upgraded, error), "imported legacy graph should save as SQLite");
    KnowledgeGraph reopened;
    require(Storage::load(reopened, upgraded, error), "upgraded SQLite database should reopen");
    require(reopened.find_fact("f") != nullptr, "upgraded database should retain fact");
    std::filesystem::remove(path);
    std::filesystem::remove(upgraded);
}

void test_sqlite_storage_format_and_reopen() {
    KnowledgeGraph graph;
    require(graph.add_entity({"alice", "Alice", "Person"}), "entity should be added");
    require(graph.add_entity({"lab", "Research Lab", "Organization"}), "entity should be added");
    require(graph.add_fact({"f1", "alice", "WORKS_AT", "lab", "verified source", 0.875, false}), "fact should be added");
    const auto path = std::filesystem::temp_directory_path() / "mindmesh_sqlite_test.db";
    std::string error;
    require(Storage::save(graph, path, error), "SQLite save should succeed");
    std::ifstream in(path, std::ios::binary);
    std::array<char, 16> header{};
    in.read(header.data(), static_cast<std::streamsize>(header.size()));
    require(std::string(header.data(), header.size()) == std::string("SQLite format 3\0", 16), "saved database must be SQLite format");
    KnowledgeGraph loaded;
    require(Storage::load(loaded, path, error), "SQLite load should succeed");
    require(loaded.entities().size() == 2 && loaded.facts().size() == 1, "SQLite round trip counts should match");
    require(loaded.find_fact("f1") && loaded.find_fact("f1")->confidence == 0.875, "SQLite should preserve fact values");
    std::filesystem::remove(path);
}

void test_removed_premise_drops_inference() {
    for (const bool remove_whole_entity : {false, true}) {
        KnowledgeGraph graph;
        graph.add_entity({"p", "Person", "Person"});
        graph.add_entity({"o", "Org", "Organization"});
        graph.add_entity({"x", "Place", "Location"});
        graph.add_fact({"f1", "p", "WORKS_AT", "o", "s", 1.0, false});
        graph.add_fact({"f2", "o", "LOCATED_IN", "x", "s", 1.0, false});
        graph.add_fact({"manual", "p", "WORKS_IN", "x", "user", 1.0, false});
        require(ReasoningEngine{}.run_rules(graph).new_facts.size() == 1, "one inference expected");
        require(remove_whole_entity ? graph.remove_entity("o") : graph.remove_fact("f1"), "premise removal");
        require(graph.facts_for_relation("WORKS_IN").size() == 1, "stale inference must be removed");
        require(graph.find_fact("manual") != nullptr, "user fact must survive");
        std::string error;
        require(graph.validate(error), "indexes must stay valid");
    }
}

void test_update_entity() {
    KnowledgeGraph graph;
    graph.add_entity({"a", "Old", "Concept"});
    require(graph.update_entity({"a", "New", "Person"}), "update should succeed");
    require(graph.find_entity("a")->name == "New", "name should change");
    require(!graph.update_entity({"a", "", "Person"}), "empty name must fail");
    require(!graph.update_entity({"missing", "N", "T"}), "unknown ID must fail");
}

void test_save_does_not_leak_file_handles() {
#ifdef __linux__
    const auto count = [] {
        std::size_t n = 0;
        for ([[maybe_unused]] const auto& e : std::filesystem::directory_iterator("/proc/self/fd")) ++n;
        return n;
    };
    KnowledgeGraph graph;
    graph.add_entity({"a", "A", "Concept"});
    const auto path = std::filesystem::temp_directory_path() / "mindmesh_fd_test.db";
    std::string error;
    const auto before = count();
    for (int i = 0; i < 20; ++i) require(Storage::save(graph, path, error), "save should succeed");
    require(count() == before, "save must close its database");
    std::filesystem::remove(path);
#endif
}

void test_storage_round_trip() {
    KnowledgeGraph original;
    original.add_entity({"a", "A Person", "Person"});
    original.add_entity({"b", "B Place", "Location"});
    original.add_fact({"f", "a", "LIVES_IN", "b", "test source", 0.95, false});
    const auto path = std::filesystem::temp_directory_path() / "mindmesh_test.db";
    std::string error;
    require(Storage::save(original, path, error), "database save should succeed");
    KnowledgeGraph loaded;
    require(Storage::load(loaded, path, error), "database load should succeed");
    require(loaded.entities().size() == 2, "loaded entity count should match");
    require(loaded.facts().size() == 1, "loaded fact count should match");
    std::filesystem::remove(path);
}
}

int main() {
    try {
        test_graph_validation_and_path();
        test_inference_and_contradictions();
        test_graph_deletion_keeps_indexes_consistent();
        test_storage_round_trip();
        test_removed_premise_drops_inference();
        test_update_entity();
        test_save_does_not_leak_file_handles();
        test_sqlite_storage_format_and_reopen();
        test_legacy_database_import();
        test_failed_load_does_not_mutate_graph();
        test_invalid_database_trailing_data();
        std::cout << "All MINDMESH tests passed.\n";
        sqlite3_shutdown();
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "TEST FAILURE: " << ex.what() << '\n';
        return 1;
    }
}
