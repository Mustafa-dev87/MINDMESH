#pragma once

#include <string>
#include <vector>

namespace mindmesh {

struct Entity {
    std::string id;
    std::string name;
    std::string type;
};

struct Fact {
    std::string id;
    std::string subject_id;
    std::string predicate;
    std::string object_id;
    std::string source;
    double confidence{1.0};
    bool inferred{false};
};

struct Contradiction {
    std::string subject_id;
    std::string predicate;
    std::vector<Fact> conflicting_facts;
};

struct InferenceResult {
    std::vector<Fact> new_facts;
};

} // namespace mindmesh
