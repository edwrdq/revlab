// The engines the app offers, in the order it shows them.
#pragma once
#include <string>
#include <vector>

namespace rl {
inline std::vector<std::string> preset_ids() { return {"k20a2", "f20c", "single", "inline6", "flat4", "v8", "v12"}; }
}  // namespace rl
