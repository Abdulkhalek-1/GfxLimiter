#include "graphics/graphics_setting.hpp"

#include <cstdio>

namespace gfxl {

const char* categoryName(Category c) {
    switch (c) {
        case Category::Textures:        return "Textures & Streaming";
        case Category::Shadows:         return "Shadows";
        case Category::Lighting:        return "Lighting";
        case Category::Reflections:     return "Reflections";
        case Category::Water:           return "Water";
        case Category::PostProcessing:  return "Post Processing";
        case Category::AntiAliasing:    return "Anti-Aliasing";
        case Category::DistanceLod:     return "Distance & LOD";
        case Category::Population:      return "Population & Density";
        case Category::ParticlesDetail: return "Particles & Detail";
        case Category::WorldObjects:    return "World Objects (hide)";
        case Category::Advanced:        return "Advanced / Experimental";
        default:                        return "?";
    }
}

const char* applyModeName(ApplyMode m) {
    switch (m) {
        case ApplyMode::PerFrame:   return "Runtime (every frame)";
        case ApplyMode::Persistent: return "Runtime (persistent)";
        case ApplyMode::NextLaunch: return "Next launch (settings.xml)";
    }
    return "?";
}

const char* runtimeStatusName(RuntimeStatus s) {
    switch (s) {
        case RuntimeStatus::Inactive:        return "Default";
        case RuntimeStatus::Pending:         return "Pending";
        case RuntimeStatus::Live:            return "Live";
        case RuntimeStatus::Unsupported:     return "Unsupported";
        case RuntimeStatus::Blocked:         return "Blocked";
        case RuntimeStatus::SavedNextLaunch: return "Next launch";
    }
    return "?";
}

ValidationResult validateValue(const SettingDef& def, const Limits& limits, double value) {
    ValidationResult r;
    r.value = value;
    if (!std::isfinite(value)) {
        r.ok = false;
        r.error = "value is not a finite number";
        return r;
    }
    switch (def.type) {
        case ValueType::Bool:
            if (value != 0.0 && value != 1.0) {
                r.ok = false;
                r.error = "boolean must be 0 or 1";
            }
            return r;
        case ValueType::Choice:
            if (value != std::floor(value) || value < 0 || value >= static_cast<double>(def.choices.size())) {
                r.ok = false;
                r.error = "choice index out of range";
            }
            return r;
        case ValueType::Int:
            if (value != std::floor(value)) {
                r.ok = false;
                r.error = "integer setting requires a whole number";
                return r;
            }
            break;
        case ValueType::Float:
            break;
    }
    if (value < limits.min || value > limits.max) {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "outside configured limits [%g, %g] - widen the limits to allow it",
                      limits.min, limits.max);
        r.ok = false;
        r.error = buf;
    }
    return r;
}

}  // namespace gfxl
