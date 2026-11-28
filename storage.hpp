#pragma once

#include "mindmesh/knowledge_graph.hpp"

#include <filesystem>
#include <string>

namespace mindmesh {

class Storage {
public:
    // Version 1 remains readable. Saves use a sibling temporary file and replacement step.
    // Limits are enforced before parsing to reduce malformed-file resource exhaustion.
    static bool save(const KnowledgeGraph& graph, const std::filesystem::path& file,
                     std::string& error);
    static bool load(KnowledgeGraph& graph, const std::filesystem::path& file,
                     std::string& error);
};

} // namespace mindmesh
