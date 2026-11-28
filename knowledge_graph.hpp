#pragma once

#include "mindmesh/models.hpp"

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace mindmesh {

class KnowledgeGraph {
public:
    // IDs are unique. Fact endpoints must refer to existing entities.
    // Pointers returned by find_* remain valid only until the graph is modified.
    bool add_entity(Entity entity);
    bool add_fact(Fact fact);
    bool remove_fact(const std::string& id);
    bool remove_entity(const std::string& id);
    // Changes the name and type of an existing entity; its ID and relations are kept.
    bool update_entity(const Entity& entity);

    [[nodiscard]] const Entity* find_entity(const std::string& id) const;
    [[nodiscard]] const Fact* find_fact(const std::string& id) const;
    [[nodiscard]] const std::vector<Entity>& entities() const noexcept;
    [[nodiscard]] const std::vector<Fact>& facts() const noexcept;

    [[nodiscard]] std::vector<Fact> facts_for_subject(const std::string& subject_id) const;
    [[nodiscard]] std::vector<Fact> facts_for_relation(const std::string& predicate) const;
    [[nodiscard]] std::vector<Fact> find_path(const std::string& start_id,
                                              const std::string& end_id,
                                              std::size_t max_depth = 4) const;

    [[nodiscard]] bool validate(std::string& error) const;
    void clear() noexcept;

private:
    // Drops rule-derived facts whose premises no longer exist, then rebuilds the fact index.
    void prune_unsupported_inferences();
    std::vector<Entity> entities_;
    std::vector<Fact> facts_;
    std::unordered_map<std::string, std::size_t> entity_index_;
    std::unordered_map<std::string, std::size_t> fact_index_;
};

} // namespace mindmesh
