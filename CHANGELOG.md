# Changelog

All versions target GTA V **Legacy**, single-player, with ScriptHookV.

## 1.5.0 — 2026-12-08
- **Next profile hotkey** (Options & about → *Next profile key*): switches to the next profile and applies it immediately, even with the menu closed; a game notification shows which profile is active. Unbound by default; stored as `options.next_profile_key`. ([#1](https://github.com/Abdulkhalek-1/GfxLimiter/issues/1))
- Profiles can be **renamed**, and profile names may contain spaces.
- **Remove cloud layers** (Lighting, runtime): removes the clouds from the sky without changing the weather; they return with the next weather change after you switch it off. ([#2](https://github.com/Abdulkhalek-1/GfxLimiter/issues/2))

## 1.4.0 — 2026-11-30
First public release.
- New menu theme: graphite surfaces with a violet accent, softer rounding and spacing, slimmer scrollbars. Status colours (green live, yellow pending, red error, orange experimental, blue engine read-back) are unchanged.
- The window title, side bar footer and new **About** section show the version and author.
- `GfxLimiter.asi` now carries Windows version info (Properties → Details).
- Added LICENSE (MIT), THIRD_PARTY_NOTICES, this changelog and a short install guide in the download.

## 1.3.0
- **Also remove collision (= remove objects)**: objects hidden by the World Objects controls also lose collision and are frozen in place. Switching it off restores collision.
- UI scale only changes when you press **Set** (or Enter); **Cancel** discards the pending value.

## 1.2.0
- **Hide ALL movable objects**, including props placed by map mods, with an object render-distance control.
- **Hide custom models** from a list of model names or `0x` hashes in `settings.json`.

## 1.1.0
- Runtime (no restart) controls for motion blur strength and shadow distance; settings.xml rows point to their live equivalent.
- Mouse cursor is drawn and follows the game cursor while the menu is open.
- World Objects category: hide trees, bushes, poles, traffic props and electrical boxes.
- LOD / distance scale floor is 0, because negative values behaved like positive ones in-game.

## 1.0.0
- Initial version: runtime natives below the normal minimums, format-preserving settings.xml editor, in-game ImGui menu, JSON config and profiles, logging.
