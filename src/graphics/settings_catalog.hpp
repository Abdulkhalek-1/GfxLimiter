#pragma once

#include "graphics/graphics_setting.hpp"

#include <string>
#include <vector>

namespace gfxl {

// Runtime (native-driven) parameters. Order = display order.
const std::vector<SettingDef>& runtimeSettingDefs();

// Metadata for keys found in the game's settings.xml <graphics> block.
// Keys present in the user's file but absent here are still exposed (in
// Advanced) with a generic description; this table only adds labels, category
// and the normal menu range.
struct XmlKeyInfo {
    const char* key;
    const char* label;
    Category category;
    ValueType type;
    double normalMin;
    double normalMax;
    double limitMin;  // default hard limit (user-editable)
    double limitMax;
    const char* description;
};

const XmlKeyInfo* findXmlKeyInfo(const std::string& key);

// Runtime setting id that changes the same thing live (where one exists), or nullptr.
const char* runtimeEquivalentFor(const std::string& key);

}  // namespace gfxl
