#include "mindmesh/reasoning_engine.hpp"
#include "mindmesh/storage.hpp"

#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_set>
#include <utility>

using namespace mindmesh;

namespace {
void print_help() {
    std::cout << R"(MINDMESH v0.3.0 commands
  help                                      Show this help
  demo                                      Load a small demonstration graph
  entities                                  List entities
  facts                                     List facts
  add-entity "id" "name" "type"          Add an entity
  add-fact "id" "subject" "predicate" "object" "source" confidence
                                            Add a sourced fact (confidence 0..1)
  path "start-id" "end-id" [max-depth]    Find one shortest directed path
  infer                                     Apply the explainable demo rule
  conflicts "PREDICATE"                    Find candidate conflicts for one predicate
  save "file-path"                         Save the graph
  load "file-path"                         Load a graph (only replaces on success)
  clear                                     Clear the in-memory graph
  quit                                      Exit
Text arguments containing spaces must be quoted. Database files are SQLite and are NOT encrypted in this version. Keep sensitive data out of them.
)";
}

void seed_demo(KnowledgeGraph& graph) {
    graph.clear();
    graph.add_entity({"person_ahmed", "Ahmed", "Person"});
    graph.add_entity({"company_x", "Company X", "Organization"});
    graph.add_entity({"cairo", "Cairo", "Location"});
    graph.add_entity({"alexandria", "Alexandria", "Location"});
    graph.add_fact({"fact_1", "person_ahmed", "WORKS_AT", "company_x", "demo dataset", 1.0, false});
    graph.add_fact({"fact_2", "company_x", "LOCATED_IN", "cairo", "demo dataset", 1.0, false});
    graph.add_fact({"fact_3", "company_x", "LOCATED_IN", "alexandria", "conflicting demo claim", 0.8, false});
}

int run_cli() {
    KnowledgeGraph graph;
    ReasoningEngine engine;
    std::cout << "MINDMESH v0.3.0 | Local Knowledge Reasoning Engine\nType 'help' for commands.\n";
    std::string line;
    while (std::cout << "\nmindmesh> " && std::getline(std::cin, line)) {
        if (line.size() > 64 * 1024) { std::cout << "Input line too long.\n"; continue; }
        std::istringstream input(line);
        std::string command;
        if (!(input >> command)) continue;
        std::string error;
        if (command == "quit" || command == "exit") break;
        if (command == "help") { print_help(); continue; }
        if (command == "demo") { seed_demo(graph); std::cout << "Demo graph loaded.\n"; continue; }
        if (command == "entities" || command == "facts") {
            if (command == "entities") {
                for (const auto& e : graph.entities()) std::cout << e.id << " | " << e.name << " | " << e.type << '\n';
            } else {
                for (const auto& f : graph.facts()) std::cout << f.id << ": " << f.subject_id << " --" << f.predicate << "--> " << f.object_id << (f.inferred ? " [inferred]" : "") << '\n';
            }
            continue;
        }
        if (command == "add-entity") {
            Entity e;
            if (!(input >> std::quoted(e.id) >> std::quoted(e.name) >> std::quoted(e.type))) { std::cout << "Usage: add-entity \"id\" \"name\" \"type\"\n"; continue; }
            std::cout << (graph.add_entity(std::move(e)) ? "Entity added.\n" : "Rejected: invalid or duplicate entity.\n");
            continue;
        }
        if (command == "add-fact") {
            Fact f;
            if (!(input >> std::quoted(f.id) >> std::quoted(f.subject_id) >> std::quoted(f.predicate)
                        >> std::quoted(f.object_id) >> std::quoted(f.source) >> f.confidence)) {
                std::cout << "Usage: add-fact \"id\" \"subject\" \"predicate\" \"object\" \"source\" confidence\n"; continue;
            }
            std::cout << (graph.add_fact(std::move(f)) ? "Fact added.\n" : "Rejected: check IDs, endpoints, and confidence (0..1).\n");
            continue;
        }
        if (command == "path") {
            std::string start, end; std::size_t depth = 4;
            if (!(input >> std::quoted(start) >> std::quoted(end))) { std::cout << "Usage: path \"start-id\" \"end-id\" [max-depth]\n"; continue; }
            input >> depth;
            const auto path = graph.find_path(start, end, depth);
            if (path.empty()) std::cout << "No directed path found within the depth limit.\n";
            else for (const auto& f : path) std::cout << f.subject_id << " --" << f.predicate << "--> " << f.object_id << '\n';
            continue;
        }
        if (command == "infer") {
            const auto result = engine.run_rules(graph);
            std::cout << "Added " << result.new_facts.size() << " inferred fact(s).\n";
            for (const auto& f : result.new_facts) std::cout << "  " << f.subject_id << " --" << f.predicate << "--> " << f.object_id << '\n';
            continue;
        }
        if (command == "conflicts") {
            std::string predicate;
            if (!(input >> std::quoted(predicate))) { std::cout << "Usage: conflicts \"PREDICATE\"\n"; continue; }
            const auto conflicts = engine.detect_contradictions(graph, {predicate});
            if (conflicts.empty()) std::cout << "No candidate conflicts found for " << predicate << ".\n";
            for (const auto& c : conflicts) {
                std::cout << c.subject_id << " has multiple values for " << c.predicate << ":";
                for (const auto& f : c.conflicting_facts) std::cout << " " << f.object_id;
                std::cout << " (review required; no claim selected)\n";
            }
            continue;
        }
        if (command == "save" || command == "load") {
            std::string path;
            if (!(input >> std::quoted(path))) { std::cout << "Usage: " << command << " \"file-path\"\n"; continue; }
            const bool ok = command == "save" ? Storage::save(graph, path, error) : Storage::load(graph, path, error);
            std::cout << (ok ? (command == "save" ? "Database saved.\n" : "Database loaded.\n") : "Operation failed: " + error + "\n");
            continue;
        }
        if (command == "clear") { graph.clear(); std::cout << "Graph cleared.\n"; continue; }
        std::cout << "Unknown command. Type 'help'.\n";
    }
    return 0;
}
}

int main() { return run_cli(); }
