#pragma once

#include <imgui.h>

// Single palette for the menu: the ImGui style (ui_manager.cpp) and the
// status colours used by the menu (menu.cpp) both read from here.
namespace gfxl::theme {

// Surfaces (graphite, slightly cool)
inline const ImVec4 kWindowBg(0.065f, 0.068f, 0.080f, 0.97f);
inline const ImVec4 kPanel(0.090f, 0.094f, 0.110f, 1.0f);
inline const ImVec4 kFrame(0.130f, 0.135f, 0.160f, 1.0f);
inline const ImVec4 kFrameHover(0.170f, 0.175f, 0.210f, 1.0f);
inline const ImVec4 kFrameActive(0.200f, 0.205f, 0.250f, 1.0f);
inline const ImVec4 kBorder(0.190f, 0.195f, 0.235f, 1.0f);

// Accent (violet): kept clear of the status colours below.
inline const ImVec4 kAccent(0.56f, 0.46f, 0.98f, 1.0f);
inline const ImVec4 kAccentHover(0.46f, 0.38f, 0.84f, 1.0f);
inline const ImVec4 kAccentSoft(0.56f, 0.46f, 0.98f, 0.22f);

// Text
inline const ImVec4 kText(0.90f, 0.91f, 0.94f, 1.0f);
inline const ImVec4 kTextDim(0.50f, 0.52f, 0.58f, 1.0f);

// Status
inline const ImVec4 kGreen(0.36f, 0.82f, 0.50f, 1.0f);   // live / success
inline const ImVec4 kYellow(0.96f, 0.78f, 0.32f, 1.0f);  // pending / warning
inline const ImVec4 kRed(0.96f, 0.42f, 0.42f, 1.0f);     // error
inline const ImVec4 kOrange(0.98f, 0.60f, 0.28f, 1.0f);  // experimental
inline const ImVec4 kBlue(0.45f, 0.72f, 1.0f, 1.0f);     // engine read-back

}  // namespace gfxl::theme
