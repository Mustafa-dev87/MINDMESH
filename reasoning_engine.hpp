#pragma once

#include "mindmesh/knowledge_graph.hpp"

#include <string>
#include <unordered_set>
#include <vector>

namespace mindmesh {

class ReasoningEngine {
public:
    // Applies a deliberately small, explainable rule set. Returns facts newly added.
    [[nodiscard]] InferenceResult run_rules(KnowledgeGraph& graph) const;

    // Only predicates explicitly declared functional are checked for conflicting values.
    [[nodiscard]] std::vector<Contradiction> detect_contradictions(
        const KnowledgeGraph& graph,
        const std::unordered_set<std::string>& functional_predicates) const;
};

} // namespace mindmesh
