#pragma once

namespace gfxl {

struct ModContext;

// Draws the configuration window. Must be called inside an ImGui frame.
// Talks only to GraphicsManager / ConfigManager / ProfileManager - never to
// natives or game memory.
void drawMenu(ModContext& mod, float scale);

// Loads the profile after the current one and applies it immediately (profile
// hotkey). Render thread; does not need an ImGui frame.
void loadNextProfile(ModContext& mod);

}  // namespace gfxl
