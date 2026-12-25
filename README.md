# EL Mod Menu — light & discreet (Player / Combat / ESP-Radar / Teleport / Console)

© mbinhle7979

Selected modules only. Design goals: **nhẹ** (15 fps tick, no network, no
background threads, single dylib) and **tàng hình** (no icon, hidden by
default, 3-finger tap to toggle, translucent draggable panel).

## Modules
- **Player**: God Mode, Unlimited Stamina, Fly, Noclip, Move/Attack Speed, Jump
- **Combat**: Damage multiplier, No Cooldown, Aim Assist, Hitbox, DPS Meter
- **ESP/Radar**: Player / Mob-Boss / Chest-Item toggles, range slider, radar
- **Teleport**: XYZ input, Save/Load position
- **Debug Console**: `tp x y z`, `speed n`, `dmg n`, `god`, `esp`, `pos`

## Layout
- `src/ModMenu.mm` — UIKit overlay (tabs, switches, sliders, ESP layer)
- `src/Config.h` — all toggles in one struct, everything off by default
- `src/Hooks.cpp` — tick + console commands + teleport/save/load
- `src/Il2Cpp.cpp/.h` — runtime IL2CPP resolver + RVA table from dump.cs
- `src/Provider.cpp` — **only** game-specific glue: local player position,
  entity collection for ESP, applying player config. Local player is resolved via PlayerCharacterCache + IsMe (offset 0x50,
  duplicate-pair validated); teleport/position use Transform RVAs from
  dump.cs. ESP entity list and stat multipliers still need on-device
  verification before enabling — they fail safe (no-op) until then.

## Build & inject (non-jailbreak)
1. macOS + Xcode: `make` → `libELMenu.dylib`
2. Copy dylib into `Payload/EvilLands.app/Frameworks/`
3. Add load command: `insert_dylib --inplace @executable_path/Frameworks/libELMenu.dylib Payload/EvilLands.app/EvilLands`
4. Re-sign IPA with your dev certificate, install via Xcode/AltStore/SideStore
5. In game: **3-finger tap** to show/hide the menu

Notes: re-signing can break push/IAP/Sign in with Apple/Game Center
entitlements. RVAs in `Il2Cpp.h` are for Evil Lands 4.5.6; re-dump per build.
Use on your own/test build and accounts.

## Build on GitHub Actions (no Mac needed)
1. Create a private GitHub repo, upload this folder (keep `.github/workflows/build.yml`).
2. Open **Actions** tab → **Build ELMenu dylib** → **Run workflow**.
3. When green, download artifact **libELMenu** → `libELMenu.dylib`.
4. Inject + re-sign the IPA with the dylib (see above), install via
   AltStore/SideStore/Xcode on any computer, or a signing service you trust.
