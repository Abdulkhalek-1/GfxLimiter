#pragma once

#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace gfxl {

enum class ValueType { Float, Int, Bool, Choice };

// How a value reaches the engine.
enum class ApplyMode {
    PerFrame,    // native must be called every frame ("..._THIS_FRAME"); stops when override is off
    Persistent,  // native sets a state that persists; re-asserted periodically, restored on disable
    NextLaunch,  // only written to the game's settings.xml; NOT active until the game restarts
};

enum class Category {
    Textures,
    Shadows,
    Lighting,
    Reflections,
    Water,
    PostProcessing,
    AntiAliasing,
    DistanceLod,
    Population,
    ParticlesDetail,
    WorldObjects,
    Advanced,
    Count
};

const char* categoryName(Category c);
const char* applyModeName(ApplyMode m);

constexpr double kUnknown = std::numeric_limits<double>::quiet_NaN();
inline bool isKnown(double v) { return !std::isnan(v); }

// Static metadata describing one parameter.
struct SettingDef {
    std::string id;           // stable identifier used in JSON
    std::string label;
    Category category = Category::Advanced;
    ValueType type = ValueType::Float;
    ApplyMode mode = ApplyMode::PerFrame;

    std::string native;       // native(s) used, for documentation/UI
    std::string description;  // what it does
    std::string limitations;  // engine clamping / negative-value notes / verification status

    double gameDefault = kUnknown;  // engine value when not overridden (kUnknown if not documented)
    double initialValue = 0.0;      // value proposed when the user first enables the override
    double normalMin = kUnknown;    // range reachable through the game's own menu (if any)
    double normalMax = kUnknown;
    double limitMin = 0.0;          // default configurable hard limits (user-editable)
    double limitMax = 1.0;
    double step = 0.01;

    std::vector<std::string> choices;  // for ValueType::Choice
    int minBuild = 323;                // first game build that has the native(s)
    bool experimental = false;

    bool isNumeric() const { return type == ValueType::Float || type == ValueType::Int; }
};

// User-controlled, persisted state of a parameter.
struct SettingState {
    bool overrideEnabled = false;
    double value = 0.0;

    bool operator==(const SettingState& o) const {
        return overrideEnabled == o.overrideEnabled && value == o.value;
    }
    bool operator!=(const SettingState& o) const { return !(*this == o); }
};

struct Limits {
    double min = 0.0;
    double max = 1.0;
};

// Live status reported by the runtime controller.
enum class RuntimeStatus {
    Inactive,      // override off, engine default in effect
    Pending,       // staged change not yet applied (or waiting for game to be ready)
    Live,          // applied to the running engine
    Unsupported,   // native not available on this game build / no applier
    Blocked,       // mod disabled, online session, loading screen, incompatible game
    SavedNextLaunch,
};

const char* runtimeStatusName(RuntimeStatus s);

struct SettingRuntime {
    RuntimeStatus status = RuntimeStatus::Inactive;
    double appliedValue = 0.0;
    std::optional<double> readback;  // engine-reported value where a getter native exists
    std::string message;
};

// Validation result. Values are never silently clamped: out-of-limit input is
// rejected with a message so the user can widen the limit deliberately.
struct ValidationResult {
    bool ok = true;
    double value = 0.0;
    std::string error;
};

ValidationResult validateValue(const SettingDef& def, const Limits& limits, double value);

}  // namespace gfxl
