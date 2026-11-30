#include "graphics/settings_xml.hpp"

#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <system_error>

namespace gfxl {

namespace {

bool isNameChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || c == '.';
}

size_t findCaseInsensitive(const std::string& hay, const std::string& needle, size_t from) {
    if (needle.empty() || hay.size() < needle.size()) return std::string::npos;
    for (size_t i = from; i + needle.size() <= hay.size(); ++i) {
        size_t j = 0;
        while (j < needle.size() &&
               std::tolower(static_cast<unsigned char>(hay[i + j])) == std::tolower(static_cast<unsigned char>(needle[j])))
            ++j;
        if (j == needle.size()) return i;
    }
    return std::string::npos;
}

}  // namespace

bool SettingsXml::loadFromString(const std::string& text) {
    text_ = text;
    entries_.clear();
    spans_.clear();

    const size_t open = findCaseInsensitive(text_, "<graphics>", 0);
    if (open == std::string::npos) return false;
    const size_t close = findCaseInsensitive(text_, "</graphics>", open);
    if (close == std::string::npos) return false;

    size_t pos = open + 10;
    while (pos < close) {
        const size_t lt = text_.find('<', pos);
        if (lt == std::string::npos || lt >= close) break;
        size_t p = lt + 1;
        if (p < close && (text_[p] == '/' || text_[p] == '!' || text_[p] == '?')) {
            pos = p;
            continue;
        }
        const size_t nameBegin = p;
        while (p < close && isNameChar(text_[p])) ++p;
        const std::string name = text_.substr(nameBegin, p - nameBegin);
        const size_t gt = text_.find('>', p);
        if (name.empty() || gt == std::string::npos || gt > close) {
            pos = p;
            continue;
        }
        // Look for value="..." inside this tag only.
        const std::string tag = text_.substr(p, gt - p);
        const size_t attr = tag.find("value=\"");
        if (attr != std::string::npos) {
            const size_t vBegin = p + attr + 7;
            const size_t vEnd = text_.find('"', vBegin);
            if (vEnd != std::string::npos && vEnd < gt) {
                XmlEntry e;
                e.key = name;
                e.rawValue = text_.substr(vBegin, vEnd - vBegin);
                e.originalValue = e.rawValue;
                e.type = inferType(e.rawValue);
                entries_.push_back(e);
                spans_.push_back({vBegin, vEnd});
            }
        }
        pos = gt + 1;
    }
    return true;
}

bool SettingsXml::loadFromFile(const std::filesystem::path& path, std::string* error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (error) *error = "cannot open " + path.u8string();
        return false;
    }
    std::stringstream ss;
    ss << in.rdbuf();
    if (!loadFromString(ss.str())) {
        if (error) *error = "no <graphics> section found in " + path.u8string();
        return false;
    }
    return true;
}

const XmlEntry* SettingsXml::find(const std::string& key) const {
    for (const auto& e : entries_)
        if (e.key == key) return &e;
    return nullptr;
}

bool SettingsXml::setRaw(const std::string& key, const std::string& raw) {
    for (size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].key != key) continue;
        const Span s = spans_[i];
        const long long delta = static_cast<long long>(raw.size()) - static_cast<long long>(s.valueEnd - s.valueBegin);
        text_.replace(s.valueBegin, s.valueEnd - s.valueBegin, raw);
        entries_[i].rawValue = raw;
        spans_[i].valueEnd = s.valueBegin + raw.size();
        for (size_t j = 0; j < spans_.size(); ++j) {
            if (spans_[j].valueBegin > s.valueBegin) {
                spans_[j].valueBegin = static_cast<size_t>(static_cast<long long>(spans_[j].valueBegin) + delta);
                spans_[j].valueEnd = static_cast<size_t>(static_cast<long long>(spans_[j].valueEnd) + delta);
            }
        }
        return true;
    }
    return false;
}

bool SettingsXml::setValue(const std::string& key, double value, ValueType type) {
    return setRaw(key, formatValue(value, type));
}

std::string SettingsXml::toString() const { return text_; }

std::filesystem::path SettingsXml::backupPathFor(const std::filesystem::path& path) {
    auto b = path;
    b += ".gfxlimiter-backup";
    return b;
}

bool SettingsXml::saveToFile(const std::filesystem::path& path, std::string* error) const {
    std::error_code ec;
    const auto backup = backupPathFor(path);
    if (std::filesystem::exists(path, ec) && !std::filesystem::exists(backup, ec)) {
        std::filesystem::copy_file(path, backup, ec);
        if (ec) {
            if (error) *error = "could not create backup: " + ec.message();
            return false;
        }
    }
    auto tmp = path;
    tmp += ".gfxlimiter-tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            if (error) *error = "cannot write " + tmp.u8string();
            return false;
        }
        out << text_;
        if (!out.good()) {
            if (error) *error = "write failed for " + tmp.u8string();
            return false;
        }
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::remove(tmp, ec);
        if (error) *error = "could not replace settings.xml (is it read-only?)";
        return false;
    }
    return true;
}

std::string SettingsXml::formatValue(double value, ValueType type) {
    char buf[64];
    switch (type) {
        case ValueType::Bool:
            return value != 0.0 ? "true" : "false";
        case ValueType::Int:
        case ValueType::Choice:
            std::snprintf(buf, sizeof(buf), "%lld", static_cast<long long>(value));
            return buf;
        case ValueType::Float:
        default:
            std::snprintf(buf, sizeof(buf), "%f", value);  // game writes 6 decimals
            return buf;
    }
}

ValueType SettingsXml::inferType(const std::string& raw) {
    if (raw == "true" || raw == "false") return ValueType::Bool;
    if (raw.find('.') != std::string::npos) return ValueType::Float;
    return ValueType::Int;
}

bool SettingsXml::parseValue(const std::string& raw, ValueType type, double* out) {
    if (type == ValueType::Bool) {
        if (raw == "true") { *out = 1; return true; }
        if (raw == "false") { *out = 0; return true; }
        return false;
    }
    if (raw.empty()) return false;
    char* end = nullptr;
    errno = 0;
    const double v = std::strtod(raw.c_str(), &end);
    if (end == raw.c_str() || *end != '\0' || errno == ERANGE) return false;
    *out = v;
    return true;
}

}  // namespace gfxl
