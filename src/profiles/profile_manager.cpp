#include "profiles/profile_manager.hpp"

#include "utils/logger.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <system_error>

namespace gfxl {

bool readJsonFile(const std::filesystem::path& path, json* out, std::string* error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (error) *error = "cannot open " + path.u8string();
        return false;
    }
    std::stringstream ss;
    ss << in.rdbuf();
    // Limit input size: these files are a few KB; refuse anything absurd.
    if (ss.str().size() > 4 * 1024 * 1024) {
        if (error) *error = "file too large: " + path.u8string();
        return false;
    }
    json j = json::parse(ss.str(), nullptr, /*allow_exceptions=*/false, /*ignore_comments=*/true);
    if (j.is_discarded()) {
        if (error) *error = "invalid JSON in " + path.u8string();
        return false;
    }
    *out = std::move(j);
    return true;
}

bool writeJsonFile(const std::filesystem::path& path, const json& value, std::string* error) {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    auto tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            if (error) *error = "cannot write " + tmp.u8string();
            return false;
        }
        out << value.dump(2) << '\n';
        if (!out.good()) {
            if (error) *error = "write failed: " + tmp.u8string();
            return false;
        }
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::remove(tmp, ec);
        if (error) *error = "cannot replace " + path.u8string();
        return false;
    }
    return true;
}

json stateToJson(const GraphicsManager& gm, json base) {
    if (!base.is_object()) base = json::object();
    const auto snap = gm.snapshot();
    const auto& defs = gm.defs();

    json settings = base.contains("settings") && base["settings"].is_object() ? base["settings"] : json::object();
    json limits = base.contains("limits") && base["limits"].is_object() ? base["limits"] : json::object();
    for (size_t i = 0; i < defs.size(); ++i) {
        const auto& d = defs[i];
        json s = settings.contains(d.id) && settings[d.id].is_object() ? settings[d.id] : json::object();
        s["override"] = snap.staged[i].overrideEnabled;
        if (d.type == ValueType::Bool) {
            s["value"] = snap.staged[i].value != 0.0;
        } else {
            s["value"] = snap.staged[i].value;
        }
        if (d.type == ValueType::Choice) {
            const auto idx = static_cast<size_t>(snap.staged[i].value);
            if (idx < d.choices.size()) s["choice"] = d.choices[idx];
        }
        settings[d.id] = s;
        if (d.isNumeric()) limits[d.id] = {{"min", snap.limits[i].min}, {"max", snap.limits[i].max}};
    }
    base["settings"] = settings;
    base["limits"] = limits;

    json xml = json::object();
    json xmlLimits = json::object();
    for (const auto& v : snap.xml) {
        if (!v.parseOk) continue;
        if (v.type == ValueType::Bool)
            xml[v.key] = v.stagedValue != 0.0;
        else
            xml[v.key] = v.stagedValue;
        if (v.type != ValueType::Bool) xmlLimits[v.key] = {{"min", v.limits.min}, {"max", v.limits.max}};
    }
    // Keep keys stored earlier that are not in the current file (e.g. profile from another PC).
    if (base.contains("settings_xml") && base["settings_xml"].is_object()) {
        for (auto it = base["settings_xml"].begin(); it != base["settings_xml"].end(); ++it)
            if (!xml.contains(it.key())) xml[it.key()] = it.value();
    }
    if (!xml.empty() || base.contains("settings_xml")) base["settings_xml"] = xml;
    if (!xmlLimits.empty() || base.contains("settings_xml_limits")) base["settings_xml_limits"] = xmlLimits;
    return base;
}

namespace {

bool numberOf(const json& j, double* out) {
    if (j.is_boolean()) {
        *out = j.get<bool>() ? 1.0 : 0.0;
        return true;
    }
    if (j.is_number()) {
        *out = j.get<double>();
        return true;
    }
    return false;
}

bool readLimits(const json& j, Limits* out) {
    if (!j.is_object() || !j.contains("min") || !j.contains("max")) return false;
    double a = 0, b = 0;
    if (!numberOf(j["min"], &a) || !numberOf(j["max"], &b)) return false;
    *out = {a, b};
    return true;
}

}  // namespace

void stateFromJson(GraphicsManager& gm, const json& j, std::vector<std::string>* warnings) {
    auto warn = [&](const std::string& w) {
        LOG_WARN("profile", "%s", w.c_str());
        if (warnings) warnings->push_back(w);
    };
    if (!j.is_object()) {
        warn("state is not a JSON object");
        return;
    }
    const auto& defs = gm.defs();

    if (j.contains("limits") && j["limits"].is_object()) {
        for (auto it = j["limits"].begin(); it != j["limits"].end(); ++it) {
            const int idx = gm.indexOf(it.key());
            Limits l;
            if (idx < 0) continue;  // unknown id: kept in file, ignored here
            std::string err;
            if (!readLimits(it.value(), &l) || !gm.setLimits(idx, l, &err))
                warn("limits for '" + it.key() + "' ignored" + (err.empty() ? "" : ": " + err));
        }
    }

    if (j.contains("settings") && j["settings"].is_object()) {
        for (auto it = j["settings"].begin(); it != j["settings"].end(); ++it) {
            const int idx = gm.indexOf(it.key());
            if (idx < 0) {
                warn("unknown setting '" + it.key() + "' ignored");
                continue;
            }
            const auto& d = defs[idx];
            const json& s = it.value();
            if (!s.is_object()) continue;
            SettingState st;
            st.overrideEnabled = s.value("override", false);
            double v = d.initialValue;
            bool haveValue = false;
            if (d.type == ValueType::Choice && s.contains("choice") && s["choice"].is_string()) {
                const auto name = s["choice"].get<std::string>();
                auto f = std::find(d.choices.begin(), d.choices.end(), name);
                if (f != d.choices.end()) {
                    v = static_cast<double>(f - d.choices.begin());
                    haveValue = true;
                }
            }
            if (!haveValue && s.contains("value")) haveValue = numberOf(s["value"], &v);
            st.value = v;
            const auto r = validateValue(d, gm.limits(idx), v);
            if (!r.ok) {
                warn("value for '" + d.id + "' rejected: " + r.error);
                continue;
            }
            gm.setStaged(idx, st);
        }
    }

    if (j.contains("settings_xml_limits") && j["settings_xml_limits"].is_object()) {
        for (auto it = j["settings_xml_limits"].begin(); it != j["settings_xml_limits"].end(); ++it) {
            Limits l;
            std::string err;
            if (!readLimits(it.value(), &l) || !gm.setXmlLimits(it.key(), l, &err))
                warn("settings.xml limits for '" + it.key() + "' ignored" + (err.empty() ? "" : ": " + err));
        }
    }
    if (j.contains("settings_xml") && j["settings_xml"].is_object()) {
        for (auto it = j["settings_xml"].begin(); it != j["settings_xml"].end(); ++it) {
            if (!gm.hasXmlKey(it.key())) {
                // Profiles may target another game version / PC: not an error.
                LOG_DEBUG("profile", "settings.xml key '%s' not in this settings.xml - skipped", it.key().c_str());
                continue;
            }
            double v = 0;
            if (!numberOf(it.value(), &v)) {
                warn("settings.xml value for '" + it.key() + "' is not a number");
                continue;
            }
            const auto r = gm.setXmlStagedValue(it.key(), v);
            if (!r.ok) warn("settings.xml '" + it.key() + "' not staged: " + r.error);
        }
    }
}

// ---------------------------------------------------------------- ProfileManager

bool ProfileManager::isValidName(const std::string& name) {
    if (name.empty() || name.size() > 48) return false;
    if (name.front() == ' ' || name.back() == ' ') return false;  // Windows trims trailing spaces
    return std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ||
               c == ' ';
    });
}

std::filesystem::path ProfileManager::pathFor(const std::string& name) const { return dir_ / (name + ".json"); }

std::vector<std::string> ProfileManager::list() const {
    std::vector<std::string> names;
    std::error_code ec;
    if (!std::filesystem::is_directory(dir_, ec)) return names;
    for (std::filesystem::directory_iterator it(dir_, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec) || it->path().extension() != ".json") continue;
        const std::string stem = it->path().stem().u8string();
        if (isValidName(stem)) names.push_back(stem);
        if (names.size() >= 256) break;  // bounded
    }
    std::sort(names.begin(), names.end());
    return names;
}

bool ProfileManager::load(const std::string& name, GraphicsManager& gm, std::vector<std::string>* warnings,
                          std::string* error) {
    if (!isValidName(name)) {
        if (error) *error = "invalid profile name";
        return false;
    }
    json j;
    if (!readJsonFile(pathFor(name), &j, error)) return false;
    stateFromJson(gm, j, warnings);
    LOG_INFO("profile", "loaded profile '%s'", name.c_str());
    return true;
}

bool ProfileManager::save(const std::string& name, const GraphicsManager& gm, std::string* error) {
    if (!isValidName(name)) {
        if (error) *error = "invalid profile name (use letters, digits, spaces, '_' or '-')";
        return false;
    }
    json base = json::object();
    std::string ignored;
    readJsonFile(pathFor(name), &base, &ignored);  // preserve unknown fields of an existing profile
    if (!base.is_object()) base = json::object();
    base["name"] = name;
    json out = stateToJson(gm, base);
    if (!writeJsonFile(pathFor(name), out, error)) return false;
    LOG_INFO("profile", "saved profile '%s'", name.c_str());
    return true;
}

bool ProfileManager::remove(const std::string& name, std::string* error) {
    if (!isValidName(name)) {
        if (error) *error = "invalid profile name";
        return false;
    }
    std::error_code ec;
    if (!std::filesystem::remove(pathFor(name), ec)) {
        if (error) *error = ec ? ec.message() : "profile not found";
        return false;
    }
    return true;
}

bool ProfileManager::rename(const std::string& from, const std::string& to, std::string* error) {
    if (!isValidName(from) || !isValidName(to)) {
        if (error) *error = "invalid profile name (use letters, digits, spaces, '_' or '-')";
        return false;
    }
    std::error_code ec;
    if (!std::filesystem::exists(pathFor(from), ec)) {
        if (error) *error = "profile not found";
        return false;
    }
    // Case-only renames are the same file on Windows, so they are allowed.
    const bool sameFile = std::filesystem::exists(pathFor(to), ec) &&
                          std::filesystem::equivalent(pathFor(from), pathFor(to), ec);
    if (!sameFile && std::filesystem::exists(pathFor(to), ec)) {
        if (error) *error = "a profile named '" + to + "' already exists";
        return false;
    }
    json j;
    if (!readJsonFile(pathFor(from), &j, error)) return false;
    if (j.is_object()) j["name"] = to;
    if (!writeJsonFile(pathFor(to), j, error)) return false;
    if (!sameFile) std::filesystem::remove(pathFor(from), ec);
    LOG_INFO("profile", "renamed profile '%s' to '%s'", from.c_str(), to.c_str());
    return true;
}

std::string ProfileManager::next(const std::string& current) const {
    const auto names = list();
    if (names.empty()) return {};
    auto it = std::find(names.begin(), names.end(), current);
    if (it == names.end() || ++it == names.end()) return names.front();
    return *it;
}

}  // namespace gfxl
