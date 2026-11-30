#include "graphics/model_groups.hpp"

#include <cctype>
#include <iterator>

namespace gfxl {

namespace {
#include "graphics/model_groups_data.inc"

template <size_t N>
ModelGroup makeGroup(const char* id, const char* const (&names)[N]) {
    ModelGroup g;
    g.settingId = id;
    for (const char* n : names) {
        g.names.emplace_back(n);
        g.hashes.push_back(joaat(n));
    }
    return g;
}
}  // namespace

uint32_t joaat(const std::string& text) {
    uint32_t h = 0;
    for (unsigned char c : text) {
        h += static_cast<uint32_t>(std::tolower(c));
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

bool parseModelSpec(const std::string& spec, uint32_t* out) {
    size_t b = 0, e = spec.size();
    while (b < e && std::isspace(static_cast<unsigned char>(spec[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(spec[e - 1]))) --e;
    const std::string s = spec.substr(b, e - b);
    if (s.empty() || s.size() > 128) return false;
    if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        if (s.size() > 10) return false;
        uint32_t v = 0;
        for (size_t i = 2; i < s.size(); ++i) {
            const char c = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
            int d;
            if (c >= '0' && c <= '9') d = c - '0';
            else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
            else return false;
            v = (v << 4) | static_cast<uint32_t>(d);
        }
        *out = v;
        return true;
    }
    for (char c : s)
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || c == '.')) return false;
    *out = joaat(s);
    return true;
}

const std::vector<ModelGroup>& modelGroups() {
    static const std::vector<ModelGroup> groups = {
        makeGroup("hide_trees", kTrees),
        makeGroup("hide_bushes", kBushes),
        makeGroup("hide_poles", kPoles),
        makeGroup("hide_traffic_props", kTraffic),
        makeGroup("hide_elec_boxes", kElecBoxes),
    };
    return groups;
}

const ModelGroup* findModelGroup(const std::string& settingId) {
    for (const auto& g : modelGroups())
        if (settingId == g.settingId) return &g;
    return nullptr;
}

}  // namespace gfxl
