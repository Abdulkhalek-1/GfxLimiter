#pragma once

#include "graphics/graphics_setting.hpp"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace gfxl {

// Minimal, format-preserving editor for GTA V's settings.xml.
//
// Only the value="..." attributes of self-closing elements inside <graphics>
// are touched; every other byte of the file is kept as-is (unknown keys,
// comments, ordering, other sections). Values written here only take effect
// the next time the game starts - they are never reported as live.
struct XmlEntry {
    std::string key;
    std::string rawValue;      // value currently in the file
    std::string originalValue; // value when the file was (re)loaded
    ValueType type = ValueType::Float;
};

class SettingsXml {
public:
    bool loadFromString(const std::string& text);
    bool loadFromFile(const std::filesystem::path& path, std::string* error);

    const std::vector<XmlEntry>& entries() const { return entries_; }
    const XmlEntry* find(const std::string& key) const;

    // Sets the value of an existing key (keys are never created). Returns false
    // if the key is not in the file.
    bool setValue(const std::string& key, double value, ValueType type);
    bool setRaw(const std::string& key, const std::string& raw);

    std::string toString() const;

    // Writes to `path` atomically (temp file + rename). Creates
    // <path>.gfxlimiter-backup once if it does not exist.
    bool saveToFile(const std::filesystem::path& path, std::string* error) const;

    static std::string formatValue(double value, ValueType type);
    static ValueType inferType(const std::string& raw);
    static bool parseValue(const std::string& raw, ValueType type, double* out);

    static std::filesystem::path backupPathFor(const std::filesystem::path& path);

private:
    struct Span {
        size_t valueBegin;
        size_t valueEnd;
    };
    std::string text_;
    std::vector<XmlEntry> entries_;
    std::vector<Span> spans_;  // parallel to entries_
};

}  // namespace gfxl
