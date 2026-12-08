#pragma once

// The game natives used by this mod. Hashes, names, parameter lists and the
// first game build containing each native were verified against
// alloc8or/gta5-nativedb-data (natives.json) and the ScriptHookV SDK's
// natives.h. Hashes are original PC hashes; ScriptHookV translates them for
// the running build. Natives may only be called from the script thread.

#include "shv/shv.hpp"

#include <cstring>
#include <type_traits>

namespace natives {

#pragma pack(push, 1)
struct Vector3 {  // layout used by ScriptHookV (each component padded to 8 bytes)
    float x;
    uint32_t _px;
    float y;
    uint32_t _py;
    float z;
    uint32_t _pz;
};
#pragma pack(pop)

template <typename T>
inline void push(T v) {
    static_assert(sizeof(T) <= sizeof(uint64_t), "native argument too large");
    uint64_t raw = 0;
    std::memcpy(&raw, &v, sizeof(T));
    shv::nativePush64(raw);
}

template <typename R, typename... Args>
inline R invoke(uint64_t hash, Args... args) {
    shv::nativeInit(hash);
    (push(args), ...);
    uint64_t* result = shv::nativeCall();
    if constexpr (std::is_void_v<R>) {
        (void)result;
    } else {
        R r{};
        if (result) std::memcpy(&r, result, sizeof(R));
        return r;
    }
}

using BOOL_ = int;  // script BOOL is 32-bit

// PLAYER / ENTITY / MISC
inline int PLAYER_ID() { return invoke<int>(0x4F8644AF03D0E0D6); }
inline int PLAYER_PED_ID() { return invoke<int>(0xD80958FC74E988A6); }
inline bool IS_PLAYER_PLAYING(int player) { return invoke<BOOL_>(0x5E9564D8246B909A, player) != 0; }
inline bool DOES_ENTITY_EXIST(int entity) { return invoke<BOOL_>(0x7239B21A38F536BA, entity) != 0; }
inline Vector3 GET_ENTITY_COORDS(int entity, bool alive) {
    return invoke<Vector3>(0x3FEF770D40960D5A, entity, static_cast<BOOL_>(alive));
}
inline bool GET_IS_LOADING_SCREEN_ACTIVE() { return invoke<BOOL_>(0x10D0A8F259E93EC9) != 0; }
inline bool NETWORK_IS_SESSION_STARTED() { return invoke<BOOL_>(0x9DE624D2FC4B603F) != 0; }
inline bool NETWORK_IS_GAME_IN_PROGRESS() { return invoke<BOOL_>(0x10FAB35428CCC9D7) != 0; }
inline void DISABLE_ALL_CONTROL_ACTIONS(int control) { invoke<void>(0x5F4B6931816E599B, control); }
inline float GET_DISABLED_CONTROL_NORMAL(int control, int action) { return invoke<float>(0x11E65974A982637C, control, action); }
inline bool IS_DISABLED_CONTROL_PRESSED(int control, int action) {
    return invoke<BOOL_>(0xE2587F8CBBD87B1D, control, action) != 0;
}
inline bool IS_DISABLED_CONTROL_JUST_PRESSED(int control, int action) {
    return invoke<BOOL_>(0x91AEF906BCA88877, control, action) != 0;
}
inline void SET_MOUSE_CURSOR_THIS_FRAME() { invoke<void>(0xAAE7CE1D63167423); }
// eControl values from the ScriptHookV SDK enums.h
constexpr int kControlFrontend = 2;
constexpr int kInputCursorAccept = 237, kInputCursorCancel = 238, kInputCursorX = 239, kInputCursorY = 240,
              kInputCursorScrollUp = 241, kInputCursorScrollDown = 242;

// ENTITY (object hiding)
inline uint32_t GET_ENTITY_MODEL(int entity) { return invoke<uint32_t>(0x9F47B058362C84B5, entity); }
inline bool IS_ENTITY_VISIBLE(int entity) { return invoke<BOOL_>(0x47D6F43D77935C75, entity) != 0; }
inline void SET_ENTITY_VISIBLE(int entity, bool toggle) {
    invoke<void>(0xEA1C610A04DB6BBB, entity, static_cast<BOOL_>(toggle), static_cast<BOOL_>(false));
}
inline bool IS_ENTITY_A_MISSION_ENTITY(int entity) { return invoke<BOOL_>(0x0A7B270912999B3C, entity) != 0; }
inline bool IS_ENTITY_ATTACHED_TO_ANY_PED(int entity) { return invoke<BOOL_>(0xB1632E9A5F988D11, entity) != 0; }
inline void SET_ENTITY_COLLISION(int entity, bool toggle, bool keepPhysics) {
    invoke<void>(0x1A9205C1B9EE827F, entity, static_cast<BOOL_>(toggle), static_cast<BOOL_>(keepPhysics));
}
inline bool GET_ENTITY_COLLISION_DISABLED(int entity) { return invoke<BOOL_>(0xCCF1E97BEFDAE480, entity) != 0; }
inline void FREEZE_ENTITY_POSITION(int entity, bool toggle) {
    invoke<void>(0x428CA6DBD1094446, entity, static_cast<BOOL_>(toggle));
}
inline int GET_ENTITY_LOD_DIST(int entity) { return invoke<int>(0x4159C2762B5791D6, entity); }
inline void SET_ENTITY_LOD_DIST(int entity, int value) { invoke<void>(0x5927F96A78577363, entity, value); }
inline void CREATE_MODEL_HIDE(float x, float y, float z, float radius, uint32_t model, bool p5) {
    invoke<void>(0x8A97BCA30A0CE478, x, y, z, radius, model, static_cast<BOOL_>(p5));
}
inline void REMOVE_MODEL_HIDE(float x, float y, float z, float radius, uint32_t model, bool p5) {
    invoke<void>(0xD9E3006FB3CBD765, x, y, z, radius, model, static_cast<BOOL_>(p5));
}

// STREAMING / LOD
inline void OVERRIDE_LODSCALE_THIS_FRAME(float s) { invoke<void>(0xA76359FC80B2438E, s); }
inline float GET_LODSCALE() { return invoke<float>(0x0C15B0E443B2349D); }
inline void SET_REDUCE_PED_MODEL_BUDGET(bool t) { invoke<void>(0x77B5F9A36BF96710, static_cast<BOOL_>(t)); }
inline void SET_REDUCE_VEHICLE_MODEL_BUDGET(bool t) { invoke<void>(0x80C527893080CCF3, static_cast<BOOL_>(t)); }

// VEHICLE
inline void SET_DISTANT_CARS_ENABLED(bool t) { invoke<void>(0xF796359A959DF65D, static_cast<BOOL_>(t)); }
inline void SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(float m) { invoke<void>(0x245A6883D966D537, m); }
inline void SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(float m) { invoke<void>(0xB3B3359379FE77D3, m); }
inline void SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(float m) { invoke<void>(0xEAE6DCC7EEE3DB1D, m); }
inline void SET_AMBIENT_VEHICLE_RANGE_MULTIPLIER_THIS_FRAME(float m) { invoke<void>(0x90B6DA738A9A25DA, m); }

// PED / PATH
inline void SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(float m) { invoke<void>(0x95E3D6257B166CF2, m); }
inline void SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(float a, float b) { invoke<void>(0x7A556143A1C03898, a, b); }
inline void SET_AMBIENT_PED_RANGE_MULTIPLIER_THIS_FRAME(float m) { invoke<void>(0x0B919E1FB47CC4E0, m); }

// GRAPHICS
inline void DISABLE_VEHICLE_DISTANTLIGHTS(bool t) { invoke<void>(0xC9F98AC1884E73A2, static_cast<BOOL_>(t)); }
inline void CASCADE_SHADOWS_INIT_SESSION() { invoke<void>(0x03FC694AE06C5A20); }
inline void CASCADE_SHADOWS_SET_CASCADE_BOUNDS_SCALE(float s) { invoke<void>(0x5F0F3F56635809EF, s); }
inline void CASCADE_SHADOWS_SET_SPLIT_Z_EXP_WEIGHT(float w) { invoke<void>(0x36F6626459D91457, w); }
inline void CASCADE_SHADOWS_SET_SCREEN_SIZE_CHECK_ENABLED(bool t) {
    invoke<void>(0x25FC3E33A31AD0C9, static_cast<BOOL_>(t));
}
inline void CASCADE_SHADOWS_SET_SHADOW_SAMPLE_TYPE(const char* type) { invoke<void>(0xB11D94BC55F41932, type); }
inline void CASCADE_SHADOWS_CLEAR_SHADOW_SAMPLE_TYPE() { invoke<void>(0x27CB772218215325); }
inline void RENDER_SHADOWED_LIGHTS_WITH_NO_SHADOWS(bool t) { invoke<void>(0x03300B57FCAC6DDB, static_cast<BOOL_>(t)); }
inline void SET_ARTIFICIAL_LIGHTS_STATE(bool t) { invoke<void>(0x1268615ACE24D504, static_cast<BOOL_>(t)); }
inline void SET_NOISEOVERIDE(bool t) { invoke<void>(0xE787BF1C5CF823C9, static_cast<BOOL_>(t)); }
inline void SET_NOISINESSOVERIDE(float v) { invoke<void>(0xCB6A7C3BB17A0C67, v); }
inline void ANIMPOSTFX_STOP_ALL() { invoke<void>(0xB4EDDC19532BFB85); }
inline void SET_DISABLE_DECAL_RENDERING_THIS_FRAME() { invoke<void>(0x4B5CFC83122DF602); }
inline void DISABLE_PROCOBJ_CREATION() { invoke<void>(0x1612C45F9E3E0D44); }
inline void ENABLE_PROCOBJ_CREATION() { invoke<void>(0x5DEBD9C4DC995692); }
inline void PROCGRASS_ENABLE_CULLSPHERE(int handle, float x, float y, float z, float scale) {
    invoke<void>(0xAE51BC858F32BA66, handle, x, y, z, scale);
}
inline void PROCGRASS_DISABLE_CULLSPHERE(int handle) { invoke<void>(0x649C97D52332341A, handle); }
inline void SET_PARTICLE_FX_BULLET_IMPACT_LODRANGE_SCALE(float s) { invoke<void>(0xBB90E12CAC1DAB25, s); }
inline void SET_PARTICLE_FX_FOOT_LODRANGE_SCALE(float s) { invoke<void>(0x949F397A288B28B3, s); }
inline void SET_PARTICLE_FX_BANG_SCRAPE_LODRANGE_SCALE(float s) { invoke<void>(0x54E22EA2C1956A8D, s); }
inline void SET_PARTICLE_FX_SLIPSTREAM_LODRANGE_SCALE(float s) { invoke<void>(0x2B40A97646381508, s); }
inline void DISABLE_IN_WATER_PTFX(bool t) { invoke<void>(0xCFD16F0DB5A3535C, static_cast<BOOL_>(t)); }
inline void REMOVE_PARTICLE_FX_IN_RANGE(float x, float y, float z, float r) {
    invoke<void>(0xDD19FA1C6D657305, x, y, z, r);
}

// CAM
inline void SET_GAMEPLAY_CAM_MAX_MOTION_BLUR_STRENGTH_THIS_UPDATE(float v) { invoke<void>(0x0225778816FDC28C, v); }
inline void SET_GAMEPLAY_CAM_MOTION_BLUR_SCALING_THIS_UPDATE(float v) { invoke<void>(0x487A82C650EB7799, v); }

// WATER
inline void SET_DEEP_OCEAN_SCALER(float v) { invoke<void>(0xB96B00E976BE977F, v); }
inline float GET_DEEP_OCEAN_SCALER() { return invoke<float>(0x2B2A2CC86778B619); }
inline void RESET_DEEP_OCEAN_SCALER() { invoke<void>(0x5E5E99285AE812DB); }

// SKY
inline void UNLOAD_ALL_CLOUD_HATS() { invoke<void>(0x957E790EA1727B64); }

// HUD (feed notification above the minimap)
inline void BEGIN_TEXT_COMMAND_THEFEED_POST(const char* text) { invoke<void>(0x202709F4C58A0424, text); }
inline void ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(const char* text) { invoke<void>(0x6C188BE134E074AA, text); }
inline int END_TEXT_COMMAND_THEFEED_POST_TICKER(bool blink, bool p1) {
    return invoke<int>(0x2ED7843F8F801023, static_cast<BOOL_>(blink), static_cast<BOOL_>(p1));
}

}  // namespace natives
