#pragma once
// Unified policy registry for Skyjo v3: baselines, frozen V2 finalists, bug-fixed V2 ports,
// and the V3 META champion policy.

#include "../engine.hpp"
#include "v2_gemini_fixed.hpp"
#include "v2_sol_fixed.hpp"
#include "v3_meta.hpp"
// Include legacy archive adapter LAST so archived headers cannot leak symbols into v3 headers.
#include "v2_adapters.hpp"

#include <stdexcept>
#include <string>
#include <vector>

namespace skyjo {

inline std::vector<std::string> policy_names() {
    std::vector<std::string> names = baseline_names();
    names.push_back("v2-gemini-frozen");
    names.push_back("v2-sol-frozen");
    names.push_back("v2-gemini-fixed");
    names.push_back("v2-sol-fixed");
    names.push_back("v3-meta");
    return names;
}

inline Bot make_policy(const std::string& name) {
    if (is_baseline_name(name)) return baseline(name);
    if (name == "v2-gemini-frozen") return v2_adapters::gemini_frozen_bot();
    if (name == "v2-sol-frozen") return v2_adapters::sol_frozen_bot();
    if (name == "v2-gemini-fixed") return v2_gemini_fixed::bot();
    if (name == "v2-sol-fixed") return v2_sol_fixed::bot();
    if (name == "v3-meta") return v3_meta::bot();
    throw std::runtime_error("unknown policy: " + name);
}

}  // namespace skyjo
