#include "mindmesh/reasoning_engine.hpp"

#include <algorithm>
#include <map>
#include <set>

namespace mindmesh {

InferenceResult ReasoningEngine::run_rules(KnowledgeGraph& graph) const {
    InferenceResult result;
    const auto works_at = graph.facts_for_relation("WORKS_AT");
    const auto located_in = graph.facts_for_relation("LOCATED_IN");

    // Rule: Person WORKS_AT Organization AND Organization LOCATED_IN Location
    //       => Person WORKS_IN Location.
    for (const auto& employment : works_at) {
        for (const auto& location : located_in) {
            if (employment.object_id != location.subject_id) continue;
            const std::string inferred_id = "infer_" + employment.id + "_" + location.id;
            if (graph.find_fact(inferred_id) != nullptr) continue;
            Fact inferred{inferred_id, employment.subject_id, "WORKS_IN", location.object_id,
                          "rule:WORKS_AT+LOCATED_IN", std::min(employment.confidence, location.confidence), true};
            if (graph.add_fact(inferred)) result.new_facts.push_back(std::move(inferred));
        }
    }
    return result;
}

std::vector<Contradiction> ReasoningEngine::detect_contradictions(
    const KnowledgeGraph& graph,
    const std::unordered_set<std::string>& functional_predicates) const {
    using Key = std::pair<std::string, std::string>;
    std::map<Key, std::vector<Fact>> grouped;
    for (const auto& fact : graph.facts()) {
        if (functional_predicates.contains(fact.predicate)) {
            grouped[{fact.subject_id, fact.predicate}].push_back(fact);
        }
    }

    std::vector<Contradiction> result;
    for (auto& [key, facts] : grouped) {
        std::set<std::string> distinct_objects;
        for (const auto& fact : facts) distinct_objects.insert(fact.object_id);
        if (distinct_objects.size() > 1) result.push_back({key.first, key.second, std::move(facts)});
    }
    return result;
}

} // namespace mindmesh
