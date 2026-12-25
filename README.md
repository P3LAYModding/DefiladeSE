# DefiladeSE — Defilade Script Extender & Mod Menu (v1.3.0)

![Version](https://img.shields.io/badge/version-1.3.0-blue)
![API](https://img.shields.io/badge/API-v4-brightgreen)
![Godot](https://img.shields.io/badge/Godot-4.7.1%20GDExtension-478CBF)
![Platforms](https://img.shields.io/badge/platform-Windows%20x64%20%7C%20macOS%20Universal-lightgrey)
![License](https://img.shields.io/badge/license-MIT-green)

**DefiladeSE** is a lightweight, open-source Script Extender, Mod Loader, Mod Configuration Menu (MCM), Unit/Weapon Modding Toolkit (`UnitKit`), and Live Inspector framework for **Defilade Early Access (`v0.1.238+`)** and **Defilade Demo** (Godot Engine 4.7.1).

Built strictly on Godot's official GDExtension C ABI — **zero `Defilade.exe` patching, zero `Defilade.pck` modification, zero `.bat` installers**, simple drag-and-drop into your Defilade root folder.

| Mods & MCM Settings | Live Scene Inspector |
| :---: | :---: |
| ![Mods & MCM](docs/screenshots/01_DefiladeSE_Mods_MCM.png) | ![Live Inspector](docs/screenshots/02_DefiladeSE_Live_Inspector.png) |

---

## Key Features
- **Zero-Patch GDExtension Bootstrap:** Pure `KERNEL32.dll`-only Zero-CRT Windows x64 proxy (`libsentry.windows.release.x86_64.dll`, 29 KB) and Universal macOS (`arm64` + `x86_64`) dylib (`libsentry.macos.release.dylib`). Chains original `libsentry_orig` automatically if renamed.
- **F9 Mod Menu, MCM & Centralized Mod Dock:** Auto-generated live settings UI (sliders, toggles, choices, action buttons), draggable compact `Mods` pill, click-through toast stack, and built-in **English / 简体中文 / 한국어 / Türkçe** UI with CJK `SystemFont` fallback.
- **Live Hot-Reload & Modder Tools:** Edit GDScript mods and click **Reload Mods** in-game without restarting Defilade. Includes Live Scene Inspector, GDScript Console, Game API Dumper, and automatic `.pck` language-pack reload.
- **Smart Two-Process SoloSplit Manager (API v4):** Automatically restores Defilade's native two-process solo battle mode when all active mods support it, falls back safely to one process for legacy mods, syncs MCM settings across processes, isolates headless logs/config, and applies ENet local loopback anti-freeze.
- **Safe Unit, Camo & Weapon Toolkit (`UnitKit`, API v3):** 14 non-destructive helpers for cached GLTF/texture loading, multi-rig character & weapon swaps, bone-attached gear, isolated uniform camo materials, safe `SoldierClass` weapon stat cloning, and lossless restore.
- **Strict Online MP Safety:** Reliable `api.is_online_mp()` & `api.is_solo_split_active()` guards so single-player cheats and physics mods lock cleanly during real Online/LAN matches.

---

## Installation

### Windows (Manual — Recommended)
> **Important for Vortex Users:** Like SKSE / REFramework, **DefiladeSE itself** is a native root DLL (`libsentry.windows.release.x86_64.dll`) that must sit directly next to `Defilade.exe`. Because Vortex's default Defilade deployment places mods inside the `mods/` subfolder instead of the game root, **install DefiladeSE itself manually** using the steps below. Once DefiladeSE is installed, all regular DefiladeSE mods go cleanly into `mods/` (manually or via Vortex).

1. Open your Defilade installation folder (e.g. `C:\Program Files (x86)\Steam\steamapps\common\Defilade` for Early Access, or `...\Defilade Demo` for the Demo — the folder containing `Defilade.exe`).
2. *(Optional)* To keep original Sentry crash telemetry active alongside DefiladeSE, rename the existing `libsentry.windows.release.x86_64.dll` to `libsentry_orig.dll` first. (Not required—DefiladeSE also runs cleanly standalone.)
3. Extract `DefiladeSE_v1.3.0.zip` (from [Releases](../../releases)) directly into your Defilade root folder so `libsentry.windows.release.x86_64.dll` sits right next to `Defilade.exe` (confirm overwrite when prompted) and `mods\DefiladeSE\` is created.
4. Launch Defilade via Steam — you should see the compact **`Mods`** pill at the top of the screen, and **`F9`** opens the Mod Menu.

### macOS (Apple Silicon `arm64` + Intel `x86_64`)
See [README_MACOS.md](README_MACOS.md) for step-by-step macOS Universal installation and Gatekeeper/codesigning notes.

### Uninstallation
- Delete `mods\DefiladeSE` and `libsentry.windows.release.x86_64.dll`, then either rename `libsentry_orig.dll` back or click **Steam → Properties → Installed Files → Verify integrity of game files**.

---

## Building from Source

Both Windows and macOS native bootstraps cross-compile cleanly from Windows/Linux/macOS using **[Zig](https://ziglang.org/)** (`zig cc`):

```powershell
# 1. Build pure KERNEL32.dll-only Zero-CRT Windows x64 DLL -> build/libsentry.windows.release.x86_64.dll
.\tools\build_dll.ps1

# 2. Build macOS Universal (arm64 + x86_64) Mach-O fat dylib -> build/libsentry.macos.release.dylib
.\tools\build_macos_dylib.ps1

# 3. Package POSIX-slash Windows & macOS release zips -> dist/
.\tools\package_nexus.ps1 -Version 1.3.0
```

## Repository Structure

```text
DefiladeSE/
├── src/
│   ├── defiladese_proxy.c          # Zero-CRT Windows x64 GDExtension bootstrap (KERNEL32 only, UTF-16)
│   ├── defiladese_proxy_macos.c    # macOS Universal (arm64 + x86_64) GDExtension bootstrap
│   ├── defiladese_plugin.h         # Native plugin header / ABI definitions
│   └── libsentry.def               # Windows DLL export table
├── mods/
│   ├── DefiladeSE/
│   │   ├── core/DefiladeSE.gd      # Core runtime, mod loader, event bus, SoloSplit bridge
│   │   ├── core/DefiladeAPI.gd     # Scoped per-mod API (v4)
│   │   ├── core/UnitKit.gd         # Non-destructive unit/camo/weapon modding toolkit (API v3)
│   │   └── ui/ModMenu.gd           # F9 Mod Menu, MCM renderer, Mod Dock, Inspector & Console
│   └── example_tactical_tweaks/    # Reference example mod (MCM, hotkeys, HUD, events)
├── docs/
│   ├── MODDER_SDK_GUIDE.md         # Full Modder SDK & API v4 documentation
│   └── screenshots/                # Mod Menu, Inspector, Tools & Console screenshots
├── tools/
│   ├── build_dll.ps1               # Windows Zero-CRT DLL build script (zig cc)
│   ├── build_macos_dylib.ps1       # macOS Universal dylib build & fat-binary packer (zig cc)
│   └── package_nexus.ps1           # Release zip packager (POSIX '/' entries)
├── README.md
├── README_MACOS.md
└── LICENSE                         # MIT License
```

---

## Changelog

### What's New in v1.3.0 (API v4 — Smart Two-Process SoloSplit, Live Settings Bridge & ENet Anti-Freeze)
- **Automatic Solo Battle Process Mode (`battle_process: "auto" | "one" | "two"`):** Instead of forcing single-process mode even when no incompatible mods are active, DefiladeSE now restores Defilade's native two-process `SoloSplit` automatically whenever only compatible mods (or no mods) are loaded, and seamlessly falls back to one process (with a clear toast naming the blocking mod) whenever an older/incompatible mod is active. Preserves the platform's own default (e.g. macOS stays single-process), exposes both a global mode selector in `F9 → Modder Tools` (with a ~18–21 GB RAM note for heavy two-process battles) and per-mod overrides in `F9 → Mods & Settings`, and supports `"battle_process": "works"` in `mod.json`.
- **Headless Process Config & Log Isolation (Fixes SoloSplit & Co-op Host Log/Config Clobbering):** Only the main window writes `defiladese_config.json`, and headless battle processes now log to `defiladese_battle.log` instead of truncating `defiladese_runtime.log`.
- **Live Settings Sync Across Processes:** Changing any mod's F9 MCM setting mid-battle automatically relays the plain-value update over the local `SoloSplit` connection so the headless battle simulation updates immediately (strictly disabled in Online MP).
- **New Modder API v4 (`api.register_battle_action`, `api.in_battle`, `api.where`, `api.get_battle_process_mode`):** Modders can now opt into two-process support (`"battle_process": "works"` in `mod.json`) and cleanly dispatch plain-value commands to the battle simulation while running identically in single-process mode.
- **Local SoloSplit ENet Anti-Freeze (`throttle_configure`):** Automatically disables ENet bandwidth throttling on the local `127.0.0.1` loopback link during heavy SoloSplit battles, drastically reducing multi-second visual freezes when the battle simulation slows down.

## What's New in v1.2.2 (Online MP Guard Security Fix)
- **Fixed `is_online_mp()` / `is_solo_split_active()` Stale-State Bug After SoloSplit Matches:** Previously, `is_solo_split_active()` checked persistent session fields (`SoloSplit.port >= 24850`, `SoloSplit.nonce`, and `NetSession._address/_port`) that Defilade never clears after a split solo battle ends. Players with `single_process_sp = false` (or joining via Steam after a local loopback match without restarting) could get `is_online_mp() == false` in someone else's online match, leaving MP-locked mods such as Cheat Menu unlocked. `is_solo_split_active()` now only trusts live state (`is_child`, `joined()`, and `child_pid > 0` strictly while `NetSession` has no active connection), closing both the session-wide leftover bug and the ~5-second child-exit grace window.

## What's New in v1.2.1 (Shutdown Crash Fix, Translation Mod Fix & Multi-Language UI)
- **Clean Mod Unload on Game Quit (Fixes Exit Crashes):** DefiladeSE now invokes `_mod_unload()` and `UnitKit.cleanup_mod()` in reverse load order on `NOTIFICATION_WM_CLOSE_REQUEST`, `NOTIFICATION_PREDELETE`, and `_exit_tree()` (with synchronous `.free()` for off-tree cached 3D models). Fixes exit crashes and Godot `PagedAllocator` leaks for mods that keep off-tree GLTF/3D caches (e.g. *The Undead*, *Warhammer 40K*, and `UnitKit` mods).
- **Automatic Language Pack Reload (Fixes Korean / Chinese / Community Translation Mods):** Defilade loads its `res://scripts/ui/language.gd` table *before* DefiladeSE mounts mods. Whenever any mod mounts a `.pck`/`.zip` that overrides `res://Assets/lang/zh_CN.json` (via `mod.json` `"packs"`, `api.mount_pack()`, or direct `ProjectSettings.load_resource_pack()`), DefiladeSE now detects the override automatically and refreshes Defilade's live `Language` table without interfering with script-based translation mods. Also adds a manual **Reload Game Language** button in `F9 → Modder Tools` and new modder APIs: `api.get_game_language()`, `api.set_game_language(lang_id)`, `api.reload_game_language()`, and `api.get_ui_language()`.
- **Built-In Multi-Language F9 Mod Menu & CJK Font Support:** The F9 Mod Menu and floating Mod Dock now render crisp CJK/Hangul/Turkish glyphs via a dynamic `SystemFont` fallback chain and ship built-in translations for **English**, **简体中文 (Simplified Chinese)**, **한국어 (Korean)**, and **Türkçe (Turkish)** — auto-detected from OS/game locale with a live language switcher right in the header bar (`Auto / EN / 简体中文 / 한국어 / TR`).
- **UTF-8 BOM & Nested Mod Folder Resilience:** Strips UTF-8 BOM (`\uFEFF`) automatically when reading `mod.json`, `.gd` scripts, and `api.load_json()` (fixing silent failures on files saved in Windows Notepad/CJK editors), and scans up to 2 nested folder levels inside `mods/` so mods accidentally extracted into an extra wrapper folder still load cleanly.

## What's New in v1.2.0 (API v3 — Unit, Camo & Weapon Modding Toolkit)
- **Safe Unit, Uniform/Camo & Weapon Modding API (`core/UnitKit.gd`, API v3):** Added 14 crash-proof, non-destructive helper methods directly onto `DefiladeAPI` so modders can add custom unit variety, uniform camouflage variety, bone-attached gear, and custom gun visuals/stats without hitting engine crashes or breaking shared vanilla assets:
  - **Cached Asset Loading:** `api.get_gltf_cached(path)`, `api.get_texture_cached(path)` — parses GLBs and textures once per mod (auto-freed on unload).
  - **Safe Inspection:** `api.get_team_faction(team)`, `api.get_soldier_info(soldier)`, `api.find_soldier_skeleton(soldier)`, `api.find_soldier_weapon_node(soldier, slot)`, `api.get_weapon_class_props(soldier_or_kind)`.
  - **Uniform & Camo Overrides:** `api.set_uniform_camo(soldier, spec)`, `api.set_node_material(node, spec)` — non-destructive duplicated material/shader overrides with texture, tint, roughness, metallic, UV scale & surface filter support (never mutates shared vanilla materials).
  - **Multi-Rig Character & Gear Swaps:** `api.swap_soldier_model(soldier, glb_path, opts)` (exact `Body.skin` rebinding across all 6 Defilade rigs with 0.00m foot-sole alignment) and `api.attach_to_bone(soldier, bone_name, glb_path, opts)`.
  - **Weapon Visual & Safe Ballistic Cloning:** `api.swap_soldier_weapon(soldier, glb_path, opts)` (`primary`/`launcher`/`sidearm`, also cleans dropped weapons) and `api.customize_soldier_weapon(soldier, overrides, opts)` (clones `SoldierClass` safely via `SoldierClass.make(kind)`, validates keys via `has_prop`, MP-safe by default).
  - **Lossless Auto-Restore:** `api.restore_soldier(soldier)` & `api.restore_all_unit_modifications()` — automatically reverted on `match_ended`, mod disable, and **Reload Mods** hot-reload.

## What's New in v1.1.3
- **Fixed False Online MP Detection in Early Access Solo / Skirmish (`SoloSplit` Loopback):** Defilade Early Access spawns a local headless worker process (`SoloSplit`) connected over `127.0.0.1:24850..24873` even during solo Skirmish & RTS matches. `DefiladeSE v1.1.3` now automatically switches single-player matches to authoritative single-process mode (`SoloSplit.on = false`, toggleable in `F9` settings) so mods apply changes directly without being overwritten by child-process snapshots, and explicitly excludes all `SoloSplit` loopback states from `api.is_online_mp()` (plus verifies `MP_SPLIT.i.active` before flagging split MP).
- **New Modder API Helper:** Added `api.is_solo_split_active() -> bool` so mods can distinguish Early Access local `SoloSplit` loopback from genuine Online/LAN Multiplayer.

## What's New in v1.1.2
- **Defilade Early Access (`v0.1.238`, Godot `4.7.1-stable`) Full Compatibility:** Verified native Windows Zero-CRT DLL + macOS Universal dylib chaining and core runtime across all 13 Early Access game modes including **Campaign** 3D battles.
- **Improved Match Lifecycle Detection (`api.is_in_match()`):** Accurately detects active 3D battles across Skirmish, RTS, Conquest, Trenches, Operations, Survival, Siege, Sandbox, Battle Royale, Search & Destroy, and Campaign live battles while excluding Main Menu backdrops and the Campaign Strategic War Map.
- **Official Online Multiplayer Detection (`api.is_online_mp()`):** Added a unified multiplayer detection helper powered by Early Access's `NetSession` (`res://scripts/core/net.gd`), `NetGame`, and Godot's `MultiplayerAPI` so mods can safely lock single-player cheats/physics tweaks during real Online/LAN multiplayer with zero false positives in Solo Skirmish, RTS, or Campaign.

## What's New in v1.1.1
- **Universal Windows 10 / 11 Compatibility (Zero-CRT Native Bootstrap):** Rebuilt `libsentry.windows.release.x86_64.dll` (`29 KB`) with **zero C Runtime / UCRT / VC++ Redistributable dependencies** (imports `KERNEL32.dll` only, baseline `x86-64` ISA) — fixes silent load failures on Windows 10 systems missing updated UCRT / VC++ runtimes.
- **Full UTF-16 Unicode Path Support:** Switched the native bootstrap from ANSI to full wide-character Win32 APIs (`*W`) so non-English / Cyrillic / Turkish / Polish / CJK / accented Steam folders and Windows usernames load cleanly without silent failures.
- **Read-Only / UAC Folder Fallback:** If `Program Files (x86)` blocks log writes on Windows 10, both native and runtime logs automatically fall back to `%APPDATA%\Godot\app_userdata\Defilade\` instead of failing silently, and the bootstrap now searches DLL dir, EXE dir, and `%APPDATA%` for `DefiladeSE.gd`.

## What's New in v1.1.0
- **Centralized Collapsible & Draggable Mod Dock:** Replaces bulky per-mod top-left badges with one compact `Mods (N) v` pill positioned clear of Defilade's `MENU / TIPS / PAUSE` bar and Unit Roster. Drag it anywhere on screen (saved persistently), auto-fades when idle, opens a clean quick-action drawer for all registered mods, right-click opens F9 directly, or click **Hide Dock** for 0 px hotkeys-only mode.
- **Centralized Toast Notification Stack:** Click-through top-center notification stack (`api.notify(...)` / `api.show_toast(...)`, max 4 concurrent toasts with smooth fade-out) so mod alerts never pile up or block combat clicks.
- **New Modder API (API v2):** `api.register_quick_button(id, label, hotkey, callback, order)`, `api.unregister_quick_button(id)`, `api.notify(msg, kind, duration)`, `api.show_toast(...)`.

See `docs/MODDER_SDK_GUIDE.md` for the full Modder API reference.
