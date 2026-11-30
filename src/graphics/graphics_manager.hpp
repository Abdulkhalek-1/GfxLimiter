#pragma once

#include "graphics/graphics_setting.hpp"
#include "graphics/settings_xml.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace gfxl {

// A settings.xml key as presented to the UI.
struct XmlSettingView {
    std::string key;
    std::string label;
    std::string description;
    Category category = Category::Advanced;
    ValueType type = ValueType::Float;
    double normalMin = kUnknown;
    double normalMax = kUnknown;
    bool known = false;        // metadata present in the catalog
    std::string runtimeEquivalent;  // label of the runtime row doing the same live (may be empty)
    std::string fileValue;     // currently in settings.xml on disk
    std::string originalValue; // when first loaded this session
    double stagedValue = 0.0;  // what the user wants written
    bool parseOk = true;
    Limits limits;
};

// Thread-safe state model. Holds, per runtime parameter, the *staged* state
// (edited by the UI) and the *active* state (consumed by the runtime
// controller), plus the per-parameter runtime status reported back.
//
// Nothing here touches the game: the runtime controller reads the active state
// and applies it on the script thread. This keeps the UI independent of the
// game-memory/native layer.
class GraphicsManager {
public:
    GraphicsManager();

    struct Snapshot {
        std::vector<SettingState> staged;
        std::vector<SettingState> active;
        std::vector<Limits> limits;
        std::vector<SettingRuntime> runtime;
        std::vector<XmlSettingView> xml;
        std::string xmlPath;
        std::string xmlError;
        bool xmlDirty = false;    // staged xml values differ from file
        bool modEnabled = true;
        bool autoApply = true;
        bool pendingRuntime = false;
    };

    const std::vector<SettingDef>& defs() const { return defs_; }
    int indexOf(const std::string& id) const;

    Snapshot snapshot() const;

    // ---- global flags
    void setModEnabled(bool enabled);
    bool modEnabled() const;
    void setAutoApply(bool enabled);
    bool autoApply() const;

    // ---- runtime parameter editing (UI thread). Validation never clamps.
    ValidationResult setStagedValue(int index, double value);
    void setStagedOverride(int index, bool enabled);
    void setStaged(int index, const SettingState& state);  // validated; invalid values are rejected
    void resetToDefault(int index);
    void resetCategory(Category category);
    bool setLimits(int index, Limits limits, std::string* error);
    Limits limits(int index) const;

    void applyRuntime();   // staged -> active
    void revertRuntime();  // active -> staged

    // ---- settings.xml (next launch)
    void setXmlDocument(const SettingsXml& doc, const std::filesystem::path& path, const std::string& error);
    bool hasXmlKey(const std::string& key) const;
    ValidationResult setXmlStagedValue(const std::string& key, double value);
    bool setXmlLimits(const std::string& key, Limits limits, std::string* error);
    void resetXmlKey(const std::string& key);  // back to the value loaded at session start
    void revertXml();                          // staged -> file values
    // Writes staged values to disk. Returns false and fills error on failure.
    bool writeXml(std::string* error);
    std::map<std::string, double> xmlStagedValues() const;
    std::map<std::string, Limits> xmlLimits() const;

    // ---- script thread
    uint64_t activeGeneration() const;
    void copyActive(std::vector<SettingState>* out, bool* modEnabled, uint64_t* generation) const;
    void publishRuntime(std::vector<SettingRuntime> runtime);

private:
    void commitLocked();
    XmlSettingView* findXmlLocked(const std::string& key);

    mutable std::mutex mutex_;
    const std::vector<SettingDef>& defs_;
    std::vector<SettingState> staged_;
    std::vector<SettingState> active_;
    std::vector<Limits> limits_;
    std::vector<SettingRuntime> runtime_;
    uint64_t generation_ = 1;
    bool modEnabled_ = true;
    bool autoApply_ = true;

    SettingsXml xmlDoc_;
    std::filesystem::path xmlPath_;
    std::string xmlError_;
    std::vector<XmlSettingView> xml_;
    std::map<std::string, Limits> pendingXmlLimits_;  // limits loaded from config before the xml file
};

}  // namespace gfxl
