#include "graphics/graphics_manager.hpp"

#include "graphics/settings_catalog.hpp"
#include "utils/logger.hpp"

#include <algorithm>

namespace gfxl {

GraphicsManager::GraphicsManager() : defs_(runtimeSettingDefs()) {
    staged_.resize(defs_.size());
    limits_.resize(defs_.size());
    runtime_.resize(defs_.size());
    for (size_t i = 0; i < defs_.size(); ++i) {
        staged_[i].overrideEnabled = false;
        staged_[i].value = defs_[i].initialValue;
        limits_[i] = {defs_[i].limitMin, defs_[i].limitMax};
    }
    active_ = staged_;
}

int GraphicsManager::indexOf(const std::string& id) const {
    for (size_t i = 0; i < defs_.size(); ++i)
        if (defs_[i].id == id) return static_cast<int>(i);
    return -1;
}

GraphicsManager::Snapshot GraphicsManager::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    Snapshot s;
    s.staged = staged_;
    s.active = active_;
    s.limits = limits_;
    s.runtime = runtime_;
    s.xml = xml_;
    s.xmlPath = xmlPath_.u8string();
    s.xmlError = xmlError_;
    for (const auto& v : xml_) {
        if (SettingsXml::formatValue(v.stagedValue, v.type) != v.fileValue && v.parseOk) {
            s.xmlDirty = true;
            break;
        }
    }
    s.modEnabled = modEnabled_;
    s.autoApply = autoApply_;
    s.pendingRuntime = staged_ != active_;
    return s;
}

void GraphicsManager::setModEnabled(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (modEnabled_ != enabled) {
        modEnabled_ = enabled;
        ++generation_;
    }
}

bool GraphicsManager::modEnabled() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return modEnabled_;
}

void GraphicsManager::setAutoApply(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    autoApply_ = enabled;
    if (autoApply_) commitLocked();
}

bool GraphicsManager::autoApply() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return autoApply_;
}

void GraphicsManager::commitLocked() {
    if (active_ != staged_) {
        active_ = staged_;
        ++generation_;
    }
}

ValidationResult GraphicsManager::setStagedValue(int index, double value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (index < 0 || index >= static_cast<int>(defs_.size())) return {false, value, "invalid setting index"};
    const ValidationResult r = validateValue(defs_[index], limits_[index], value);
    if (!r.ok) return r;
    staged_[index].value = value;
    if (autoApply_) commitLocked();
    return r;
}

void GraphicsManager::setStagedOverride(int index, bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (index < 0 || index >= static_cast<int>(defs_.size())) return;
    staged_[index].overrideEnabled = enabled;
    if (autoApply_) commitLocked();
}

void GraphicsManager::setStaged(int index, const SettingState& state) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (index < 0 || index >= static_cast<int>(defs_.size())) return;
    const ValidationResult r = validateValue(defs_[index], limits_[index], state.value);
    if (!r.ok) {
        LOG_WARN("graphics", "rejected value %g for '%s': %s", state.value, defs_[index].id.c_str(), r.error.c_str());
        staged_[index].overrideEnabled = state.overrideEnabled && validateValue(defs_[index], limits_[index],
                                                                               staged_[index].value).ok;
    } else {
        staged_[index] = state;
    }
    if (autoApply_) commitLocked();
}

void GraphicsManager::resetToDefault(int index) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (index < 0 || index >= static_cast<int>(defs_.size())) return;
    staged_[index].overrideEnabled = false;
    staged_[index].value = defs_[index].initialValue;
    limits_[index] = {defs_[index].limitMin, defs_[index].limitMax};
    if (autoApply_) commitLocked();
}

void GraphicsManager::resetCategory(Category category) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (size_t i = 0; i < defs_.size(); ++i) {
        if (defs_[i].category != category) continue;
        staged_[i].overrideEnabled = false;
        staged_[i].value = defs_[i].initialValue;
        limits_[i] = {defs_[i].limitMin, defs_[i].limitMax};
    }
    for (auto& v : xml_) {
        if (v.category != category) continue;
        double orig = 0;
        if (SettingsXml::parseValue(v.originalValue, v.type, &orig)) v.stagedValue = orig;
    }
    if (autoApply_) commitLocked();
}

bool GraphicsManager::setLimits(int index, Limits limits, std::string* error) {
    if (!std::isfinite(limits.min) || !std::isfinite(limits.max) || limits.min > limits.max) {
        if (error) *error = "limits must be finite and min <= max";
        return false;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (index < 0 || index >= static_cast<int>(defs_.size())) return false;
    const auto& d = defs_[index];
    if (d.type == ValueType::Bool || d.type == ValueType::Choice) {
        if (error) *error = "limits are fixed for boolean/choice settings";
        return false;
    }
    limits_[index] = limits;
    return true;
}

Limits GraphicsManager::limits(int index) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (index < 0 || index >= static_cast<int>(defs_.size())) return {};
    return limits_[index];
}

void GraphicsManager::applyRuntime() {
    std::lock_guard<std::mutex> lock(mutex_);
    commitLocked();
}

void GraphicsManager::revertRuntime() {
    std::lock_guard<std::mutex> lock(mutex_);
    staged_ = active_;
}

// ---------------------------------------------------------------- xml

void GraphicsManager::setXmlDocument(const SettingsXml& doc, const std::filesystem::path& path,
                                     const std::string& error) {
    std::lock_guard<std::mutex> lock(mutex_);
    // Keep limits and session-original values across reloads.
    std::map<std::string, Limits> oldLimits = pendingXmlLimits_;
    std::map<std::string, std::string> oldOriginal;
    for (const auto& v : xml_) {
        oldLimits[v.key] = v.limits;
        oldOriginal[v.key] = v.originalValue;
    }

    xmlDoc_ = doc;
    xmlPath_ = path;
    xmlError_ = error;
    xml_.clear();
    for (const auto& e : doc.entries()) {
        XmlSettingView v;
        v.key = e.key;
        v.fileValue = e.rawValue;
        auto oit = oldOriginal.find(e.key);
        v.originalValue = oit != oldOriginal.end() ? oit->second : e.rawValue;
        const XmlKeyInfo* info = findXmlKeyInfo(e.key);
        if (info) {
            v.known = true;
            v.label = info->label;
            v.description = info->description;
            v.category = info->category;
            v.type = info->type;
            v.normalMin = info->normalMin;
            v.normalMax = info->normalMax;
            v.limits = {info->limitMin, info->limitMax};
        } else {
            v.label = e.key;
            v.description = "Key found in your settings.xml; no metadata available. Type inferred from its value.";
            v.category = Category::Advanced;
            v.type = e.type;
            v.limits = v.type == ValueType::Bool ? Limits{0, 1}
                       : v.type == ValueType::Int ? Limits{0, 16}
                                                  : Limits{-1, 10};
        }
        if (const char* rid = runtimeEquivalentFor(e.key)) {
            for (const auto& d : defs_)
                if (d.id == rid) v.runtimeEquivalent = d.label;
        }
        v.parseOk = SettingsXml::parseValue(e.rawValue, v.type, &v.stagedValue);
        if (!v.parseOk) {
            // Metadata type disagrees with the file; trust the file.
            v.type = e.type;
            v.parseOk = SettingsXml::parseValue(e.rawValue, v.type, &v.stagedValue);
        }
        if (v.parseOk) {
            // The current file value is always representable even if outside default limits.
            v.limits.min = std::min(v.limits.min, v.stagedValue);
            v.limits.max = std::max(v.limits.max, v.stagedValue);
        }
        auto lit = oldLimits.find(e.key);
        if (lit != oldLimits.end() && v.type != ValueType::Bool) v.limits = lit->second;
        xml_.push_back(v);
    }
    pendingXmlLimits_.clear();
}

XmlSettingView* GraphicsManager::findXmlLocked(const std::string& key) {
    for (auto& v : xml_)
        if (v.key == key) return &v;
    return nullptr;
}

bool GraphicsManager::hasXmlKey(const std::string& key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& v : xml_)
        if (v.key == key) return true;
    return false;
}

ValidationResult GraphicsManager::setXmlStagedValue(const std::string& key, double value) {
    std::lock_guard<std::mutex> lock(mutex_);
    XmlSettingView* v = findXmlLocked(key);
    if (!v) return {false, value, "key not present in settings.xml"};
    SettingDef tmp;
    tmp.type = v->type;
    const ValidationResult r = validateValue(tmp, v->limits, value);
    if (r.ok) v->stagedValue = value;
    return r;
}

bool GraphicsManager::setXmlLimits(const std::string& key, Limits limits, std::string* error) {
    if (!std::isfinite(limits.min) || !std::isfinite(limits.max) || limits.min > limits.max) {
        if (error) *error = "limits must be finite and min <= max";
        return false;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    XmlSettingView* v = findXmlLocked(key);
    if (!v) {
        pendingXmlLimits_[key] = limits;  // config loaded before settings.xml
        return true;
    }
    if (v->type == ValueType::Bool) {
        if (error) *error = "limits are fixed for boolean settings";
        return false;
    }
    v->limits = limits;
    return true;
}

void GraphicsManager::resetXmlKey(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    XmlSettingView* v = findXmlLocked(key);
    if (!v) return;
    double orig = 0;
    if (SettingsXml::parseValue(v->originalValue, v->type, &orig)) v->stagedValue = orig;
}

void GraphicsManager::revertXml() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& v : xml_) {
        double cur = 0;
        if (SettingsXml::parseValue(v.fileValue, v.type, &cur)) v.stagedValue = cur;
    }
}

bool GraphicsManager::writeXml(std::string* error) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (xmlPath_.empty() || xml_.empty()) {
        if (error) *error = "settings.xml not loaded";
        return false;
    }
    SettingsXml doc = xmlDoc_;
    int changed = 0;
    for (const auto& v : xml_) {
        if (!v.parseOk) continue;
        const std::string formatted = SettingsXml::formatValue(v.stagedValue, v.type);
        if (formatted == v.fileValue) continue;
        doc.setRaw(v.key, formatted);
        LOG_INFO("settings.xml", "%s: %s -> %s (next launch)", v.key.c_str(), v.fileValue.c_str(), formatted.c_str());
        ++changed;
    }
    if (changed == 0) return true;
    if (!doc.saveToFile(xmlPath_, error)) return false;
    xmlDoc_ = doc;
    for (auto& v : xml_) {
        const XmlEntry* e = xmlDoc_.find(v.key);
        if (e) v.fileValue = e->rawValue;
    }
    return true;
}

std::map<std::string, double> GraphicsManager::xmlStagedValues() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::map<std::string, double> m;
    for (const auto& v : xml_)
        if (v.parseOk) m[v.key] = v.stagedValue;
    return m;
}

std::map<std::string, Limits> GraphicsManager::xmlLimits() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::map<std::string, Limits> m = pendingXmlLimits_;
    for (const auto& v : xml_) m[v.key] = v.limits;
    return m;
}

// ---------------------------------------------------------------- script thread

uint64_t GraphicsManager::activeGeneration() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return generation_;
}

void GraphicsManager::copyActive(std::vector<SettingState>* out, bool* modEnabled, uint64_t* generation) const {
    std::lock_guard<std::mutex> lock(mutex_);
    *out = active_;
    *modEnabled = modEnabled_;
    *generation = generation_;
}

void GraphicsManager::publishRuntime(std::vector<SettingRuntime> runtime) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (runtime.size() == runtime_.size()) runtime_ = std::move(runtime);
}

}  // namespace gfxl
