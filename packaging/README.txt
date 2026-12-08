GfxLimiter @VERSION@ - GTA V Legacy graphics limiter
by abdulkhalek
=====================================================

Push GTA V's graphics below the lowest menu settings - live, without
restarting - from an in-game menu. For low-end PCs, or for a stripped-down
look.

GTA V LEGACY ONLY (GTA5.exe). Story mode only. Enhanced is not supported.

REQUIREMENTS
  - GTA V Legacy, up to date
  - ScriptHookV + ASI Loader (dinput8.dll):
    http://www.dev-c.com/gtav/scripthookv/

INSTALL
  1. Install ScriptHookV (ScriptHookV.dll and dinput8.dll in the GTA V folder).
  2. Copy everything inside the "GTAV" folder of this download into your
     GTA V folder (the one with GTA5.exe):
        GfxLimiter.asi
        GfxLimiter\   (settings, profiles)
  3. Start story mode and press F7 to open the menu.

UPDATE
  Replace GfxLimiter.asi. Keep your GfxLimiter\settings.json and your own
  profiles; only overwrite them if you want the defaults back.

UNINSTALL
  Delete GfxLimiter.asi and the GfxLimiter folder. If you used
  "Write settings.xml", use "Restore backup" in the menu first, or change
  your graphics in the game's own settings menu.

USING THE MENU
  - F7 opens/closes the menu (change it under Options & about).
  - Rows marked "Runtime" apply immediately. Rows marked "settings.xml"
    apply the next time you start the game.
  - Orange names are experimental: the effect is real but not fully
    documented. Hover any row for details.
  - Profiles: potato (everything as low as possible), ultra_low, custom.
    Bind "Next profile key" in Options & about to switch profiles without
    opening the menu.
  - "Save config" keeps your settings for the next game start.
  - World Objects: hide trees, poles, props, or ALL movable objects
    (map-mod props too). "Also remove collision" makes hidden objects
    passable.

TROUBLESHOOTING
  - Menu does not open: check that ScriptHookV is up to date for your game
    version and that GfxLimiter.asi is next to GTA5.exe.
  - Something misbehaves: Options & about -> Debug logging, reproduce, then
    send GfxLimiter\gfxlimiter.log with your report.
  - The mod pauses itself on loading screens and if an online session is
    detected.

DO NOT USE IN GTA ONLINE.

LICENSE
  MIT - see LICENSE.txt. Third-party licenses: THIRD_PARTY_NOTICES.txt.
  ScriptHookV is by Alexander Blade and is not included.

SOURCE, UPDATES AND BUG REPORTS
  https://github.com/Abdulkhalek-1/GfxLimiter
