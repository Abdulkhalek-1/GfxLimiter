// Offline tests for the platform-independent core (no game required).
// Usage: gfxl_tests <path-to-tests/data>

#include "config/config_manager.hpp"
#include "graphics/graphics_manager.hpp"
#include "graphics/model_groups.hpp"
#include "graphics/settings_catalog.hpp"
#include "graphics/settings_xml.hpp"
#include "profiles/profile_manager.hpp"
#include "utils/logger.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace gfxl;
namespace fs = std::filesystem;

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                                \
    do {                                                                           \
        ++g_checks;                                                                \
        if (!(cond)) {                                                             \
            ++g_failures;                                                          \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
        }                                                                          \
    } while (0)

static std::string readAll(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

static fs::path g_data;
static fs::path g_tmp;

static void testCatalog() {
    std::puts("[catalog]");
    const auto& defs = runtimeSettingDefs();
    CHECK(!defs.empty());
    std::set<std::string> ids;
    for (const auto& d : defs) {
        CHECK(ids.insert(d.id).second);  // unique ids
        CHECK(d.limitMin <= d.limitMax);
        CHECK(d.mode != ApplyMode::NextLaunch);  // runtime table only
        CHECK(!d.native.empty());
        CHECK(validateValue(d, {d.limitMin, d.limitMax}, d.initialValue).ok);
        if (d.type == ValueType::Choice) CHECK(!d.choices.empty());
        if (isKnown(d.gameDefault)) CHECK(validateValue(d, {d.limitMin, d.limitMax}, d.gameDefault).ok);
    }
    CHECK(findXmlKeyInfo("LodScale") != nullptr);
    CHECK(runtimeEquivalentFor("MotionBlurStrength") != nullptr);
    CHECK(runtimeEquivalentFor("Shadow_Distance") != nullptr);
    for (const char* k : {"MotionBlurStrength", "Shadow_Distance", "ShadowQuality", "LodScale", "GrassQuality"}) {
        const char* id = runtimeEquivalentFor(k);
        bool found = false;
        for (const auto& d : defs) found |= id && d.id == id;
        CHECK(found);
    }
    // Model hashing (GET_HASH_KEY / joaat): "adder" is the well-known 0xB779A091.
    CHECK(joaat("adder") == 0xB779A091u);
    CHECK(joaat("ADDER") == 0xB779A091u);
    CHECK(modelGroups().size() == 5);
    for (const auto& g : modelGroups()) {
        CHECK(!g.hashes.empty() && g.hashes.size() == g.names.size());
        bool hasSetting = false;
        for (const auto& d : defs) hasSetting |= d.id == g.settingId && d.category == Category::WorldObjects;
        CHECK(hasSetting);
    }
    CHECK(findModelGroup("hide_trees") && findModelGroup("hide_trees")->names.size() > 50);
    uint32_t mh = 0;
    CHECK(parseModelSpec("adder", &mh) && mh == 0xB779A091u);
    CHECK(parseModelSpec("  0xB779A091 ", &mh) && mh == 0xB779A091u);
    CHECK(parseModelSpec("0x1a2b", &mh) && mh == 0x1A2Bu);
    CHECK(!parseModelSpec("", &mh));
    CHECK(!parseModelSpec("0x123456789", &mh));  // > 32 bits
    CHECK(!parseModelSpec("0xZZ", &mh));
    CHECK(!parseModelSpec("bad name!", &mh));
    for (const char* id : {"hide_all_objects", "remove_hidden_collision", "object_render_distance", "hide_custom_models"}) {
        bool found = false;
        for (const auto& d : defs) found |= d.id == id && d.category == Category::WorldObjects;
        CHECK(found);
    }
    CHECK(findXmlKeyInfo("NotAKey") == nullptr);
}

static void testValidation() {
    std::puts("[validation]");
    SettingDef f;
    f.type = ValueType::Float;
    CHECK(validateValue(f, {-2, 2}, -1.5).ok);          // negative accepted when inside limits
    auto r = validateValue(f, {-2, 2}, -3.0);
    CHECK(!r.ok && r.value == -3.0);                     // rejected, NOT clamped
    CHECK(!validateValue(f, {-2, 2}, std::nan("")).ok);
    SettingDef i;
    i.type = ValueType::Int;
    CHECK(!validateValue(i, {0, 3}, 1.5).ok);
    CHECK(validateValue(i, {-3, 3}, -2).ok);
    SettingDef b;
    b.type = ValueType::Bool;
    CHECK(validateValue(b, {0, 1}, 1).ok);
    CHECK(!validateValue(b, {0, 1}, 0.5).ok);
    SettingDef c;
    c.type = ValueType::Choice;
    c.choices = {"a", "b"};
    CHECK(validateValue(c, {0, 1}, 1).ok);
    CHECK(!validateValue(c, {0, 1}, 2).ok);
}

static void testManager() {
    std::puts("[graphics manager]");
    GraphicsManager gm;
    // LOD scale: in-game testing showed negatives act like positives -> floor is 0.
    const int lodScale = gm.indexOf("lod_scale");
    CHECK(lodScale >= 0);
    CHECK(!gm.setStagedValue(lodScale, -0.5).ok);
    CHECK(gm.setStagedValue(lodScale, 0.0).ok);

    // Negative-value handling on a parameter that still allows negatives.
    const int lod = gm.indexOf("deep_ocean_scaler");
    CHECK(lod >= 0);
    gm.setAutoApply(false);
    const auto gen0 = gm.activeGeneration();

    CHECK(gm.setStagedValue(lod, -0.75).ok);  // below minimum and negative
    gm.setStagedOverride(lod, true);
    auto s = gm.snapshot();
    CHECK(s.pendingRuntime);
    CHECK(s.staged[lod].value == -0.75);
    CHECK(!s.active[lod].overrideEnabled);
    CHECK(gm.activeGeneration() == gen0);

    gm.applyRuntime();
    s = gm.snapshot();
    CHECK(!s.pendingRuntime);
    CHECK(s.active[lod].overrideEnabled && s.active[lod].value == -0.75);
    CHECK(gm.activeGeneration() > gen0);

    // Out of limits: rejected, previous value kept.
    auto r = gm.setStagedValue(lod, -1000.0);
    CHECK(!r.ok);
    CHECK(gm.snapshot().staged[lod].value == -0.75);
    // Widen limits deliberately -> accepted.
    std::string err;
    CHECK(gm.setLimits(lod, {-2000, 200}, &err));
    CHECK(gm.setStagedValue(lod, -1000.0).ok);
    CHECK(!gm.setLimits(lod, {5, 1}, &err));  // min > max refused

    gm.revertRuntime();
    CHECK(gm.snapshot().staged[lod].value == -0.75);

    // Auto-apply commits immediately.
    gm.setAutoApply(true);
    const auto gen1 = gm.activeGeneration();
    CHECK(gm.setStagedValue(lod, 0.25).ok);
    CHECK(gm.snapshot().active[lod].value == 0.25);
    CHECK(gm.activeGeneration() > gen1);

    // Reset category restores defaults & limits.
    gm.resetCategory(Category::Water);
    s = gm.snapshot();
    CHECK(!s.staged[lod].overrideEnabled);
    CHECK(s.limits[lod].min == gm.defs()[lod].limitMin);

    // Bool limits cannot be edited.
    const int dc = gm.indexOf("distant_cars_disabled");
    CHECK(!gm.setLimits(dc, {-1, 5}, &err));

    // Mod disable bumps generation (controller must restore).
    const auto gen2 = gm.activeGeneration();
    gm.setModEnabled(false);
    CHECK(gm.activeGeneration() > gen2);
}

static void testSettingsXml() {
    std::puts("[settings.xml]");
    const fs::path src = g_data / "settings_legacy_sample.xml";
    const std::string original = readAll(src);
    SettingsXml x;
    std::string err;
    CHECK(x.loadFromFile(src, &err));
    CHECK(x.entries().size() == 42);
    CHECK(x.find("LodScale") && x.find("LodScale")->type == ValueType::Float);
    CHECK(x.find("TextureQuality") && x.find("TextureQuality")->type == ValueType::Int);
    CHECK(x.find("DoF") && x.find("DoF")->type == ValueType::Bool);
    CHECK(x.find("ScreenWidth") == nullptr);  // outside <graphics>: never touched

    // Unchanged document round-trips byte-for-byte.
    CHECK(x.toString() == original);

    CHECK(x.setValue("LodScale", -0.1, ValueType::Float));
    CHECK(x.setValue("DoF", 1, ValueType::Bool));
    CHECK(!x.setValue("DoesNotExist", 1, ValueType::Int));  // keys are never created
    const std::string out = x.toString();
    CHECK(out.find("<LodScale value=\"-0.100000\" />") != std::string::npos);
    CHECK(out.find("<DoF value=\"true\" />") != std::string::npos);
    CHECK(out.find("<SomeFutureKey value=\"7\" />") != std::string::npos);  // unknown key preserved
    CHECK(out.find("<VideoCardDescription>Synthetic test file</VideoCardDescription>") != std::string::npos);
    CHECK(out.size() == original.size());  // "-0.100000" vs "1.000000" (+1), "true" vs "false" (-1)

    // Re-parse after edit: spans were shifted correctly.
    SettingsXml y;
    CHECK(y.loadFromString(out));
    CHECK(y.find("PedLodBias") && y.find("PedLodBias")->rawValue == "0.200000");
    CHECK(y.find("MotionBlurStrength") && y.find("MotionBlurStrength")->rawValue == "0.000000");

    // Save: backup created once and not overwritten.
    const fs::path dst = g_tmp / "settings.xml";
    fs::copy_file(src, dst, fs::copy_options::overwrite_existing);
    CHECK(x.saveToFile(dst, &err));
    CHECK(readAll(SettingsXml::backupPathFor(dst)) == original);
    CHECK(readAll(dst) == out);
    CHECK(x.setValue("LodScale", 0.5, ValueType::Float));
    CHECK(x.saveToFile(dst, &err));
    CHECK(readAll(SettingsXml::backupPathFor(dst)) == original);

    CHECK(!x.loadFromString("<Settings><video/></Settings>"));

    // Manager integration: default int limits block negative quality levels unless widened.
    GraphicsManager gm;
    SettingsXml doc;
    CHECK(doc.loadFromFile(src, &err));
    fs::copy_file(src, dst, fs::copy_options::overwrite_existing);
    fs::remove(SettingsXml::backupPathFor(dst));
    gm.setXmlDocument(doc, dst, "");
    CHECK(!gm.setXmlStagedValue("TextureQuality", -1).ok);
    CHECK(gm.setXmlLimits("TextureQuality", {-1, 2}, &err));
    CHECK(gm.setXmlStagedValue("TextureQuality", -1).ok);
    CHECK(gm.setXmlStagedValue("LodScale", -0.5).ok);
    CHECK(gm.setXmlStagedValue("SomeFutureKey", 3).ok);
    CHECK(!gm.setXmlStagedValue("ScreenWidth", 800).ok);
    CHECK(gm.snapshot().xmlDirty);
    CHECK(gm.writeXml(&err));
    CHECK(!gm.snapshot().xmlDirty);
    SettingsXml z;
    CHECK(z.loadFromFile(dst, &err));
    CHECK(z.find("TextureQuality")->rawValue == "-1");
    CHECK(z.find("LodScale")->rawValue == "-0.500000");
    CHECK(z.find("SomeFutureKey")->rawValue == "3");
    CHECK(readAll(SettingsXml::backupPathFor(dst)) == original);
}

static void testConfigAndProfiles() {
    std::puts("[config + profiles]");
    const fs::path cfgFile = g_tmp / "cfg" / "settings.json";
    fs::create_directories(cfgFile.parent_path());
    {
        std::ofstream o(cfgFile);
        o << R"({
  // comments are tolerated
  "version": 1,
  "my_unknown_field": {"keep": [1, 2, 3]},
  "options": {"toggle_key": 120, "next_profile_key": 121, "auto_apply": false, "future_option": "x"},
  "state": {
    "settings": {
      "lod_scale": {"override": true, "value": -0.5},
      "ped_density": {"override": true, "value": -50.0},
      "shadow_sample_type": {"override": true, "choice": "CSM_ST_LINEAR"},
      "not_a_setting": {"override": true, "value": 1}
    },
    "limits": {"lod_scale": {"min": -1, "max": 3}}
  }
})";
    }
    ConfigManager cfg(cfgFile);
    std::string err;
    CHECK(cfg.loadOptions(&err));
    CHECK(cfg.app().toggleKey == 120);
    CHECK(cfg.app().nextProfileKey == 121);
    GraphicsManager gm;
    std::vector<std::string> warnings;
    cfg.loadState(gm, &warnings);
    const int lod = gm.indexOf("lod_scale");
    const int ped = gm.indexOf("ped_density");
    const int sst = gm.indexOf("shadow_sample_type");
    auto s = gm.snapshot();
    CHECK(!s.autoApply);
    CHECK(s.active[lod].overrideEnabled && s.active[lod].value == -0.5);
    CHECK(s.limits[lod].max == 3);
    CHECK(!s.active[ped].overrideEnabled);  // -50 outside limits -> rejected with warning
    CHECK(s.active[sst].value == 1);
    CHECK(warnings.size() == 2);            // ped_density + not_a_setting

    CHECK(cfg.save(gm, &err));
    json saved;
    CHECK(readJsonFile(cfgFile, &saved, &err));
    CHECK(saved["my_unknown_field"]["keep"].size() == 3);
    CHECK(saved["options"]["future_option"] == "x");
    CHECK(saved["options"]["toggle_key"] == 120);
    CHECK(saved["options"]["next_profile_key"] == 121);
    CHECK(saved["state"]["settings"].contains("not_a_setting"));  // unknown entries preserved
    CHECK(saved["state"]["settings"]["lod_scale"]["value"] == -0.5);

    ProfileManager pm(g_tmp / "cfg" / "profiles");
    CHECK(!pm.save("../evil", gm, &err));
    CHECK(ProfileManager::isValidName("Night Drive"));
    CHECK(!ProfileManager::isValidName(" lead"));
    CHECK(!ProfileManager::isValidName("trail "));
    CHECK(!ProfileManager::isValidName("a/b"));
    CHECK(pm.next("anything").empty());  // no profiles yet
    CHECK(pm.save("test_profile", gm, &err));
    CHECK(pm.list().size() == 1 && pm.list()[0] == "test_profile");

    GraphicsManager gm2;
    warnings.clear();
    CHECK(pm.load("test_profile", gm2, &warnings, &err));
    auto s2 = gm2.snapshot();
    CHECK(s2.active[lod].overrideEnabled && s2.active[lod].value == -0.5);  // auto-apply default on
    CHECK(s2.limits[lod].min == -1 && s2.limits[lod].max == 3);

    // Rename keeps the content, refuses to overwrite, rewrites "name".
    CHECK(pm.save("other", gm, &err));
    CHECK(!pm.rename("test_profile", "other", &err));
    CHECK(!pm.rename("missing", "x", &err));
    CHECK(!pm.rename("test_profile", "bad/name", &err));
    CHECK(pm.rename("test_profile", "Night Drive", &err));
    CHECK(pm.list() == (std::vector<std::string>{"Night Drive", "other"}));
    json renamed;
    CHECK(readJsonFile(pm.pathFor("Night Drive"), &renamed, &err));
    CHECK(renamed["name"] == "Night Drive");
    CHECK(renamed["settings"]["lod_scale"]["value"] == -0.5);

    // next() cycles in list order and wraps; unknown current -> first.
    CHECK(pm.next("Night Drive") == "other");
    CHECK(pm.next("other") == "Night Drive");
    CHECK(pm.next("") == "Night Drive");
    CHECK(pm.remove("other", &err));
    CHECK(pm.next("Night Drive") == "Night Drive");  // single profile
    CHECK(pm.remove("Night Drive", &err));
    CHECK(pm.list().empty());

    // Shipped example profiles must load without warnings.
    const fs::path shipped = g_data / ".." / ".." / "dist" / "GfxLimiter" / "profiles";
    ProfileManager ship(shipped);
    const auto names = ship.list();
    CHECK(names.size() >= 3);
    for (const auto& n : names) {
        GraphicsManager g;
        std::vector<std::string> w;
        CHECK(ship.load(n, g, &w, &err));
        if (!w.empty()) std::printf("  profile %s warnings: %s\n", n.c_str(), w[0].c_str());
        CHECK(w.empty());
    }
    ConfigManager shippedCfg(g_data / ".." / ".." / "dist" / "GfxLimiter" / "settings.json");
    CHECK(shippedCfg.loadOptions(&err));
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::puts("usage: gfxl_tests <tests/data dir>");
        return 2;
    }
    g_data = argv[1];
    g_tmp = fs::temp_directory_path() / "gfxl_tests";
    fs::remove_all(g_tmp);
    fs::create_directories(g_tmp);
    Logger::instance().open(g_tmp / "test.log");

    testCatalog();
    testValidation();
    testManager();
    testSettingsXml();
    testConfigAndProfiles();

    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
