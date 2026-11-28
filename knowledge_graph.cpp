#include "mindmesh/knowledge_graph.hpp"

#include <cmath>
#include <cstddef>
#include <algorithm>
#include <queue>
#include <unordered_set>
#include <utility>

namespace mindmesh {
namespace {
constexpr std::size_t kMaxFieldLength = 16 * 1024;
bool valid_text(const std::string& value, bool allow_empty = false) {
    if ((!allow_empty && value.empty()) || value.size() > kMaxFieldLength) return false;
    for (unsigned char ch : value) if (ch == 0) return false;
    return true;
}
}

bool KnowledgeGraph::add_entity(Entity entity) {
    if (!valid_text(entity.id) || !valid_text(entity.name) || !valid_text(entity.type) ||
        entity_index_.contains(entity.id)) return false;
    entity_index_.emplace(entity.id, entities_.size());
    entities_.push_back(std::move(entity));
    return true;
}

bool KnowledgeGraph::add_fact(Fact fact) {
    if (!valid_text(fact.id) || !valid_text(fact.predicate) || !valid_text(fact.source, true) ||
        fact_index_.contains(fact.id) || !entity_index_.contains(fact.subject_id) ||
        !entity_index_.contains(fact.object_id) || !std::isfinite(fact.confidence) ||
        fact.confidence < 0.0 || fact.confidence > 1.0) return false;
    fact_index_.emplace(fact.id, facts_.size());
    facts_.push_back(std::move(fact));
    return true;
}

bool KnowledgeGraph::remove_fact(const std::string& id) {
    const auto it = fact_index_.find(id);
    if (it == fact_index_.end()) return false;
    facts_.erase(facts_.begin() + static_cast<std::ptrdiff_t>(it->second));
    prune_unsupported_inferences();
    return true;
}

bool KnowledgeGraph::remove_entity(const std::string& id) {
    const auto it = entity_index_.find(id);
    if (it == entity_index_.end()) return false;
    entities_.erase(entities_.begin() + static_cast<std::ptrdiff_t>(it->second));
    facts_.erase(std::remove_if(facts_.begin(), facts_.end(), [&](const Fact& fact) {
        return fact.subject_id == id || fact.object_id == id;
    }), facts_.end());
    entity_index_.clear();
    for (std::size_t i = 0; i < entities_.size(); ++i) entity_index_.emplace(entities_[i].id, i);
    prune_unsupported_inferences();
    return true;
}

bool KnowledgeGraph::update_entity(const Entity& entity) {
    const auto it = entity_index_.find(entity.id);
    if (it == entity_index_.end() || !valid_text(entity.name) || !valid_text(entity.type)) return false;
    entities_[it->second] = entity;
    return true;
}

void KnowledgeGraph::prune_unsupported_inferences() {
    std::unordered_map<std::string, std::vector<const Fact*>> locations;
    for (const auto& f : facts_) if (f.predicate == "LOCATED_IN") locations[f.subject_id].push_back(&f);
    std::unordered_set<std::string> supported;
    for (const auto& job : facts_) {
        if (job.predicate != "WORKS_AT") continue;
        const auto it = locations.find(job.object_id);
        if (it == locations.end()) continue;
        for (const Fact* place : it->second) supported.insert("infer_" + job.id + "_" + place->id);
    }
    facts_.erase(std::remove_if(facts_.begin(), facts_.end(), [&](const Fact& f) {
        return f.inferred && f.source == "rule:WORKS_AT+LOCATED_IN" && !supported.contains(f.id);
    }), facts_.end());
    fact_index_.clear();
    for (std::size_t i = 0; i < facts_.size(); ++i) fact_index_.emplace(facts_[i].id, i);
}

const Entity* KnowledgeGraph::find_entity(const std::string& id) const {
    const auto it = entity_index_.find(id);
    return it == entity_index_.end() ? nullptr : &entities_[it->second];
}
const Fact* KnowledgeGraph::find_fact(const std::string& id) const {
    const auto it = fact_index_.find(id);
    return it == fact_index_.end() ? nullptr : &facts_[it->second];
}
const std::vector<Entity>& KnowledgeGraph::entities() const noexcept { return entities_; }
const std::vector<Fact>& KnowledgeGraph::facts() const noexcept { return facts_; }

std::vector<Fact> KnowledgeGraph::facts_for_subject(const std::string& subject_id) const {
    std::vector<Fact> result;
    for (const auto& fact : facts_) if (fact.subject_id == subject_id) result.push_back(fact);
    return result;
}
std::vector<Fact> KnowledgeGraph::facts_for_relation(const std::string& predicate) const {
    std::vector<Fact> result;
    for (const auto& fact : facts_) if (fact.predicate == predicate) result.push_back(fact);
    return result;
}

std::vector<Fact> KnowledgeGraph::find_path(const std::string& start_id,
                                            const std::string& end_id,
                                            std::size_t max_depth) const {
    if (!entity_index_.contains(start_id) || !entity_index_.contains(end_id) ||
        max_depth == 0 || start_id == end_id) return {};
    struct State { std::string id; std::vector<Fact> path; };
    std::queue<State> pending;
    std::unordered_set<std::string> visited{start_id};
    pending.push({start_id, {}});
    while (!pending.empty()) {
        State current = std::move(pending.front()); pending.pop();
        if (current.path.size() >= max_depth) continue;
        for (const auto& fact : facts_) {
            if (fact.subject_id != current.id || visited.contains(fact.object_id)) continue;
            auto path = current.path;
            path.push_back(fact);
            if (fact.object_id == end_id) return path;
            visited.insert(fact.object_id);
            pending.push({fact.object_id, std::move(path)});
        }
    }
    return {};
}

bool KnowledgeGraph::validate(std::string& error) const {
    if (entity_index_.size() != entities_.size() || fact_index_.size() != facts_.size()) {
        error = "Internal index size does not match graph records."; return false;
    }
    for (std::size_t i = 0; i < entities_.size(); ++i) {
        const auto& e = entities_[i];
        const auto it = entity_index_.find(e.id);
        if (!valid_text(e.id) || !valid_text(e.name) || !valid_text(e.type) ||
            it == entity_index_.end() || it->second != i) {
            error = "Invalid entity or entity index."; return false;
        }
    }
    for (std::size_t i = 0; i < facts_.size(); ++i) {
        const auto& f = facts_[i];
        const auto it = fact_index_.find(f.id);
        if (!valid_text(f.id) || !valid_text(f.predicate) || !valid_text(f.source, true) ||
            it == fact_index_.end() || it->second != i || !entity_index_.contains(f.subject_id) ||
            !entity_index_.contains(f.object_id) || !std::isfinite(f.confidence) ||
            f.confidence < 0.0 || f.confidence > 1.0) {
            error = "Invalid fact or fact index."; return false;
        }
    }
    error.clear(); return true;
}

void KnowledgeGraph::clear() noexcept {
    entities_.clear(); facts_.clear(); entity_index_.clear(); fact_index_.clear();
}
} // namespace mindmesh
