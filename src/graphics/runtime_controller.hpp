#pragma once

#include "graphics/graphics_manager.hpp"
#include "mod/game_info.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace gfxl {

// Applies the active state to the running engine through natives. Must only
// be used from the ScriptHookV script thread.
class RuntimeController {
public:
    RuntimeController(GraphicsManager& gm, const GameInfo& game);

    // Called once per game frame.
    void tick(bool menuOpen);
    // Restores every persistent override that is currently applied.
    void restoreAll();
    // Model hashes for the "hide_custom_models" group (from settings.json).
    void setCustomModels(std::vector<uint32_t> hashes);

    static constexpr const char* kCustomGroupId = "hide_custom_models";

    static constexpr uint64_t kReassertMs = 1000;  // persistent overrides are re-applied this often
    static constexpr uint64_t kPublishMs = 100;    // status published to the UI this often
    static constexpr uint64_t kSweepMs = 500;      // object-pool sweep interval for hidden models
    static constexpr int kPoolScan = 32768;        // max object handles read per sweep (map mods enlarge the pool)
    static constexpr size_t kMaxTracked = 32768;   // max objects tracked

private:
    struct Applier {
        std::function<void(double)> apply;
        std::function<void()> restore;                  // persistent: restore engine default
        std::function<std::optional<double>()> readback;
        bool needsPlayerPos = false;
        bool resetsCascadeShadows = false;              // restore() resets all cascade-shadow overrides
        bool reassert = true;                           // persistent: re-apply every kReassertMs
    };
    void buildAppliers();
    void restoreOne(size_t i, const char* reason);
    void setGroupHidden(const std::string& id, bool hidden);
    void setHideAllObjects(bool hide);
    void setRemoveCollision(bool remove);
    void setObjectLodDistance(int meters);  // < 0 = restore
    bool objectFeaturesActive() const;
    const std::vector<uint32_t>* hashesFor(const std::string& id) const;
    void sweepObjectPool();

    struct TrackedObject {
        uint32_t model = 0;
        bool excluded = false;   // mission entity or held by a ped: never touched
        bool hiddenByUs = false;
        bool collisionRemovedByUs = false;  // collision off + frozen by us
        bool collisionWasDisabled = false;  // collision state before we touched it
        int lodApplied = -1;     // LOD distance we set (-1 = untouched)
        int originalLod = 0;
        uint64_t seen = 0;       // sweep id when last present in the pool
    };

    GraphicsManager& gm_;
    GameInfo game_;
    std::vector<Applier> appliers_;
    std::vector<bool> supported_;
    std::vector<bool> engaged_;           // override currently applied to the engine
    std::vector<double> lastValue_;
    std::vector<uint64_t> lastAssert_;
    std::vector<SettingRuntime> runtime_;
    std::vector<SettingState> active_;
    uint64_t lastPublish_ = 0;
    bool loggedBlockReason_ = false;
    std::string lastBlockReason_;
    float px_ = 0, py_ = 0, pz_ = 0;
    bool havePlayer_ = false;

    // Object hiding
    std::unordered_map<std::string, bool> groupHidden_;
    std::unordered_set<uint32_t> hiddenHashes_;         // union of hidden groups
    std::vector<uint32_t> customHashes_;
    std::unordered_map<int, TrackedObject> tracked_;   // object handle -> what we changed
    std::vector<int> pool_;
    uint64_t lastSweep_ = 0;
    uint64_t sweepId_ = 0;
    bool hideAll_ = false;
    bool removeCollision_ = false;
    int objectLod_ = -1;
    bool objectsModified_ = false;
};

}  // namespace gfxl
