# ⚡ God Mode (2013) — Modern Windows Fix

**Finally, a proper fix for *God Mode* on modern PCs.**

If you're one of the people lucky enough to still have *God Mode* (2013) in your Steam library after it was delisted, you already know the pain: it's a ridiculously fun, chaotic co-op/arcade shooter—and it's not even *that* old—yet trying to launch it on Windows 10/11 with a modern multi-core CPU is a nightmare.

For years, the only workaround was diving into `msconfig`, manually crippling your CPU core count, rebooting your entire PC just to play one game, and then undoing it all afterward. **No more.** You don't have to touch a single Windows system setting anymore. Drop these files in, run the installer, and jump straight back into the Underworld at full speed.

---

## 🛠️ What This Fix Solves

1. **Instant Startup Crash (`0xC0000005` on high-core CPUs):**
   * *God Mode*'s engine chokes when it detects too many CPU threads. The included `dinput8.dll` proxy automatically caps the game's process affinity and reported core count (`GetSystemInfo`, `GetNativeSystemInfo`, `GetProcessAffinityMask`) to **4 cores**—for this game only, without touching Windows.
2. **Map Loading Crash (`No mem left in dl alloc` on Medium/High Textures):**
   * The original 32-bit executable is capped at 2 GB of virtual memory, which modern Windows 11 + GPU drivers quickly exhaust when loading maps. Unwrapping `GodMode.exe` and enabling the **4 GB Large Address Aware (LAA)** flag—paired with 32-bit **DXVK**—gives the game the headroom it needs to run Medium and High textures smoothly.
3. **33 / 45 FPS Framerate Lock:**
   * Automatically unlocks the framerate by setting `LockFps = 0` in `game.cfg`.

---

## 📦 Installation Guide

First, locate your game's `bin` folder:
* In Steam, right-click **God Mode** → **Manage** → **Browse local files**, then open the **`bin`** folder.
* *(Usually `...\steamapps\common\GodMode\bin\`)*

---

### Option A: Full Install (Recommended — Medium & High Textures + Uncapped FPS)

Because Steam's DRM wrapper (`SteamStub`) rejects direct 4 GB memory patches with `Application load error 3:0000065432`, you need to unwrap your own `GodMode.exe` first. It takes about 30 seconds:

1. **Download the Fix:**
   * Go to the **Releases** section on the right side of this page and download the latest `GodMode_ModernFix.zip`. Extract it somewhere easy to reach (like your Desktop).
2. **Unwrap your `GodMode.exe` with Steamless:**
   * Download the latest release of [Steamless](https://github.com/atom0s/Steamless/releases) and extract it.
   * Run `Steamless.exe`.
   * Click the **`...`** button next to *File to Unpack* and select `GodMode.exe` inside your `GodMode\bin\` folder.
   * Leave all settings at their defaults and click **Unpack File**.
   * This creates a new file called `GodMode.exe.unpacked.exe` inside `GodMode\bin\`. *(Don't rename it manually—the installer handles that for you.)*
3. **Get 32-bit DXVK (`d3d9.dll`) *(if not already included in your zip)*:**
   * Download the latest `dxvk-*.tar.gz` from [DXVK Releases](https://github.com/doitsujin/dxvk/releases).
   * Open it (7-Zip or WinRAR) and extract **only** `x32\d3d9.dll` (make sure it's **`x32`**, not `x64`!) into your `GodMode\bin\` folder.
4. **Copy the Fix & Run the Installer:**
   * Copy `dinput8.dll`, `dxvk.conf`, `Apply_Fix.bat`, and `apply_fix.ps1` from `GodMode_ModernFix` into your `GodMode\bin\` folder.
   * Double-click **`Apply_Fix.bat`**.
   * The script will automatically:
     * Back up your original `GodMode.exe` → `GodMode.exe.bak` and `game.cfg` → `game.cfg.bak`.
     * Swap in `GodMode.exe.unpacked.exe` and enable **4 GB Large Address Aware**.
     * Add `LockFps = 0` to `game.cfg`.
5. **Play!**
   * Launch **God Mode** normally through Steam. Set your textures to **Medium** or **High** and enjoy!

---

### Option B: Quick Install (Low Textures Only — No Unpacking)

If you don't want to use Steamless and just want the game to boot and play without touching `GodMode.exe`:

1. Download and extract `GodMode_ModernFix.zip` from **Releases**.
2. Copy `dinput8.dll`, `dxvk.conf`, `Apply_Fix.bat`, and `apply_fix.ps1` into your `GodMode\bin\` folder.
3. *(Recommended)* Place 32-bit `x32\d3d9.dll` from [DXVK Releases](https://github.com/doitsujin/dxvk/releases) into `GodMode\bin\`.
4. Double-click **`Apply_Fix.bat`**.
   * The script will detect that `GodMode.exe` is still packed and safely skip the 4 GB patch so Steam doesn't throw an error.
5. Launch the game through Steam and set **Texture Quality** to **Low** in the in-game Options menu before starting a match.

---

## ⚙️ Optional Tweaks

### Silence the DXVK Log File
DXVK creates a `GodMode_d3d9.log` file in `bin\` each time you play. To disable it:
* In Steam, right-click **God Mode** → **Properties** → **General** → **Launch Options** and paste:
```text
DXVK_LOG_LEVEL=none %command%
```

### Frame Pacing / FPS Cap (`dxvk.conf`)
Open `dxvk.conf` in Notepad to adjust how the unlocked framerate behaves:
* **Tear-free V-Sync (60 Hz / monitor refresh):** set `d3d9.presentInterval = 1` and `d3d9.maxFrameLatency = 1`.
* **Custom FPS cap (e.g., 120 FPS):** set `d3d9.presentInterval = 0` and `d3d9.maxFrameRate = 120`.

---

## 🔧 Building `dinput8.dll` from Source

The full C source code is included in `src/dinput8_proxy.c` so anyone can inspect or compile it themselves.
Open an **x86 Native Tools Command Prompt for VS** inside `src\` and run:

```bat
cl /nologo /O2 /LD /MT dinput8_proxy.c /Fe:dinput8.dll
```
