#include "ui/menu.hpp"

#include "mod/mod.hpp"
#include "ui/theme.hpp"
#include "ui/ui_manager.hpp"
#include "utils/logger.hpp"

#include <imgui.h>

#include <cfloat>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace gfxl {

namespace {

// Purely presentational state (render thread only).
struct MenuState {
    int category = static_cast<int>(Category::DistanceLod);
    bool optionsPage = false;
    std::string message;
    bool messageIsError = false;
    std::map<std::string, std::string> rowErrors;  // id -> validation error
    std::vector<std::string> profileNames;
    int profileIndex = -1;
    char newProfile[49] = {};
    char renameTo[49] = {};
    bool profilesListed = false;
};

MenuState g_state;

using theme::kBlue;
using theme::kGreen;
using theme::kOrange;
using theme::kRed;
using theme::kYellow;
const ImVec4& kGrey = theme::kTextDim;

void setMessage(const std::string& msg, bool error = false) {
    g_state.message = msg;
    g_state.messageIsError = error;
}

void refreshProfiles(ModContext& m) {
    g_state.profileNames = m.profiles->list();
    g_state.profileIndex = -1;
    for (size_t i = 0; i < g_state.profileNames.size(); ++i)
        if (g_state.profileNames[i] == m.config->app().lastProfile) g_state.profileIndex = static_cast<int>(i);
    g_state.profilesListed = true;
}

// Loads a profile; `applyNow` commits runtime values even with auto-apply off.
// Returns false (with the message set) on failure.
bool loadProfile(ModContext& m, const std::string& name, bool applyNow) {
    std::vector<std::string> warnings;
    std::string err;
    if (!m.profiles->load(name, m.graphics, &warnings, &err)) {
        setMessage("Load failed: " + err, true);
        return false;
    }
    if (applyNow) m.graphics.applyRuntime();
    m.config->app().lastProfile = name;
    for (size_t i = 0; i < g_state.profileNames.size(); ++i)
        if (g_state.profileNames[i] == name) g_state.profileIndex = static_cast<int>(i);
    g_state.rowErrors.clear();
    setMessage("Profile '" + name + "' loaded" +
                   (warnings.empty() ? "" : " with " + std::to_string(warnings.size()) +
                                                " warning(s), see gfxlimiter.log") +
                   (applyNow || m.graphics.autoApply() ? "" : " - press Apply") +
                   ". settings.xml values are staged; use 'Write settings.xml' to save them.",
               !warnings.empty());
    return true;
}

std::string keyName(int vk) {
    if (vk == 0) return "none";
    char name[64] = "?";
    const UINT scan = MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC);
    if (scan) GetKeyNameTextA(static_cast<LONG>(scan << 16), name, sizeof(name));
    return name;
}

std::string fmtNum(double v) {
    if (!isKnown(v)) return "?";
    char b[32];
    std::snprintf(b, sizeof(b), "%g", v);
    return b;
}

std::string rangeText(double lo, double hi) {
    if (!isKnown(lo) && !isKnown(hi)) return "not exposed in the game menu";
    return fmtNum(lo) + " .. " + fmtNum(hi);
}

void statusBadge(const SettingRuntime& rt, const SettingState& staged, const SettingState& active) {
    const bool pending = staged != active;
    ImVec4 col = kGrey;
    const char* text = runtimeStatusName(rt.status);
    switch (rt.status) {
        case RuntimeStatus::Live: col = kGreen; break;
        case RuntimeStatus::Pending: col = kYellow; break;
        case RuntimeStatus::Unsupported: col = kRed; break;
        case RuntimeStatus::Blocked: col = kOrange; break;
        default: break;
    }
    if (pending) {
        col = kYellow;
        text = "Not applied";
    }
    ImGui::TextColored(col, "%s", text);
    if (rt.readback) {
        ImGui::SameLine();
        ImGui::TextColored(kBlue, "(engine: %.3f)", *rt.readback);
        ImGui::SetItemTooltip("Value reported back by the engine through a getter native.\n"
                              "If it differs from the value you set, the engine clamped or ignored it.");
    }
    if (!rt.message.empty() && !pending) ImGui::SetItemTooltip("%s", rt.message.c_str());
}

void settingTooltip(const SettingDef& d, const Limits& lim) {
    if (!ImGui::BeginItemTooltip()) return;
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 32.0f);
    ImGui::TextUnformatted(d.description.c_str());
    ImGui::Separator();
    ImGui::TextColored(kGrey, "Mode: %s", applyModeName(d.mode));
    ImGui::TextColored(kGrey, "Native: %s", d.native.c_str());
    if (d.isNumeric()) {
        ImGui::TextColored(kGrey, "Normal game range: %s", rangeText(d.normalMin, d.normalMax).c_str());
        ImGui::TextColored(kGrey, "Engine default: %s", isKnown(d.gameDefault) ? fmtNum(d.gameDefault).c_str()
                                                                               : "undocumented");
        ImGui::TextColored(kGrey, "Configured limits: %s .. %s", fmtNum(lim.min).c_str(), fmtNum(lim.max).c_str());
    }
    if (d.minBuild > 323) ImGui::TextColored(kGrey, "Requires game build %d+", d.minBuild);
    if (!d.limitations.empty()) {
        ImGui::Separator();
        ImGui::TextColored(kYellow, "Limitations:");
        ImGui::TextUnformatted(d.limitations.c_str());
    }
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
}

void limitsEditor(ModContext& m, int idx, const SettingDef& d, const Limits& lim) {
    ImGui::PushID("limits");
    if (ImGui::SmallButton("Limits")) ImGui::OpenPopup("limits_popup");
    ImGui::SetItemTooltip("Edit the hard min/max for this value (current: %s .. %s)", fmtNum(lim.min).c_str(),
                          fmtNum(lim.max).c_str());
    if (ImGui::BeginPopup("limits_popup")) {
        static double lo = 0, hi = 0;
        static int editing = -1;
        if (editing != idx) {
            lo = lim.min;
            hi = lim.max;
            editing = idx;
        }
        ImGui::Text("Limits for %s", d.label.c_str());
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8);
        ImGui::InputDouble("Min", &lo, 0, 0, "%.4f");
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8);
        ImGui::InputDouble("Max", &hi, 0, 0, "%.4f");
        if (ImGui::Button("Set")) {
            std::string err;
            if (m.graphics.setLimits(idx, {lo, hi}, &err)) {
                setMessage("Limits updated for " + d.label);
                editing = -1;
                ImGui::CloseCurrentPopup();
            } else {
                setMessage("Limits rejected: " + err, true);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Default")) {
            lo = d.limitMin;
            hi = d.limitMax;
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();
}

// Numeric editor: slider over the configured limits + exact input field.
// Returns true and the new value when the user committed a change.
bool numericEditor(const SettingDef& d, const Limits& lim, double current, double* out) {
    double v = current;
    bool changed = false;
    const float w = ImGui::GetContentRegionAvail().x;
    const double lo = lim.min, hi = lim.max;
    if (d.type == ValueType::Int) {
        ImGui::SetNextItemWidth(w * 0.58f);
        if (ImGui::SliderScalar("##s", ImGuiDataType_Double, &v, &lo, &hi, "%.0f", ImGuiSliderFlags_None)) {
            v = std::round(v);
            changed = true;
        }
    } else {
        ImGui::SetNextItemWidth(w * 0.58f);
        if (ImGui::SliderScalar("##s", ImGuiDataType_Double, &v, &lo, &hi, "%.3f", ImGuiSliderFlags_NoRoundToFormat))
            changed = true;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-FLT_MIN);
    double typed = current;
    if (ImGui::InputDouble("##i", &typed, 0, 0, d.type == ValueType::Int ? "%.0f" : "%.4f",
                           ImGuiInputTextFlags_EnterReturnsTrue)) {
        v = typed;
        changed = true;
    }
    ImGui::SetItemTooltip("Type an exact value (negative allowed within the limits) and press Enter.");
    if (changed) *out = v;
    return changed;
}

void drawRuntimeTable(ModContext& m, const GraphicsManager::Snapshot& s, Category cat) {
    const auto& defs = m.graphics.defs();
    bool any = false;
    for (const auto& d : defs) any |= d.category == cat;
    if (!any) return;

    ImGui::SeparatorText("Runtime - applies immediately, no restart");
    const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp;
    if (!ImGui::BeginTable("runtime", 5, flags)) return;
    const float fs = ImGui::GetFontSize();
    ImGui::TableSetupColumn("Setting", ImGuiTableColumnFlags_WidthStretch, 1.4f);
    ImGui::TableSetupColumn("On", ImGuiTableColumnFlags_WidthFixed, fs * 2.0f);
    ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupColumn("Status", ImGuiTableColumnFlags_WidthStretch, 1.1f);
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, fs * 6.5f);
    ImGui::TableHeadersRow();

    for (size_t i = 0; i < defs.size(); ++i) {
        const auto& d = defs[i];
        if (d.category != cat) continue;
        const int idx = static_cast<int>(i);
        ImGui::PushID(idx);
        ImGui::TableNextRow();
        const auto& st = s.staged[i];
        const bool unsupported = s.runtime[i].status == RuntimeStatus::Unsupported;

        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        if (d.experimental) {
            ImGui::TextColored(kOrange, "%s", d.label.c_str());
        } else {
            ImGui::TextUnformatted(d.label.c_str());
        }
        settingTooltip(d, s.limits[i]);

        ImGui::BeginDisabled(unsupported);
        ImGui::TableNextColumn();
        bool on = st.overrideEnabled;
        if (ImGui::Checkbox("##on", &on)) m.graphics.setStagedOverride(idx, on);
        ImGui::SetItemTooltip("Override this parameter. Off = engine default (restored where possible).");

        ImGui::TableNextColumn();
        double nv = st.value;
        bool changed = false;
        switch (d.type) {
            case ValueType::Bool: {
                bool b = st.value != 0.0;
                if (ImGui::Checkbox(b ? "Enabled" : "Disabled", &b)) {
                    nv = b ? 1.0 : 0.0;
                    changed = true;
                }
                break;
            }
            case ValueType::Choice: {
                const auto k = static_cast<size_t>(st.value);
                ImGui::SetNextItemWidth(-FLT_MIN);
                if (ImGui::BeginCombo("##c", k < d.choices.size() ? d.choices[k].c_str() : "?")) {
                    for (size_t c = 0; c < d.choices.size(); ++c) {
                        if (ImGui::Selectable(d.choices[c].c_str(), c == k)) {
                            nv = static_cast<double>(c);
                            changed = true;
                        }
                    }
                    ImGui::EndCombo();
                }
                break;
            }
            default:
                changed = numericEditor(d, s.limits[i], st.value, &nv);
                break;
        }
        if (changed) {
            const auto r = m.graphics.setStagedValue(idx, nv);
            if (r.ok) {
                g_state.rowErrors.erase(d.id);
                if (!st.overrideEnabled) m.graphics.setStagedOverride(idx, true);  // editing implies override
            } else {
                g_state.rowErrors[d.id] = fmtNum(nv) + " rejected: " + r.error;
            }
        }
        auto err = g_state.rowErrors.find(d.id);
        if (err != g_state.rowErrors.end()) ImGui::TextColored(kRed, "%s", err->second.c_str());
        ImGui::EndDisabled();

        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        statusBadge(s.runtime[i], s.staged[i], s.active[i]);

        ImGui::TableNextColumn();
        if (ImGui::SmallButton("Reset")) {
            m.graphics.resetToDefault(idx);
            g_state.rowErrors.erase(d.id);
        }
        ImGui::SetItemTooltip("Turn the override off and restore the initial value and default limits.");
        if (d.isNumeric()) {
            ImGui::SameLine();
            limitsEditor(m, idx, d, s.limits[i]);
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
}

void drawXmlTable(ModContext& m, const GraphicsManager::Snapshot& s, Category cat) {
    bool any = false;
    for (const auto& v : s.xml) any |= v.category == cat;
    if (!any) return;

    ImGui::SeparatorText("settings.xml - NOT live: written on request, used at next game start");
    const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp;
    if (!ImGui::BeginTable("xml", 4, flags)) return;
    const float fs = ImGui::GetFontSize();
    ImGui::TableSetupColumn("Key", ImGuiTableColumnFlags_WidthStretch, 1.4f);
    ImGui::TableSetupColumn("Value for next launch", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupColumn("In file", ImGuiTableColumnFlags_WidthStretch, 1.1f);
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, fs * 6.5f);
    ImGui::TableHeadersRow();
    int row = 0;
    for (const auto& v : s.xml) {
        if (v.category != cat) continue;
        ImGui::PushID(1000 + row++);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(v.label.c_str());
        if (ImGui::BeginItemTooltip()) {
            ImGui::PushTextWrapPos(fs * 32.0f);
            ImGui::Text("settings.xml key: %s", v.key.c_str());
            if (!v.runtimeEquivalent.empty())
                ImGui::TextColored(kGreen, "Live alternative: '%s' in the Runtime section of %s.",
                                   v.runtimeEquivalent.c_str(), categoryName(cat));
            if (!v.description.empty()) ImGui::TextUnformatted(v.description.c_str());
            ImGui::TextColored(kGrey, "Normal menu range: %s%s", rangeText(v.normalMin, v.normalMax).c_str(),
                               v.known ? " (community-documented, unverified)" : "");
            ImGui::TextColored(kGrey, "Limits: %s .. %s", fmtNum(v.limits.min).c_str(), fmtNum(v.limits.max).c_str());
            ImGui::TextColored(kGrey, "Value at session start: %s", v.originalValue.c_str());
            ImGui::TextColored(kYellow, "Changing this does not affect the running game.");
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
        if (!v.runtimeEquivalent.empty()) ImGui::TextColored(kGreen, "Live: '%s' above", v.runtimeEquivalent.c_str());

        ImGui::TableNextColumn();
        const std::string errKey = "xml:" + v.key;
        if (!v.parseOk) {
            ImGui::TextColored(kRed, "unparseable value '%s' - left untouched", v.fileValue.c_str());
        } else {
            double nv = v.stagedValue;
            bool changed = false;
            if (v.type == ValueType::Bool) {
                bool b = v.stagedValue != 0.0;
                if (ImGui::Checkbox(b ? "true" : "false", &b)) {
                    nv = b;
                    changed = true;
                }
            } else {
                SettingDef tmp;
                tmp.type = v.type;
                changed = numericEditor(tmp, v.limits, v.stagedValue, &nv);
            }
            if (changed) {
                const auto r = m.graphics.setXmlStagedValue(v.key, nv);
                if (r.ok) g_state.rowErrors.erase(errKey);
                else g_state.rowErrors[errKey] = fmtNum(nv) + " rejected: " + r.error;
            }
            auto err = g_state.rowErrors.find(errKey);
            if (err != g_state.rowErrors.end()) ImGui::TextColored(kRed, "%s", err->second.c_str());
        }

        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        const bool differs = v.parseOk && SettingsXml::formatValue(v.stagedValue, v.type) != v.fileValue;
        ImGui::TextColored(differs ? kYellow : kGrey, "%s%s", v.fileValue.c_str(), differs ? " (unsaved)" : "");

        ImGui::TableNextColumn();
        if (ImGui::SmallButton("Reset")) {
            m.graphics.resetXmlKey(v.key);
            g_state.rowErrors.erase(errKey);
        }
        ImGui::SetItemTooltip("Back to the value at session start (%s)", v.originalValue.c_str());
        if (v.type != ValueType::Bool) {
            ImGui::SameLine();
            if (ImGui::SmallButton("Limits")) ImGui::OpenPopup("xlim");
            if (ImGui::BeginPopup("xlim")) {
                static double lo = 0, hi = 0;
                static std::string editing;
                if (editing != v.key) {
                    lo = v.limits.min;
                    hi = v.limits.max;
                    editing = v.key;
                }
                ImGui::SetNextItemWidth(fs * 8);
                ImGui::InputDouble("Min", &lo, 0, 0, "%.4f");
                ImGui::SetNextItemWidth(fs * 8);
                ImGui::InputDouble("Max", &hi, 0, 0, "%.4f");
                if (ImGui::Button("Set")) {
                    std::string e;
                    if (m.graphics.setXmlLimits(v.key, {lo, hi}, &e)) {
                        editing.clear();
                        ImGui::CloseCurrentPopup();
                    } else {
                        setMessage("Limits rejected: " + e, true);
                    }
                }
                ImGui::EndPopup();
            }
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
}

void drawToolbar(ModContext& m, const GraphicsManager::Snapshot& s) {
    bool enabled = s.modEnabled;
    if (ImGui::Checkbox("Mod enabled", &enabled)) {
        m.graphics.setModEnabled(enabled);
        setMessage(enabled ? "Overrides enabled" : "Overrides disabled - engine defaults restored where possible");
    }
    ImGui::SetItemTooltip("Master switch. Off = no natives are called and persistent overrides are restored.");
    ImGui::SameLine();
    bool autoApply = s.autoApply;
    if (ImGui::Checkbox("Auto-apply", &autoApply)) m.graphics.setAutoApply(autoApply);
    ImGui::SetItemTooltip("Apply runtime changes as you edit. When off, use Apply / Revert.");
    ImGui::SameLine();
    ImGui::BeginDisabled(!s.pendingRuntime);
    if (ImGui::Button("Apply")) {
        m.graphics.applyRuntime();
        setMessage("Runtime changes applied");
    }
    ImGui::SameLine();
    if (ImGui::Button("Revert")) {
        m.graphics.revertRuntime();
        g_state.rowErrors.clear();
        setMessage("Unapplied runtime changes discarded");
    }
    ImGui::EndDisabled();

    ImGui::SameLine(0, ImGui::GetFontSize() * 1.5f);
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    if (!g_state.profilesListed) refreshProfiles(m);
    const char* preview = g_state.profileIndex >= 0 ? g_state.profileNames[g_state.profileIndex].c_str() : "(profile)";
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 9);
    if (ImGui::BeginCombo("##profile", preview)) {
        for (size_t i = 0; i < g_state.profileNames.size(); ++i)
            if (ImGui::Selectable(g_state.profileNames[i].c_str(), static_cast<int>(i) == g_state.profileIndex))
                g_state.profileIndex = static_cast<int>(i);
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(g_state.profileIndex < 0);
    if (ImGui::Button("Load")) loadProfile(m, g_state.profileNames[g_state.profileIndex], false);
    ImGui::SameLine();
    if (ImGui::Button("Save")) {
        const std::string name = g_state.profileNames[g_state.profileIndex];
        std::string err;
        if (m.profiles->save(name, m.graphics, &err)) setMessage("Profile '" + name + "' saved");
        else setMessage("Save failed: " + err, true);
    }
    ImGui::SameLine();
    if (ImGui::Button("Rename")) {
        std::snprintf(g_state.renameTo, sizeof(g_state.renameTo), "%s",
                      g_state.profileNames[g_state.profileIndex].c_str());
        ImGui::OpenPopup("rename_profile");
    }
    if (ImGui::BeginPopup("rename_profile")) {
        ImGui::Text("Rename profile '%s' to:", g_state.profileNames[g_state.profileIndex].c_str());
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12);
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        const bool enter = ImGui::InputText("##renameto", g_state.renameTo, sizeof(g_state.renameTo),
                                            ImGuiInputTextFlags_EnterReturnsTrue);
        if (ImGui::Button("Rename") || enter) {
            const std::string from = g_state.profileNames[g_state.profileIndex];
            const std::string to = g_state.renameTo;
            std::string err;
            if (m.profiles->rename(from, to, &err)) {
                if (m.config->app().lastProfile == from) m.config->app().lastProfile = to;
                setMessage("Profile '" + from + "' renamed to '" + to + "'");
                refreshProfiles(m);
                for (size_t i = 0; i < g_state.profileNames.size(); ++i)
                    if (g_state.profileNames[i] == to) g_state.profileIndex = static_cast<int>(i);
            } else {
                setMessage("Rename failed: " + err, true);
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Delete")) ImGui::OpenPopup("confirm_delete");
    if (ImGui::BeginPopup("confirm_delete")) {
        ImGui::Text("Delete profile '%s'?", g_state.profileNames[g_state.profileIndex].c_str());
        if (ImGui::Button("Delete")) {
            std::string err;
            const std::string name = g_state.profileNames[g_state.profileIndex];
            if (m.profiles->remove(name, &err)) setMessage("Profile '" + name + "' deleted");
            else setMessage("Delete failed: " + err, true);
            refreshProfiles(m);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8);
    ImGui::InputTextWithHint("##newprofile", "new name", g_state.newProfile, sizeof(g_state.newProfile));
    ImGui::SameLine();
    if (ImGui::Button("Save as")) {
        const std::string name = g_state.newProfile;
        std::string err;
        if (m.profiles->save(name, m.graphics, &err)) {
            setMessage("Profile '" + name + "' saved");
            m.config->app().lastProfile = name;
            g_state.newProfile[0] = '\0';
            refreshProfiles(m);
        } else {
            setMessage("Save failed: " + err, true);
        }
    }
    ImGui::SameLine(0, ImGui::GetFontSize() * 1.5f);
    if (ImGui::Button("Save config")) {
        const std::string r = m.saveConfig();
        setMessage(r, r.rfind("Save failed", 0) == 0);
    }
    ImGui::SetItemTooltip("Store the current state and options in GfxLimiter\\settings.json (loaded at startup).");
}

void drawOptions(ModContext& m) {
    ImGui::SeparatorText("Menu");
    UiManager& ui = UiManager::instance();
    ImGui::Text("Toggle key: %s (VK 0x%02X)", keyName(m.toggleKey.load()).c_str(), m.toggleKey.load());
    ImGui::SameLine();
    if (ui.capturingKeyFor(m.toggleKey)) {
        ImGui::TextColored(kYellow, "Press a key... (Esc cancels)");
    } else if (ImGui::Button("Change##toggle")) {
        ui.beginKeyCapture(m.toggleKey);
    }
    m.config->app().toggleKey = m.toggleKey.load();

    ImGui::Text("Next profile key: %s", keyName(m.nextProfileKey.load()).c_str());
    ImGui::SameLine();
    if (ui.capturingKeyFor(m.nextProfileKey)) {
        ImGui::TextColored(kYellow, "Press a key... (Esc cancels)");
    } else {
        if (ImGui::Button("Change##nextprofile")) ui.beginKeyCapture(m.nextProfileKey);
        ImGui::SameLine();
        ImGui::BeginDisabled(m.nextProfileKey.load() == 0);
        if (ImGui::Button("Clear##nextprofile")) m.nextProfileKey = 0;
        ImGui::EndDisabled();
    }
    ImGui::SetItemTooltip("Loads the next profile (alphabetical, wrapping around) and applies it at once, "
                          "with the menu open or closed. A notification shows the profile name.");
    m.config->app().nextProfileKey = m.nextProfileKey.load();
    // UI scale is edited as a pending value and only applied on "Set": changing
    // the scale while dragging would resize the slider under the cursor.
    static float pendingScale = -1.0f;
    const float currentScale = m.config->app().uiScale;
    if (pendingScale < 0.0f) pendingScale = currentScale;
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 10);
    ImGui::SliderFloat("##uiscale", &pendingScale, 0.5f, 3.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 4);
    bool enter = ImGui::InputFloat("##uiscale_in", &pendingScale, 0.0f, 0.0f, "%.2f",
                                   ImGuiInputTextFlags_EnterReturnsTrue);
    pendingScale = std::fmin(std::fmax(pendingScale, 0.5f), 3.0f);
    const bool pending = std::fabs(pendingScale - currentScale) > 0.001f;
    ImGui::SameLine();
    ImGui::BeginDisabled(!pending);
    if (ImGui::Button("Set") || (enter && pending)) {
        m.config->app().uiScale = pendingScale;
        setMessage("UI scale set to " + fmtNum(pendingScale));
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) pendingScale = currentScale;
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextColored(pending ? kYellow : kGrey, pending ? "UI scale: %.2f (not set)" : "UI scale: %.2f",
                       currentScale);
    bool dbg = m.config->app().logDebug;
    if (ImGui::Checkbox("Debug logging", &dbg)) {
        m.config->app().logDebug = dbg;
        Logger::instance().setMinLevel(dbg ? LogLevel::Debug : LogLevel::Info);
    }
    ImGui::TextDisabled("Options are persisted with 'Save config'.");

    ImGui::SeparatorText("Game");
    ImGui::TextWrapped("%s", m.game.describe().c_str());
    if (m.game.edition == GameEdition::Enhanced)
        ImGui::TextColored(kRed, "GTA V Enhanced is not supported: all runtime changes are disabled.");
    else if (m.game.build > GameInfo::kNewestCheckedBuild)
        ImGui::TextColored(kYellow, "Build newer than the newest checked build (%d).", GameInfo::kNewestCheckedBuild);
    ImGui::TextWrapped("Mod folder: %s", m.dir.u8string().c_str());
    ImGui::TextWrapped("Log: %s", (m.dir / "gfxlimiter.log").u8string().c_str());

    ImGui::SeparatorText("How values are applied");
    ImGui::TextWrapped(
        "Runtime rows call game natives from the script thread. 'Live' means the native was called with your value; "
        "an '(engine: x)' read-back appears where a getter native exists and shows what the engine actually uses. "
        "Per-frame natives stop when the override is switched off; persistent ones are restored with their reset "
        "native where one exists (see each tooltip).");
    ImGui::TextWrapped(
        "Texture/shader/shadow/reflection/MSAA quality, resolution and similar options have no runtime native: they "
        "are only reachable through settings.xml and are applied by the game at its next start.");

    ImGui::SeparatorText("About");
    ImGui::TextColored(theme::kAccent, "GfxLimiter v%s", GFXL_VERSION);
    ImGui::SameLine();
    ImGui::Text("by %s", GFXL_AUTHOR);
    ImGui::TextWrapped("Single-player only. Released under the MIT License.");
    ImGui::TextDisabled("Built with Dear ImGui (MIT) and nlohmann/json (MIT). Requires ScriptHookV by Alexander Blade.");
    ImGui::TextDisabled("License texts: see LICENSE.txt and THIRD_PARTY_NOTICES.txt in the download.");
}

}  // namespace

void loadNextProfile(ModContext& m) {
    if (!m.profiles || !m.config) return;
    refreshProfiles(m);
    const std::string name = m.profiles->next(m.config->app().lastProfile);
    if (name.empty()) {
        setMessage("No profiles to switch to", true);
        m.notify("GfxLimiter: no profiles found");
        return;
    }
    if (loadProfile(m, name, true)) m.notify("GfxLimiter profile: " + name);
    else m.notify("GfxLimiter: " + g_state.message);
}

void drawMenu(ModContext& m, float scale) {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + 60 * scale, vp->WorkPos.y + 60 * scale), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(1060 * scale, 680 * scale), ImGuiCond_FirstUseEver);
    bool open = true;
    // "###" keeps the window ID (and its saved position/size) stable across versions.
    if (!ImGui::Begin("GfxLimiter " GFXL_VERSION "  |  GTA V Legacy graphics limiter  |  by " GFXL_AUTHOR "###gfxl_main",
                      &open, ImGuiWindowFlags_NoCollapse)) {
        ImGui::End();
        if (!open) m.menuOpen = false;
        return;
    }
    if (!open) m.menuOpen = false;

    const auto s = m.graphics.snapshot();
    drawToolbar(m, s);
    if (!g_state.message.empty())
        ImGui::TextColored(g_state.messageIsError ? kRed : kGreen, "%s", g_state.message.c_str());
    else
        ImGui::TextDisabled("Hover any setting for details. Orange names are experimental.");
    ImGui::Separator();

    const float navWidth = ImGui::GetFontSize() * 12.0f;
    ImGui::BeginChild("nav", ImVec2(navWidth, 0), ImGuiChildFlags_Borders);
    for (int c = 0; c < static_cast<int>(Category::Count); ++c) {
        int n = 0;
        int live = 0;
        for (size_t i = 0; i < m.graphics.defs().size(); ++i) {
            if (static_cast<int>(m.graphics.defs()[i].category) != c) continue;
            ++n;
            if (s.runtime[i].status == RuntimeStatus::Live) ++live;
        }
        for (const auto& v : s.xml) n += static_cast<int>(v.category) == c;
        char label[96];
        if (live > 0)
            std::snprintf(label, sizeof(label), "%s  (%d live)", categoryName(static_cast<Category>(c)), live);
        else
            std::snprintf(label, sizeof(label), "%s", categoryName(static_cast<Category>(c)));
        ImGui::BeginDisabled(n == 0);
        if (ImGui::Selectable(label, !g_state.optionsPage && g_state.category == c)) {
            g_state.category = c;
            g_state.optionsPage = false;
        }
        ImGui::EndDisabled();
    }
    ImGui::Separator();
    if (ImGui::Selectable("Options & about", g_state.optionsPage)) g_state.optionsPage = true;
    // Footer pinned to the bottom of the side bar.
    const float footerH = ImGui::GetTextLineHeightWithSpacing() * 2.0f;
    if (ImGui::GetContentRegionAvail().y > footerH) {
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + ImGui::GetContentRegionAvail().y - footerH);
        ImGui::TextColored(theme::kAccent, "GfxLimiter v%s", GFXL_VERSION);
        ImGui::TextDisabled("by %s", GFXL_AUTHOR);
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("content", ImVec2(0, 0), ImGuiChildFlags_Borders);
    if (g_state.optionsPage) {
        drawOptions(m);
    } else {
        const auto cat = static_cast<Category>(g_state.category);
        ImGui::Text("%s", categoryName(cat));
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - ImGui::GetFontSize() * 7.0f);
        if (ImGui::Button("Reset category")) {
            m.graphics.resetCategory(cat);
            g_state.rowErrors.clear();
            setMessage(std::string("Category reset: ") + categoryName(cat));
        }
        drawRuntimeTable(m, s, cat);
        drawXmlTable(m, s, cat);

        bool hasXml = false;
        for (const auto& v : s.xml) hasXml |= v.category == cat;
        if (hasXml || cat == Category::Textures) {
            ImGui::Spacing();
            ImGui::BeginDisabled(!s.xmlDirty);
            if (ImGui::Button("Write settings.xml")) {
                const std::string r = m.writeSettingsXml();
                setMessage(r, r.rfind("Write failed", 0) == 0);
            }
            ImGui::EndDisabled();
            ImGui::SetItemTooltip("Writes every changed settings.xml value (all categories). The running game is not "
                                  "affected; restart GTA V to use them. If you later change graphics in the game's own "
                                  "menu, the game rewrites the file.");
            ImGui::SameLine();
            if (ImGui::Button("Reload from disk")) setMessage(m.reloadSettingsXml());
            ImGui::SameLine();
            ImGui::BeginDisabled(!s.xmlDirty);
            if (ImGui::Button("Discard unsaved")) m.graphics.revertXml();
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("Restore backup")) ImGui::OpenPopup("confirm_restore");
            if (ImGui::BeginPopup("confirm_restore")) {
                ImGui::Text("Overwrite settings.xml with settings.xml.gfxlimiter-backup?");
                if (ImGui::Button("Restore")) {
                    setMessage(m.restoreSettingsXmlBackup());
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
            if (!s.xmlError.empty()) ImGui::TextColored(kRed, "settings.xml: %s", s.xmlError.c_str());
            else ImGui::TextDisabled("%s", s.xmlPath.c_str());
        }
    }
    ImGui::EndChild();
    ImGui::End();
}

}  // namespace gfxl
