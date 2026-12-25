# DefiladeSE — Defilade Script Extender & Mod Menu (v1.3.0 — macOS Universal)

Universal macOS build (**Apple Silicon `arm64` M1–M4 + Intel `x86_64`**) of **DefiladeSE** for **Defilade Early Access (`v0.1.238+`)** and **Demo** (Godot Engine 4.7.1).

All DefiladeSE GDScript mods (**Defilade Cheat & Sandbox Menu**, **Brutal Gore**, **Dynamic Weather**, **Battlefield Veterancy & Ace Kill-Feed**, and community mods) work identically on macOS once DefiladeSE is installed!

Includes **v1.3.0** (API v4) smart `SoloSplit` battle-process manager (preserves macOS's native single-process default while adding headless config/log isolation and `api.register_battle_action` / `api.in_battle` / `api.where` compatibility), **v1.2.2** `is_online_mp()` / `is_solo_split_active()` stale-state security fix, **v1.2.1** clean mod unload on game exit (fixes quit crashes), automatic `.pck` language-pack reload, built-in **English / 简体中文 / 한국어 / Türkçe** F9 Mod Menu with CJK `SystemFont` support (`PingFang SC` / `Apple SD Gothic Neo`), UTF-8 BOM & nested mod-folder resilience, and **v1.2.0** (API v3) Safe Unit, Uniform/Camo & Weapon Modding Toolkit (`UnitKit.gd`).

---

## Installation (macOS)

1. If you've never played Defilade on this Mac before, **launch it once, then quit**.
2. Make sure **Defilade** is completely closed.
3. Open **Steam** → right-click **Defilade** (or **Defilade Demo**) → **Manage → Browse local files**.
4. Right-click **`Defilade.app`** → **Show Package Contents** → open **`Contents`** → **`Frameworks`**.
5. *(Optional, recommended)* Rename the existing **`libsentry.macos.release.dylib`** to **`libsentry_orig.macos.release.dylib`** so original Sentry crash telemetry stays chained. *(You can also overwrite it directly — DefiladeSE runs cleanly standalone too.)*
6. Drag **`libsentry.macos.release.dylib`** from this download into **`Defilade.app/Contents/Frameworks/`**.
7. In **Finder**, press **`Cmd + Shift + G`** and paste:
   ```text
   ~/Library/Application Support/Godot/app_userdata/Defilade
   ```
8. Create a **`mods`** folder there if it doesn't exist yet, then drag the **`DefiladeSE`** folder (from `mods/DefiladeSE` in this download) into it:
   ```text
   ~/Library/Application Support/Godot/app_userdata/Defilade/mods/DefiladeSE/
   ```
   *(To install additional mods such as Cheat Menu, drop their mod folders like `defilade_cheat_menu` into that same `mods/` folder!)*
9. Launch **Defilade** via Steam and press **`fn + F9`** (or **`F9`**) to open the Mod Menu!

---

## Troubleshooting macOS Gatekeeper / Code Signing

- **If macOS blocks the file on first launch:** Open **System Settings → Privacy & Security**, scroll down, click **Open Anyway**, then launch Defilade again.
- **If Apple Silicon still refuses to load the replaced `.dylib` (Hardened Runtime / Library Validation):** Open **Terminal** in your Defilade Steam folder (where `Defilade.app` is located) and run:
  ```bash
  xattr -cr "Defilade.app"
  codesign --force --deep --sign - "Defilade.app"
  ```
- **Diagnostic Logs:** Check `~/Library/Application Support/Godot/app_userdata/Defilade/mods/DefiladeSE/defiladese_native.log` (or `.../Defilade/defiladese_native.log`) and `defiladese_runtime.log`.

## Uninstallation
- Delete `mods/DefiladeSE` from `~/Library/Application Support/Godot/app_userdata/Defilade/mods/`.
- Inside `Defilade.app/Contents/Frameworks/`, delete `libsentry.macos.release.dylib` and rename `libsentry_orig.macos.release.dylib` back (or run **Steam → Properties → Installed Files → Verify integrity of game files**).
