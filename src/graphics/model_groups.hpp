#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace gfxl {

// GTA V model-name hash (Jenkins one-at-a-time over the lower-cased name),
// identical to the GET_HASH_KEY native.
uint32_t joaat(const std::string& text);

// "0x1A2B3C4D" -> that hash; any other non-empty text -> joaat(text). Returns false for empty/invalid input.
bool parseModelSpec(const std::string& spec, uint32_t* out);

struct ModelGroup {
    const char* settingId;           // runtime setting that toggles this group
    std::vector<uint32_t> hashes;
    std::vector<std::string> names;
};

// Groups of map objects that can be hidden (trees, bushes, poles, ...).
const std::vector<ModelGroup>& modelGroups();
const ModelGroup* findModelGroup(const std::string& settingId);

}  // namespace gfxl
