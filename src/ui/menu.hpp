#pragma once

namespace gfxl {

struct ModContext;

// Draws the configuration window. Must be called inside an ImGui frame.
// Talks only to GraphicsManager / ConfigManager / ProfileManager - never to
// natives or game memory.
void drawMenu(ModContext& mod, float scale);

}  // namespace gfxl
