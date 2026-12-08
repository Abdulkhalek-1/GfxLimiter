#include "graphics/settings_catalog.hpp"

#include <cstring>

namespace gfxl {

namespace {

SettingDef makeFloat(const char* id, const char* label, Category cat, ApplyMode mode, const char* native,
                     double gameDefault, double initial, double normalMin, double normalMax, double limitMin,
                     double limitMax, double step, const char* desc, const char* limits, int minBuild = 323,
                     bool experimental = false) {
    SettingDef d;
    d.id = id;
    d.label = label;
    d.category = cat;
    d.type = ValueType::Float;
    d.mode = mode;
    d.native = native;
    d.gameDefault = gameDefault;
    d.initialValue = initial;
    d.normalMin = normalMin;
    d.normalMax = normalMax;
    d.limitMin = limitMin;
    d.limitMax = limitMax;
    d.step = step;
    d.description = desc;
    d.limitations = limits;
    d.minBuild = minBuild;
    d.experimental = experimental;
    return d;
}

SettingDef makeBool(const char* id, const char* label, Category cat, ApplyMode mode, const char* native,
                    double gameDefault, double initial, const char* desc, const char* limits, int minBuild = 323,
                    bool experimental = false) {
    SettingDef d;
    d.id = id;
    d.label = label;
    d.category = cat;
    d.type = ValueType::Bool;
    d.mode = mode;
    d.native = native;
    d.gameDefault = gameDefault;
    d.initialValue = initial;
    d.normalMin = 0;
    d.normalMax = 1;
    d.limitMin = 0;
    d.limitMax = 1;
    d.step = 1;
    d.description = desc;
    d.limitations = limits;
    d.minBuild = minBuild;
    d.experimental = experimental;
    return d;
}

std::vector<SettingDef> buildRuntimeDefs() {
    using C = Category;
    using M = ApplyMode;
    std::vector<SettingDef> v;

    // ---------------- Distance & LOD ----------------
    v.push_back(makeFloat(
        "lod_scale", "LOD / distance scale", C::DistanceLod, M::PerFrame, "OVERRIDE_LODSCALE_THIS_FRAME (0xA76359FC80B2438E)",
        kUnknown, 0.5, 1.0, 200.0, 0.0, 200.0, 0.01,
        "Overrides the engine LOD scale ('extended distance scaling') every frame. Lower = models switch to low-detail "
        "LODs / disappear closer to the camera. The live value is read back with GET_LODSCALE.",
        "Native DB: normal 1.0, max ~200. Values between 0 and 1 go below the game's minimum. In-game testing "
        "showed negative values behave like their positive counterpart (the engine uses the magnitude), so 0 is "
        "the lowest meaningful value and the default lower limit."));
    v.push_back(makeBool(
        "distant_cars_disabled", "Disable distant cars", C::DistanceLod, M::Persistent, "SET_DISTANT_CARS_ENABLED (0xF796359A959DF65D)",
        0, 1, "Stops rendering of the far-away 'fake' traffic (impostor cars on distant roads).",
        "Restored with SET_DISTANT_CARS_ENABLED(true) when the override is turned off."));
    v.push_back(makeBool(
        "distant_vehicle_lights_disabled", "Disable distant vehicle lights", C::DistanceLod, M::Persistent,
        "DISABLE_VEHICLE_DISTANTLIGHTS (0xC9F98AC1884E73A2)", 0, 1,
        "Turns off the distant headlight/taillight sprites drawn on far roads.",
        "Restored with DISABLE_VEHICLE_DISTANTLIGHTS(false)."));

    // ---------------- Textures & streaming ----------------
    v.push_back(makeBool(
        "reduce_ped_model_budget", "Reduce ped model budget", C::Textures, M::Persistent, "SET_REDUCE_PED_MODEL_BUDGET (0x77B5F9A36BF96710)",
        0, 1, "Asks the streaming system to keep fewer pedestrian models resident (less memory/streaming).",
        "Restored with SET_REDUCE_PED_MODEL_BUDGET(false)."));
    v.push_back(makeBool(
        "reduce_vehicle_model_budget", "Reduce vehicle model budget", C::Textures, M::Persistent,
        "SET_REDUCE_VEHICLE_MODEL_BUDGET (0x80C527893080CCF3)", 0, 1,
        "Asks the streaming system to keep fewer vehicle models resident.",
        "Restored with SET_REDUCE_VEHICLE_MODEL_BUDGET(false)."));

    // ---------------- Shadows ----------------
    v.push_back(makeFloat(
        "shadow_cascade_bounds_scale", "Shadow distance (cascade bounds, runtime)", C::Shadows, M::Persistent,
        "CASCADE_SHADOWS_SET_CASCADE_BOUNDS_SCALE (0x5F0F3F56635809EF)", kUnknown, 0.5, kUnknown, kUnknown, -2.0, 10.0, 0.01,
        "Scales the cascaded-shadow-map bounds, i.e. how far from the camera dynamic shadows are drawn.",
        "Parameter is undocumented (named p0 in the native DB). Engine default is not documented; disabling the "
        "override calls CASCADE_SHADOWS_INIT_SESSION, which resets all script cascade-shadow overrides. "
        "Negative values are passed through unmodified (experimental).", 323, true));
    v.push_back(makeFloat(
        "shadow_split_z_exp_weight", "Shadow split Z exponent weight", C::Shadows, M::Persistent,
        "CASCADE_SHADOWS_SET_SPLIT_Z_EXP_WEIGHT (0x36F6626459D91457)", kUnknown, 0.5, kUnknown, kUnknown, -2.0, 10.0, 0.01,
        "Changes how the shadow cascades are distributed along view depth.",
        "Undocumented parameter; reset via CASCADE_SHADOWS_INIT_SESSION.", 323, true));
    {
        SettingDef d;
        d.id = "shadow_sample_type";
        d.label = "Shadow filter (sample type)";
        d.category = C::Shadows;
        d.type = ValueType::Choice;
        d.mode = M::Persistent;
        d.native = "CASCADE_SHADOWS_SET_SHADOW_SAMPLE_TYPE (0xB11D94BC55F41932)";
        d.choices = {"CSM_ST_POINT", "CSM_ST_LINEAR", "CSM_ST_TWOTAP", "CSM_ST_BOX3x3", "CSM_ST_BOX4x4",
                     "CSM_ST_DITHER2_LINEAR", "CSM_ST_CUBIC", "CSM_ST_DITHER4", "CSM_ST_DITHER16", "CSM_ST_SOFT16",
                     "CSM_ST_DITHER16_RPDB", "CSM_ST_POISSON16_RPDB_GNORM", "CSM_ST_HIGHRES_BOX4x4"};
        d.initialValue = 0;  // POINT = cheapest, hardest shadows (below the game's 'Sharp' soft-shadow option)
        d.limitMin = 0;
        d.limitMax = static_cast<double>(d.choices.size() - 1);
        d.step = 1;
        d.description = "Selects the shadow-map filtering kernel. CSM_ST_POINT is a single unfiltered tap - cheaper "
                        "and harder-edged than the lowest in-menu soft shadows option.";
        d.limitations = "Value list taken from the native DB. Restored with CASCADE_SHADOWS_CLEAR_SHADOW_SAMPLE_TYPE.";
        v.push_back(d);
    }
    v.push_back(makeBool(
        "shadow_screen_size_check", "Shadow screen-size check", C::Shadows, M::Persistent,
        "CASCADE_SHADOWS_SET_SCREEN_SIZE_CHECK_ENABLED (0x25FC3E33A31AD0C9)", kUnknown, 1,
        "When enabled, small on-screen objects are skipped when rendering shadow casters.",
        "Engine default undocumented; reset via CASCADE_SHADOWS_INIT_SESSION.", 323, true));
    v.push_back(makeBool(
        "lights_no_shadows", "Shadowed lights without shadows", C::Shadows, M::Persistent,
        "RENDER_SHADOWED_LIGHTS_WITH_NO_SHADOWS (0x03300B57FCAC6DDB)", 0, 1,
        "Renders shadow-casting local lights (street lamps, interiors) without their shadow maps.",
        "Restored with RENDER_SHADOWED_LIGHTS_WITH_NO_SHADOWS(false)."));

    // ---------------- Lighting ----------------
    v.push_back(makeBool(
        "artificial_lights_off", "Turn off artificial lights", C::Lighting, M::Persistent,
        "SET_ARTIFICIAL_LIGHTS_STATE (0x1268615ACE24D504)", 0, 1,
        "Turns off all artificial light sources in the map (street, building, vehicle lights, emissives). Used by the "
        "game for the EMP blackout.",
        "Gameplay-visible (night becomes dark). Restored with SET_ARTIFICIAL_LIGHTS_STATE(false).", 323, true));
    v.push_back(makeBool(
        "unload_cloud_hats", "Remove cloud layers", C::Lighting, M::Persistent,
        "UNLOAD_ALL_CLOUD_HATS (0x957E790EA1727B64)", 0, 1,
        "Unloads every cloud-hat layer in the sky, re-done every second because weather changes load them again.",
        "No restore native: the clouds come back with the next weather change. Weather itself is not changed.",
        323, true));

    // ---------------- Water ----------------
    v.push_back(makeFloat(
        "deep_ocean_scaler", "Deep ocean wave scaler", C::Water, M::Persistent, "SET_DEEP_OCEAN_SCALER (0xB96B00E976BE977F)",
        kUnknown, 0.0, 0.0, 2.0, -2.0, 10.0, 0.01,
        "Scales ocean wave intensity (~200 m around the player). 0 = flat ocean. Read back with GET_DEEP_OCEAN_SCALER.",
        "Native DB: >= 2.0 gives thunderstorm waves. Negative values are passed through (experimental); the "
        "read-back shows whether the engine keeps them. Restored with RESET_DEEP_OCEAN_SCALER."));

    // ---------------- Post processing ----------------
    v.push_back(makeFloat(
        "cam_motion_blur_max", "Motion blur strength (runtime)", C::PostProcessing, M::PerFrame,
        "SET_GAMEPLAY_CAM_MAX_MOTION_BLUR_STRENGTH_THIS_UPDATE (0x0225778816FDC28C)", kUnknown, 0.0, kUnknown, kUnknown,
        -1.0, 5.0, 0.01, "Caps the gameplay camera's motion-blur strength every frame. 0 = no camera motion blur.",
        "Parameter semantics only partly documented (used by the drunk cheat). Negative values are passed "
        "through (experimental).", 323, true));
    v.push_back(makeFloat(
        "cam_motion_blur_scaling", "Gameplay cam motion blur scaling", C::PostProcessing, M::PerFrame,
        "SET_GAMEPLAY_CAM_MOTION_BLUR_SCALING_THIS_UPDATE (0x487A82C650EB7799)", kUnknown, 0.0, kUnknown, kUnknown,
        -1.0, 5.0, 0.01, "Scales the gameplay camera motion blur every frame.",
        "Parameter semantics only partly documented. Negative values are passed through (experimental).", 323, true));
    v.push_back(makeFloat(
        "noise_override", "Film noise override", C::PostProcessing, M::Persistent,
        "SET_NOISEOVERIDE + SET_NOISINESSOVERIDE (0xE787BF1C5CF823C9, 0xCB6A7C3BB17A0C67)", kUnknown, 0.0, kUnknown,
        kUnknown, -1.0, 5.0, 0.01, "Forces the post-FX film-noise amount. 0 = no grain.",
        "Restored with SET_NOISEOVERIDE(false). Negative values are passed through (experimental).", 323, true));
    v.push_back(makeBool(
        "stop_animpostfx", "Suppress screen effects (AnimPostFX)", C::PostProcessing, M::PerFrame,
        "ANIMPOSTFX_STOP_ALL (0xB4EDDC19532BFB85)", 0, 1,
        "Stops all running full-screen AnimPostFX (switch/death/drug/transition effects) every frame.",
        "Affects scripted presentation effects too. Stops automatically when the override is off.", 323, true));

    // ---------------- Particles & detail ----------------
    v.push_back(makeBool(
        "disable_decals", "Disable decal rendering", C::ParticlesDetail, M::PerFrame,
        "SET_DISABLE_DECAL_RENDERING_THIS_FRAME (0x4B5CFC83122DF602)", 0, 1,
        "Skips decal rendering (bullet holes, blood, tyre marks, dirt projected onto surfaces).", "Per-frame native."));
    v.push_back(makeBool(
        "disable_procobj", "Disable procedural objects", C::ParticlesDetail, M::Persistent,
        "DISABLE_PROCOBJ_CREATION / ENABLE_PROCOBJ_CREATION (0x1612C45F9E3E0D44, 0x5DEBD9C4DC995692)", 0, 1,
        "Stops creation of procedural ground clutter (small rocks, debris, plants spawned on terrain).",
        "Already-created objects stay until streamed out. Restored with ENABLE_PROCOBJ_CREATION."));
    v.push_back(makeFloat(
        "grass_cull_radius", "Grass cull sphere radius", C::ParticlesDetail, M::PerFrame,
        "PROCGRASS_ENABLE_CULLSPHERE (0xAE51BC858F32BA66)", 0.0, 50.0, kUnknown, kUnknown, 0.0, 2000.0, 1.0,
        "Removes procedural grass inside a sphere that follows the player (cull sphere handle 0). Larger = less grass.",
        "Uses cull-sphere slot 0; parameter is the native's 'scale'. Negative radii have no meaning for a sphere "
        "and are not offered. Restored with PROCGRASS_DISABLE_CULLSPHERE(0).", 323, true));
    v.push_back(makeFloat(
        "ptfx_bullet_impact_lod", "Bullet-impact particle LOD range", C::ParticlesDetail, M::Persistent,
        "SET_PARTICLE_FX_BULLET_IMPACT_LODRANGE_SCALE (0xBB90E12CAC1DAB25)", 1.0, 0.25, kUnknown, kUnknown, -1.0, 10.0,
        0.01, "Scales the distance at which bullet-impact particles are spawned/drawn.",
        "Default assumed 1.0 (scale); restored by setting 1.0. Negative values passed through (experimental).", 323, true));
    v.push_back(makeFloat(
        "ptfx_foot_lod", "Footstep particle LOD range", C::ParticlesDetail, M::Persistent,
        "SET_PARTICLE_FX_FOOT_LODRANGE_SCALE (0x949F397A288B28B3)", 1.0, 0.25, kUnknown, kUnknown, -1.0, 10.0, 0.01,
        "Scales the distance for footstep dust/splash particles.",
        "Default assumed 1.0; restored by setting 1.0.", 323, true));
    v.push_back(makeFloat(
        "ptfx_bang_scrape_lod", "Collision particle LOD range", C::ParticlesDetail, M::Persistent,
        "SET_PARTICLE_FX_BANG_SCRAPE_LODRANGE_SCALE (0x54E22EA2C1956A8D)", 1.0, 0.25, kUnknown, kUnknown, -1.0, 10.0, 0.01,
        "Scales the distance for collision bang/scrape sparks.", "Default assumed 1.0; restored by setting 1.0.", 323,
        true));
    v.push_back(makeFloat(
        "ptfx_slipstream_lod", "Slipstream particle LOD range", C::ParticlesDetail, M::Persistent,
        "SET_PARTICLE_FX_SLIPSTREAM_LODRANGE_SCALE (0x2B40A97646381508)", 1.0, 0.25, kUnknown, kUnknown, -1.0, 10.0, 0.01,
        "Scales the distance for slipstream particles.", "Default assumed 1.0; restored by setting 1.0.", 1011, true));
    v.push_back(makeBool(
        "disable_in_water_ptfx", "Disable in-water particles", C::ParticlesDetail, M::Persistent,
        "DISABLE_IN_WATER_PTFX (0xCFD16F0DB5A3535C)", 0, 1, "Disables particle effects spawned in water.",
        "Restored with DISABLE_IN_WATER_PTFX(false).", 2060));
    v.push_back(makeFloat(
        "remove_ptfx_radius", "Remove particles within radius", C::ParticlesDetail, M::PerFrame,
        "REMOVE_PARTICLE_FX_IN_RANGE (0xDD19FA1C6D657305)", 0.0, 30.0, kUnknown, kUnknown, 0.0, 5000.0, 1.0,
        "Every frame removes particle effects within this radius of the player (smoke, fire FX, sparks...).",
        "Destructive for the current effects (they are not restored, new ones keep being removed). Visual only. "
        "Negative radii are meaningless and not offered.", 323, true));

    // ---------------- World objects ----------------
    const char* hideNote =
        "Uses CREATE_MODEL_HIDE over the whole map plus SET_ENTITY_VISIBLE on matching objects already spawned "
        "(non-mission objects only). Model names come from the GTA V object-name dump (DurtyFree/gta-v-data-dumps). "
        "Map entities that the engine does not treat as objects may not be affected. Turning the override off "
        "calls REMOVE_MODEL_HIDE and makes the hidden objects visible again.";
    v.push_back(makeBool(
        "hide_all_objects", "Hide ALL movable objects", C::WorldObjects, M::Persistent,
        "worldGetAllObjects (ScriptHookV) + SET_ENTITY_VISIBLE (0xEA1C610A04DB6BBB)", 0, 1,
        "Stops rendering every object in the game's object pool - any model, including props added by map mods: "
        "lamp posts, fences, bins, barriers, benches, signs, cones, crates, doors... Re-checked every 0.5 s so newly "
        "streamed objects are hidden too.",
        "Hidden objects still have collision. Mission objects and objects held by peds (weapons, phones) are left "
        "alone. Static map geometry (buildings, terrain, non-movable map-mod models) is not in the object pool - "
        "use 'Hide custom models' for those. Turning it off makes the objects visible again."));
    v.push_back(makeBool(
        "remove_hidden_collision", "Also remove collision (= remove objects)", C::WorldObjects, M::Persistent,
        "SET_ENTITY_COLLISION + FREEZE_ENTITY_POSITION (0x1A9205C1B9EE827F, 0x428CA6DBD1094446)", 0, 1,
        "Every movable object hidden by the controls in this category also loses its collision, so you drive and "
        "walk straight through it - the object is effectively removed. Objects are frozen in place so they do not "
        "fall through the world.",
        "Objects are not deleted (deleted map objects respawn when the area reloads); turning this off restores "
        "collision and unfreezes them. Static map geometry hidden by model (CREATE_MODEL_HIDE) is not in the "
        "object pool, so its collision cannot be changed."));
    v.push_back(makeFloat(
        "object_render_distance", "Movable object render distance (m)", C::WorldObjects, M::Persistent,
        "SET_ENTITY_LOD_DIST / GET_ENTITY_LOD_DIST (0x5927F96A78577363, 0x4159C2762B5791D6)", kUnknown, 30.0, kUnknown,
        kUnknown, 0.0, 2000.0, 1.0,
        "Objects in the object pool (including map-mod props) are only drawn within this distance of the camera. "
        "0 = not drawn at all.",
        "Uses the per-entity LOD distance (stored by the engine as 0-65535 m); negative distances are meaningless "
        "and not offered. Each object's original distance is restored when the override is turned off."));
    v.push_back(makeBool(
        "hide_custom_models", "Hide custom models (settings.json)", C::WorldObjects, M::Persistent,
        "CREATE_MODEL_HIDE / REMOVE_MODEL_HIDE + SET_ENTITY_VISIBLE", 0, 1,
        "Hides the models listed in GfxLimiter\\settings.json -> options.custom_hidden_models (model names such as "
        "\"prop_bench_01a\" or hashes such as \"0x1A2B3C4D\"). Use this for map-mod objects you know the names of, "
        "including static ones that are not in the object pool.",
        "Edit the list in settings.json and restart the game (or reload scripts) to pick up changes."));
    v.push_back(makeBool("hide_trees", "Hide trees & palms", C::WorldObjects, M::Persistent,
                         "CREATE_MODEL_HIDE / REMOVE_MODEL_HIDE (0x8A97BCA30A0CE478, 0xD9E3006FB3CBD765)", 0, 1,
                         "Stops rendering tree props (prop_tree_*, palms, cedars, joshua trees...).", hideNote));
    v.push_back(makeBool("hide_bushes", "Hide bushes, cacti & crops", C::WorldObjects, M::Persistent,
                         "CREATE_MODEL_HIDE / REMOVE_MODEL_HIDE", 0, 1,
                         "Stops rendering bush, cactus and crop/grass-clump props.", hideNote));
    v.push_back(makeBool("hide_poles", "Hide street lights, poles & pylons", C::WorldObjects, M::Persistent,
                         "CREATE_MODEL_HIDE / REMOVE_MODEL_HIDE", 0, 1,
                         "Stops rendering street lights, telegraph/power poles and pylons.", hideNote));
    v.push_back(makeBool("hide_traffic_props", "Hide traffic lights & rails", C::WorldObjects, M::Persistent,
                         "CREATE_MODEL_HIDE / REMOVE_MODEL_HIDE", 0, 1,
                         "Stops rendering traffic lights, traffic rails and dividers. AI traffic logic is unaffected.",
                         hideNote));
    v.push_back(makeBool("hide_elec_boxes", "Hide electrical boxes", C::WorldObjects, M::Persistent,
                         "CREATE_MODEL_HIDE / REMOVE_MODEL_HIDE", 0, 1, "Stops rendering roadside electrical boxes.",
                         hideNote));

    // ---------------- Population & density ----------------
    const char* densNote =
        "Per-frame multiplier; the game itself uses 0.0-1.0. Values below 0 are passed through unmodified - expected "
        "to behave like 0 (no spawns) but engine handling is unverified.";
    v.push_back(makeFloat("ped_density", "Ped density", C::Population, M::PerFrame,
                          "SET_PED_DENSITY_MULTIPLIER_THIS_FRAME (0x95E3D6257B166CF2)", 1.0, 0.3, 0.0, 1.0, -1.0, 10.0,
                          0.01, "Ambient pedestrian density multiplier.", densNote));
    v.push_back(makeFloat("scenario_ped_density", "Scenario ped density", C::Population, M::PerFrame,
                          "SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME (0x7A556143A1C03898)", 1.0, 0.3, 0.0, 1.0,
                          -1.0, 10.0, 0.01, "Density of scenario peds (sitting, working, idling). Applied to both "
                          "native parameters.", densNote));
    v.push_back(makeFloat("vehicle_density", "Vehicle density", C::Population, M::PerFrame,
                          "SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME (0x245A6883D966D537)", 1.0, 0.3, 0.0, 1.0, -1.0,
                          10.0, 0.01, "Traffic density multiplier (0 = no vehicles on streets).", densNote));
    v.push_back(makeFloat("random_vehicle_density", "Random vehicle density", C::Population, M::PerFrame,
                          "SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME (0xB3B3359379FE77D3)", 1.0, 0.3, 0.0, 1.0,
                          -1.0, 10.0, 0.01, "Randomly generated vehicle density multiplier.", densNote));
    v.push_back(makeFloat("parked_vehicle_density", "Parked vehicle density", C::Population, M::PerFrame,
                          "SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME (0xEAE6DCC7EEE3DB1D)", 1.0, 0.3, 0.0, 1.0,
                          -1.0, 10.0, 0.01, "Parked vehicle density multiplier.", densNote));
    v.push_back(makeFloat("ambient_ped_range", "Ambient ped spawn range", C::Population, M::PerFrame,
                          "SET_AMBIENT_PED_RANGE_MULTIPLIER_THIS_FRAME (0x0B919E1FB47CC4E0)", 1.0, 0.5, kUnknown,
                          kUnknown, -1.0, 10.0, 0.01, "Multiplier for the radius in which ambient peds are spawned.",
                          "Default assumed 1.0 (per-frame; stops when off). Negative values experimental.", 323, true));
    v.push_back(makeFloat("ambient_vehicle_range", "Ambient vehicle spawn range", C::Population, M::PerFrame,
                          "SET_AMBIENT_VEHICLE_RANGE_MULTIPLIER_THIS_FRAME (0x90B6DA738A9A25DA)", 1.0, 0.5, kUnknown,
                          kUnknown, -1.0, 10.0, 0.01, "Multiplier for the radius in which ambient vehicles are spawned.",
                          "Default assumed 1.0 (per-frame; stops when off). Negative values experimental.", 323, true));
    return v;
}

// Key names and menu ranges as used by GTA V Legacy's settings.xml (version 27
// files). Ranges are community-documented, not engine-verified; the label in
// the UI says so. Engine behaviour for values outside them is unverified.
const XmlKeyInfo kXmlKeys[] = {
    {"TextureQuality", "Texture quality", Category::Textures, ValueType::Int, 0, 2, 0, 2,
     "0 = Normal, 1 = High, 2 = Very High. Values < 0 would index outside the engine's quality tables; widen the "
     "limit only at your own risk."},
    {"ShaderQuality", "Shader quality", Category::Textures, ValueType::Int, 0, 2, 0, 2, "0 = Normal .. 2 = Very High."},
    {"AnisotropicFiltering", "Anisotropic filtering", Category::Textures, ValueType::Int, 0, 16, 0, 16,
     "0 = off, otherwise 2/4/8/16x."},
    {"ShadowQuality", "Shadow quality", Category::Shadows, ValueType::Int, 0, 3, 0, 3, "Shadow map quality."},
    {"Shadow_SoftShadows", "Soft shadows", Category::Shadows, ValueType::Int, 0, 5, 0, 5,
     "Sharp, Softer, Softest, AMD CHS, NVIDIA PCSS."},
    {"Shadow_Distance", "Shadow distance", Category::Shadows, ValueType::Float, 1, 2, -1, 10,
     "Advanced-graphics 'Extended shadows distance' multiplier."},
    {"Shadow_SplitZStart", "Shadow split Z start", Category::Shadows, ValueType::Float, kUnknown, kUnknown, -1, 10,
     "Hidden setting (not in the menu): start of cascade split."},
    {"Shadow_SplitZEnd", "Shadow split Z end", Category::Shadows, ValueType::Float, kUnknown, kUnknown, -1, 10,
     "Hidden setting (not in the menu): end of cascade split."},
    {"Shadow_aircraftExpWeight", "Aircraft shadow exp weight", Category::Shadows, ValueType::Float, kUnknown, kUnknown,
     -1, 10, "Hidden setting: cascade weighting while flying."},
    {"Shadow_LongShadows", "Long shadows", Category::Shadows, ValueType::Bool, 0, 1, 0, 1, "Dawn/dusk long shadows."},
    {"UltraShadows_Enabled", "High resolution shadows", Category::Shadows, ValueType::Bool, 0, 1, 0, 1, ""},
    {"Shadow_ParticleShadows", "Particle shadows", Category::Shadows, ValueType::Bool, 0, 1, 0, 1, ""},
    {"Shadow_DisableScreenSizeCheck", "Disable shadow screen-size check", Category::Shadows, ValueType::Bool, 0, 1, 0, 1,
     "Hidden setting."},
    {"ReflectionQuality", "Reflection quality", Category::Reflections, ValueType::Int, 0, 3, 0, 3, ""},
    {"ReflectionMSAA", "Reflection MSAA", Category::Reflections, ValueType::Int, 0, 8, 0, 8, ""},
    {"Reflection_MipBlur", "Reflection mip blur", Category::Reflections, ValueType::Bool, 0, 1, 0, 1, ""},
    {"WaterQuality", "Water quality", Category::Water, ValueType::Int, 0, 2, 0, 2, ""},
    {"ParticleQuality", "Particle quality", Category::ParticlesDetail, ValueType::Int, 0, 2, 0, 2, ""},
    {"GrassQuality", "Grass quality", Category::ParticlesDetail, ValueType::Int, 0, 3, 0, 3, ""},
    {"Tessellation", "Tessellation", Category::ParticlesDetail, ValueType::Int, 0, 3, 0, 3, "0 = off."},
    {"SSAO", "Ambient occlusion", Category::Lighting, ValueType::Int, 0, 2, 0, 2, "0 = off."},
    {"Lighting_FogVolumes", "Fog volumes", Category::Lighting, ValueType::Bool, 0, 1, 0, 1, "Hidden setting."},
    {"MSAA", "MSAA", Category::AntiAliasing, ValueType::Int, 0, 8, 0, 8, "0 = off."},
    {"MSAAFragments", "MSAA fragments", Category::AntiAliasing, ValueType::Int, 0, 8, 0, 8, ""},
    {"MSAAQuality", "MSAA quality", Category::AntiAliasing, ValueType::Int, 0, 8, 0, 8, ""},
    {"FXAA_Enabled", "FXAA", Category::AntiAliasing, ValueType::Bool, 0, 1, 0, 1, ""},
    {"TXAA_Enabled", "TXAA", Category::AntiAliasing, ValueType::Bool, 0, 1, 0, 1, ""},
    {"Shader_SSA", "Shader SSA", Category::AntiAliasing, ValueType::Bool, 0, 1, 0, 1, "Hidden setting."},
    {"SamplingMode", "Frame scaling mode", Category::AntiAliasing, ValueType::Int, 0, 10, 0, 10,
     "Render-resolution scaling index (lower = lower internal resolution)."},
    {"PostFX", "Post FX quality", Category::PostProcessing, ValueType::Int, 0, 3, 0, 3, ""},
    {"DoF", "Depth of field", Category::PostProcessing, ValueType::Bool, 0, 1, 0, 1, ""},
    {"MotionBlurStrength", "Motion blur strength", Category::PostProcessing, ValueType::Float, 0, 1, -1, 5, ""},
    {"LodScale", "LOD scale", Category::DistanceLod, ValueType::Float, 0, 1, -1, 10,
     "Menu 'Distance Scaling' slider (community mapping). Community low-end configs use negative values here; "
     "engine effect unverified."},
    {"MaxLodScale", "Extended distance scaling", Category::DistanceLod, ValueType::Float, 0, 1, -1, 10,
     "Advanced-graphics 'Extended Distance Scaling' slider (community mapping)."},
    {"PedLodBias", "Ped LOD bias", Category::DistanceLod, ValueType::Float, 0, 1, -1, 10, ""},
    {"VehicleLodBias", "Vehicle LOD bias", Category::DistanceLod, ValueType::Float, 0, 1, -1, 10, ""},
    {"HdStreamingInFlight", "High detail streaming while flying", Category::DistanceLod, ValueType::Bool, 0, 1, 0, 1, ""},
    {"CityDensity", "Population density", Category::Population, ValueType::Float, 0, 1, -1, 10, ""},
    {"PedVarietyMultiplier", "Population variety (peds)", Category::Population, ValueType::Float, 0, 1, -1, 10, ""},
    {"VehicleVarietyMultiplier", "Population variety (vehicles)", Category::Population, ValueType::Float, 0, 1, -1, 10,
     ""},
    {"DX_Version", "DirectX version", Category::Advanced, ValueType::Int, 0, 2, 0, 2,
     "0 = DX10, 1 = DX10.1, 2 = DX11. This mod's UI requires DX11-class rendering."},
};

}  // namespace

const std::vector<SettingDef>& runtimeSettingDefs() {
    static const std::vector<SettingDef> defs = buildRuntimeDefs();
    return defs;
}

const char* runtimeEquivalentFor(const std::string& key) {
    static const struct { const char* key; const char* id; } map[] = {
        {"MotionBlurStrength", "cam_motion_blur_max"},
        {"Shadow_Distance", "shadow_cascade_bounds_scale"},
        {"ShadowQuality", "shadow_sample_type"},
        {"Shadow_SoftShadows", "shadow_sample_type"},
        {"LodScale", "lod_scale"},
        {"MaxLodScale", "lod_scale"},
        {"CityDensity", "ped_density"},
        {"GrassQuality", "grass_cull_radius"},
        {"ParticleQuality", "ptfx_bullet_impact_lod"},
    };
    for (const auto& m : map)
        if (key == m.key) return m.id;
    return nullptr;
}

const XmlKeyInfo* findXmlKeyInfo(const std::string& key) {
    for (const auto& k : kXmlKeys) {
        if (key == k.key) return &k;
    }
    return nullptr;
}

}  // namespace gfxl
