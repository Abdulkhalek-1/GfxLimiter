#include "graphics/runtime_controller.hpp"

#include "graphics/model_groups.hpp"
#include "shv/natives.hpp"
#include "utils/logger.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>

namespace gfxl {

namespace n = natives;

namespace {
// CREATE_MODEL_HIDE sphere covering the whole map (Los Santos, Blaine County, Cayo Perico).
constexpr float kMapCenterX = 0.0f, kMapCenterY = 2000.0f, kMapCenterZ = 0.0f, kMapRadius = 10000.0f;
}  // namespace

RuntimeController::RuntimeController(GraphicsManager& gm, const GameInfo& game) : gm_(gm), game_(game) {
    const size_t count = gm_.defs().size();
    appliers_.resize(count);
    supported_.assign(count, false);
    engaged_.assign(count, false);
    lastValue_.assign(count, 0.0);
    lastAssert_.assign(count, 0);
    runtime_.resize(count);
    buildAppliers();

    for (size_t i = 0; i < count; ++i) {
        const auto& d = gm_.defs()[i];
        const bool hasApplier = static_cast<bool>(appliers_[i].apply);
        const bool buildOk = game_.build == 0 || game_.build >= d.minBuild;  // unknown build: trust ScriptHookV
        supported_[i] = hasApplier && buildOk;
        if (!hasApplier) {
            runtime_[i].status = RuntimeStatus::Unsupported;
            runtime_[i].message = "no runtime applier implemented";
            LOG_ERROR("runtime", "setting '%s' has no applier", d.id.c_str());
        } else if (!buildOk) {
            runtime_[i].status = RuntimeStatus::Unsupported;
            runtime_[i].message = "requires game build " + std::to_string(d.minBuild) + " or newer";
            LOG_WARN("runtime", "'%s' unsupported on build %d (needs %d)", d.id.c_str(), game_.build, d.minBuild);
        }
    }
}

void RuntimeController::buildAppliers() {
    auto set = [&](const char* id, Applier a) {
        const int i = gm_.indexOf(id);
        if (i >= 0) appliers_[static_cast<size_t>(i)] = std::move(a);
        else LOG_ERROR("runtime", "applier for unknown setting '%s'", id);
    };
    auto f = [](double v) { return static_cast<float>(v); };
    auto b = [](double v) { return v != 0.0; };

    // Distance & LOD
    set("lod_scale", {[=](double v) { n::OVERRIDE_LODSCALE_THIS_FRAME(f(v)); }, nullptr,
                      [] { return std::optional<double>(n::GET_LODSCALE()); }});
    set("distant_cars_disabled", {[=](double v) { n::SET_DISTANT_CARS_ENABLED(!b(v)); },
                                  [] { n::SET_DISTANT_CARS_ENABLED(true); }, nullptr});
    set("distant_vehicle_lights_disabled", {[=](double v) { n::DISABLE_VEHICLE_DISTANTLIGHTS(b(v)); },
                                            [] { n::DISABLE_VEHICLE_DISTANTLIGHTS(false); }, nullptr});
    // Streaming
    set("reduce_ped_model_budget", {[=](double v) { n::SET_REDUCE_PED_MODEL_BUDGET(b(v)); },
                                    [] { n::SET_REDUCE_PED_MODEL_BUDGET(false); }, nullptr});
    set("reduce_vehicle_model_budget", {[=](double v) { n::SET_REDUCE_VEHICLE_MODEL_BUDGET(b(v)); },
                                        [] { n::SET_REDUCE_VEHICLE_MODEL_BUDGET(false); }, nullptr});
    // Shadows
    Applier cascade;
    cascade.resetsCascadeShadows = true;
    cascade.restore = [] { n::CASCADE_SHADOWS_INIT_SESSION(); };
    cascade.apply = [=](double v) { n::CASCADE_SHADOWS_SET_CASCADE_BOUNDS_SCALE(f(v)); };
    set("shadow_cascade_bounds_scale", cascade);
    cascade.apply = [=](double v) { n::CASCADE_SHADOWS_SET_SPLIT_Z_EXP_WEIGHT(f(v)); };
    set("shadow_split_z_exp_weight", cascade);
    cascade.apply = [=](double v) { n::CASCADE_SHADOWS_SET_SCREEN_SIZE_CHECK_ENABLED(b(v)); };
    set("shadow_screen_size_check", cascade);
    {
        const int idx = gm_.indexOf("shadow_sample_type");
        const std::vector<std::string> choices = idx >= 0 ? gm_.defs()[static_cast<size_t>(idx)].choices
                                                          : std::vector<std::string>{};
        set("shadow_sample_type", {[choices](double v) {
                                       const auto k = static_cast<size_t>(v);
                                       if (k < choices.size()) n::CASCADE_SHADOWS_SET_SHADOW_SAMPLE_TYPE(choices[k].c_str());
                                   },
                                   [] { n::CASCADE_SHADOWS_CLEAR_SHADOW_SAMPLE_TYPE(); }, nullptr});
    }
    set("lights_no_shadows", {[=](double v) { n::RENDER_SHADOWED_LIGHTS_WITH_NO_SHADOWS(b(v)); },
                              [] { n::RENDER_SHADOWED_LIGHTS_WITH_NO_SHADOWS(false); }, nullptr});
    // Lighting
    set("artificial_lights_off", {[=](double v) { n::SET_ARTIFICIAL_LIGHTS_STATE(b(v)); },
                                  [] { n::SET_ARTIFICIAL_LIGHTS_STATE(false); }, nullptr});
    set("unload_cloud_hats", {[=](double v) {
                                  if (b(v)) n::UNLOAD_ALL_CLOUD_HATS();
                              },
                              nullptr, nullptr});
    // Water
    set("deep_ocean_scaler", {[=](double v) { n::SET_DEEP_OCEAN_SCALER(f(v)); }, [] { n::RESET_DEEP_OCEAN_SCALER(); },
                              [] { return std::optional<double>(n::GET_DEEP_OCEAN_SCALER()); }});
    // Post processing
    set("cam_motion_blur_max", {[=](double v) { n::SET_GAMEPLAY_CAM_MAX_MOTION_BLUR_STRENGTH_THIS_UPDATE(f(v)); },
                                nullptr, nullptr});
    set("cam_motion_blur_scaling", {[=](double v) { n::SET_GAMEPLAY_CAM_MOTION_BLUR_SCALING_THIS_UPDATE(f(v)); },
                                    nullptr, nullptr});
    set("noise_override", {[=](double v) {
                               n::SET_NOISEOVERIDE(true);
                               n::SET_NOISINESSOVERIDE(f(v));
                           },
                           [] { n::SET_NOISEOVERIDE(false); }, nullptr});
    set("stop_animpostfx", {[=](double v) {
                                if (b(v)) n::ANIMPOSTFX_STOP_ALL();
                            },
                            nullptr, nullptr});
    // Particles & detail
    set("disable_decals", {[=](double v) {
                               if (b(v)) n::SET_DISABLE_DECAL_RENDERING_THIS_FRAME();
                           },
                           nullptr, nullptr});
    set("disable_procobj", {[=](double v) {
                                if (b(v)) n::DISABLE_PROCOBJ_CREATION();
                                else n::ENABLE_PROCOBJ_CREATION();
                            },
                            [] { n::ENABLE_PROCOBJ_CREATION(); }, nullptr});
    {
        Applier a;
        a.needsPlayerPos = true;
        a.apply = [this, f](double v) { n::PROCGRASS_ENABLE_CULLSPHERE(0, px_, py_, pz_, f(v)); };
        a.restore = [] { n::PROCGRASS_DISABLE_CULLSPHERE(0); };
        set("grass_cull_radius", a);
        Applier r;
        r.needsPlayerPos = true;
        r.apply = [this, f](double v) { n::REMOVE_PARTICLE_FX_IN_RANGE(px_, py_, pz_, f(v)); };
        set("remove_ptfx_radius", r);
    }
    set("ptfx_bullet_impact_lod", {[=](double v) { n::SET_PARTICLE_FX_BULLET_IMPACT_LODRANGE_SCALE(f(v)); },
                                   [] { n::SET_PARTICLE_FX_BULLET_IMPACT_LODRANGE_SCALE(1.0f); }, nullptr});
    set("ptfx_foot_lod", {[=](double v) { n::SET_PARTICLE_FX_FOOT_LODRANGE_SCALE(f(v)); },
                          [] { n::SET_PARTICLE_FX_FOOT_LODRANGE_SCALE(1.0f); }, nullptr});
    set("ptfx_bang_scrape_lod", {[=](double v) { n::SET_PARTICLE_FX_BANG_SCRAPE_LODRANGE_SCALE(f(v)); },
                                 [] { n::SET_PARTICLE_FX_BANG_SCRAPE_LODRANGE_SCALE(1.0f); }, nullptr});
    set("ptfx_slipstream_lod", {[=](double v) { n::SET_PARTICLE_FX_SLIPSTREAM_LODRANGE_SCALE(f(v)); },
                                [] { n::SET_PARTICLE_FX_SLIPSTREAM_LODRANGE_SCALE(1.0f); }, nullptr});
    set("disable_in_water_ptfx", {[=](double v) { n::DISABLE_IN_WATER_PTFX(b(v)); },
                                  [] { n::DISABLE_IN_WATER_PTFX(false); }, nullptr});
    // World objects
    for (const auto& g : modelGroups()) {
        const std::string id = g.settingId;
        Applier a;
        a.reassert = false;  // CREATE_MODEL_HIDE registers a hide; repeating it would stack duplicates
        a.apply = [this, id](double v) { setGroupHidden(id, v != 0.0); };
        a.restore = [this, id] { setGroupHidden(id, false); };
        set(g.settingId, a);
    }
    {
        Applier a;
        a.reassert = false;
        a.apply = [this](double v) { setGroupHidden(kCustomGroupId, v != 0.0); };
        a.restore = [this] { setGroupHidden(kCustomGroupId, false); };
        set(kCustomGroupId, a);
        Applier all;
        all.reassert = false;
        all.apply = [this](double v) { setHideAllObjects(v != 0.0); };
        all.restore = [this] { setHideAllObjects(false); };
        set("hide_all_objects", all);
        Applier col;
        col.reassert = false;
        col.apply = [this](double v) { setRemoveCollision(v != 0.0); };
        col.restore = [this] { setRemoveCollision(false); };
        set("remove_hidden_collision", col);
        Applier lod;
        lod.reassert = false;
        lod.apply = [this](double v) { setObjectLodDistance(static_cast<int>(std::lround(std::clamp(v, 0.0, 65535.0)))); };
        lod.restore = [this] { setObjectLodDistance(-1); };
        set("object_render_distance", lod);
    }
    // Population
    set("ped_density", {[=](double v) { n::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(f(v)); }, nullptr, nullptr});
    set("scenario_ped_density",
        {[=](double v) { n::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(f(v), f(v)); }, nullptr, nullptr});
    set("vehicle_density", {[=](double v) { n::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(f(v)); }, nullptr, nullptr});
    set("random_vehicle_density",
        {[=](double v) { n::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(f(v)); }, nullptr, nullptr});
    set("parked_vehicle_density",
        {[=](double v) { n::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(f(v)); }, nullptr, nullptr});
    set("ambient_ped_range", {[=](double v) { n::SET_AMBIENT_PED_RANGE_MULTIPLIER_THIS_FRAME(f(v)); }, nullptr, nullptr});
    set("ambient_vehicle_range",
        {[=](double v) { n::SET_AMBIENT_VEHICLE_RANGE_MULTIPLIER_THIS_FRAME(f(v)); }, nullptr, nullptr});
}

void RuntimeController::restoreOne(size_t i, const char* reason) {
    if (!engaged_[i]) return;
    const auto& d = gm_.defs()[i];
    if (appliers_[i].restore) appliers_[i].restore();
    engaged_[i] = false;
    LOG_INFO("runtime", "'%s' restored to engine default (%s)", d.id.c_str(), reason);
    if (appliers_[i].resetsCascadeShadows) {
        // INIT_SESSION cleared every cascade override: re-apply the others next tick.
        for (size_t j = 0; j < appliers_.size(); ++j)
            if (j != i && appliers_[j].resetsCascadeShadows) lastAssert_[j] = 0;
    }
}

const std::vector<uint32_t>* RuntimeController::hashesFor(const std::string& id) const {
    if (id == kCustomGroupId) return &customHashes_;
    const ModelGroup* g = findModelGroup(id);
    return g ? &g->hashes : nullptr;
}

void RuntimeController::setCustomModels(std::vector<uint32_t> hashes) { customHashes_ = std::move(hashes); }

void RuntimeController::setGroupHidden(const std::string& id, bool hidden) {
    const std::vector<uint32_t>* hashes = hashesFor(id);
    if (!hashes) return;
    bool& state = groupHidden_[id];
    if (state == hidden) return;
    state = hidden;
    // Map-wide model hide: also covers static map entities of these models.
    for (uint32_t h : *hashes) {
        if (hidden)
            n::CREATE_MODEL_HIDE(kMapCenterX, kMapCenterY, kMapCenterZ, kMapRadius, h, true);
        else
            n::REMOVE_MODEL_HIDE(kMapCenterX, kMapCenterY, kMapCenterZ, kMapRadius, h, false);
    }
    hiddenHashes_.clear();
    for (const auto& kv : groupHidden_) {
        if (!kv.second) continue;
        if (const auto* hs = hashesFor(kv.first)) hiddenHashes_.insert(hs->begin(), hs->end());
    }
    LOG_INFO("runtime", "model group '%s' %s (%zu models)", id.c_str(), hidden ? "hidden" : "shown", hashes->size());
    sweepObjectPool();  // apply/revert spawned objects now
}

void RuntimeController::setHideAllObjects(bool hide) {
    if (hideAll_ == hide) return;
    hideAll_ = hide;
    LOG_INFO("runtime", "hide all movable objects: %s", hide ? "on" : "off");
    sweepObjectPool();
}

void RuntimeController::setRemoveCollision(bool remove) {
    if (removeCollision_ == remove) return;
    removeCollision_ = remove;
    LOG_INFO("runtime", "collision of hidden objects: %s", remove ? "removed" : "kept");
    sweepObjectPool();
}

void RuntimeController::setObjectLodDistance(int meters) {
    if (objectLod_ == meters) return;
    objectLod_ = meters;
    LOG_INFO("runtime", "movable object render distance: %d%s", meters, meters < 0 ? " (restored)" : " m");
    sweepObjectPool();
}

bool RuntimeController::objectFeaturesActive() const {
    return hideAll_ || !hiddenHashes_.empty() || objectLod_ >= 0;
}

void RuntimeController::sweepObjectPool() {
    const bool active = objectFeaturesActive();
    if (!active && !objectsModified_) {
        tracked_.clear();
        return;
    }
    pool_.resize(kPoolScan);
    const int count = std::min(shv::worldGetAllObjects(pool_.data(), kPoolScan), kPoolScan);
    if (count >= kPoolScan) LOG_WARN("runtime", "object pool scan truncated at %d objects", kPoolScan);
    ++sweepId_;
    bool anyModified = false;
    int changed = 0;
    for (int k = 0; k < count; ++k) {
        const int e = pool_[static_cast<size_t>(k)];
        auto it = tracked_.find(e);
        if (it == tracked_.end()) {
            if (!active) continue;  // only reverting: nothing to do for objects we never touched
            if (tracked_.size() >= kMaxTracked) continue;
            TrackedObject t;
            t.model = n::GET_ENTITY_MODEL(e);
            // Never touch mission props or objects held by peds (weapons, phones...).
            t.excluded = n::IS_ENTITY_A_MISSION_ENTITY(e) || n::IS_ENTITY_ATTACHED_TO_ANY_PED(e);
            it = tracked_.emplace(e, t).first;
        }
        TrackedObject& t = it->second;
        t.seen = sweepId_;
        if (t.excluded) continue;

        const bool wantHidden = hideAll_ || hiddenHashes_.count(t.model) > 0;
        if (wantHidden != t.hiddenByUs) {
            n::SET_ENTITY_VISIBLE(e, !wantHidden);
            t.hiddenByUs = wantHidden;
            ++changed;
        }
        // Remove = hidden + no collision + frozen (otherwise a physics object would fall through the world).
        const bool wantNoCollision = wantHidden && removeCollision_;
        if (wantNoCollision != t.collisionRemovedByUs) {
            if (wantNoCollision) {
                t.collisionWasDisabled = n::GET_ENTITY_COLLISION_DISABLED(e);
                if (!t.collisionWasDisabled) n::SET_ENTITY_COLLISION(e, false, false);
                n::FREEZE_ENTITY_POSITION(e, true);
            } else {
                if (!t.collisionWasDisabled) n::SET_ENTITY_COLLISION(e, true, true);
                n::FREEZE_ENTITY_POSITION(e, false);
            }
            t.collisionRemovedByUs = wantNoCollision;
            ++changed;
        }
        if (objectLod_ >= 0 && t.lodApplied != objectLod_) {
            if (t.lodApplied < 0) t.originalLod = n::GET_ENTITY_LOD_DIST(e);
            n::SET_ENTITY_LOD_DIST(e, objectLod_);
            t.lodApplied = objectLod_;
            ++changed;
        } else if (objectLod_ < 0 && t.lodApplied >= 0) {
            n::SET_ENTITY_LOD_DIST(e, t.originalLod);
            t.lodApplied = -1;
            ++changed;
        }
        anyModified |= t.hiddenByUs || t.collisionRemovedByUs || t.lodApplied >= 0;
    }
    // Objects no longer in the pool were deleted/streamed out: forget them.
    for (auto it = tracked_.begin(); it != tracked_.end();) {
        if (it->second.seen != sweepId_) it = tracked_.erase(it);
        else ++it;
    }
    objectsModified_ = anyModified;
    if (!active && !anyModified) tracked_.clear();
    if (changed > 0) LOG_DEBUG("runtime", "object sweep: %d changes, %d objects in pool, %zu tracked", changed, count,
                               tracked_.size());
}

void RuntimeController::restoreAll() {
    for (size_t i = 0; i < engaged_.size(); ++i) restoreOne(i, "restore all");
}

void RuntimeController::tick(bool menuOpen) {
    const uint64_t now = GetTickCount64();

    // ---- gate: game edition / online / loading
    std::string block;
    if (!game_.compatible()) {
        block = "incompatible game (" + game_.exeName + "): mod inactive";
    } else if (n::NETWORK_IS_SESSION_STARTED() || n::NETWORK_IS_GAME_IN_PROGRESS()) {
        block = "network session active: single-player only";
    } else if (n::GET_IS_LOADING_SCREEN_ACTIVE()) {
        block = "loading screen";
    }

    if (game_.compatible() && menuOpen) {
        // Keep the game from reacting to mouse/keyboard while the menu has focus.
        n::DISABLE_ALL_CONTROL_ACTIONS(0);
        n::DISABLE_ALL_CONTROL_ACTIONS(1);
        n::DISABLE_ALL_CONTROL_ACTIONS(2);
    }

    bool modEnabled = true;
    uint64_t gen = 0;
    gm_.copyActive(&active_, &modEnabled, &gen);
    if (block.empty() && !modEnabled) block = "mod disabled";

    if (block != lastBlockReason_) {
        if (!block.empty()) LOG_INFO("runtime", "application paused: %s", block.c_str());
        else if (!lastBlockReason_.empty()) LOG_INFO("runtime", "application resumed");
        lastBlockReason_ = block;
    }

    // Restore persistent overrides when blocked (except during a loading
    // screen, where the engine may not accept them; they stay as-is).
    const bool canCallNatives = game_.compatible() && block != "loading screen";
    if (!block.empty() && canCallNatives) restoreAll();

    havePlayer_ = false;
    if (block.empty()) {
        const int player = n::PLAYER_ID();
        const int ped = n::PLAYER_PED_ID();
        if (n::IS_PLAYER_PLAYING(player) && n::DOES_ENTITY_EXIST(ped)) {
            const auto pos = n::GET_ENTITY_COORDS(ped, false);
            px_ = pos.x;
            py_ = pos.y;
            pz_ = pos.z;
            havePlayer_ = true;
        }
    }

    const auto& defs = gm_.defs();
    for (size_t i = 0; i < defs.size(); ++i) {
        const auto& d = defs[i];
        auto& rt = runtime_[i];
        const auto& a = appliers_[i];
        if (!supported_[i]) continue;  // status/message set in constructor

        const bool want = active_[i].overrideEnabled;
        const double v = active_[i].value;

        if (!block.empty()) {
            rt.status = want ? RuntimeStatus::Blocked : RuntimeStatus::Inactive;
            rt.message = want ? block : "";
        } else if (!want) {
            restoreOne(i, "override off");
            rt.status = RuntimeStatus::Inactive;
            rt.message.clear();
        } else if (a.needsPlayerPos && !havePlayer_) {
            rt.status = RuntimeStatus::Pending;
            rt.message = "waiting for player";
        } else if (d.mode == ApplyMode::PerFrame) {
            a.apply(v);
            if (!engaged_[i] || lastValue_[i] != v)
                LOG_INFO("runtime", "'%s' = %g (per-frame)", d.id.c_str(), v);
            engaged_[i] = true;
            lastValue_[i] = v;
            rt.status = RuntimeStatus::Live;
            rt.appliedValue = v;
            rt.message = "applied every frame";
        } else {  // Persistent
            if (!engaged_[i] || lastValue_[i] != v || (a.reassert && now - lastAssert_[i] >= kReassertMs)) {
                if (!engaged_[i] || lastValue_[i] != v) LOG_INFO("runtime", "'%s' = %g (persistent)", d.id.c_str(), v);
                a.apply(v);
                engaged_[i] = true;
                lastValue_[i] = v;
                lastAssert_[i] = now;
            }
            rt.status = RuntimeStatus::Live;
            rt.appliedValue = v;
            rt.message = a.reassert ? "applied, re-asserted every second" : "applied";
        }

        if (a.readback && canCallNatives) rt.readback = a.readback();
    }

    if (block.empty() && objectFeaturesActive() && now - lastSweep_ >= kSweepMs) {
        sweepObjectPool();
        lastSweep_ = now;
    }

    if (now - lastPublish_ >= kPublishMs) {
        gm_.publishRuntime(runtime_);
        lastPublish_ = now;
    }
}

}  // namespace gfxl
