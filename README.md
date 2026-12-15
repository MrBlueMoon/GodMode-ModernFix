# God Mode (2013) Modern Windows Fix

Fixes all three issues that break God Mode (Old School Games) on modern multi-core Windows 10/11 PCs without changing Windows settings or msconfig:

1. **Startup Crash (`0xC0000005` on high-core CPUs):** Fixed by `dinput8.dll` proxy, which caps `GetSystemInfo`, `GetNativeSystemInfo`, `GetProcessAffinityMask`, and process affinity to 4 cores (`0x0F`).
2. **Map Loading Crash (`No mem left in dl alloc` on Medium/High textures):** Fixed by enabling 4GB Large Address Aware on an unwrapped `GodMode.exe` + 32-bit DXVK (`d3d9.dll` + `dxvk.conf`).
3. **33/45 FPS Lock:** Unlocked via `LockFps = 0` in `game.cfg`.

## Quick Install (Low Textures Only - No Unpacking)
1. Copy `dinput8.dll`, `dxvk.conf`, `Apply_Fix.bat`, and `apply_fix.ps1` into `<Steam>\steamapps\common\GodMode\bin\`.
2. (Recommended) Grab 32-bit `x32\d3d9.dll` from [DXVK Releases](https://github.com/doitsujin/dxvk/releases) if not already bundled, and place it in `GodMode\bin\`.
3. Double-click `Apply_Fix.bat`.

## Full Install (Medium & High Textures)
1. Download [Steamless](https://github.com/atom0s/Steamless/releases) and unwrap your own `GodMode\bin\GodMode.exe` (this creates `GodMode.exe.unpacked.exe` in `GodMode\bin\`).
2. Copy the fix files into `GodMode\bin\` and double-click `Apply_Fix.bat`.
   - The script automatically backs up the original `GodMode.exe`, swaps in the unwrapped EXE, enables 4GB Large Address Aware, and unlocks FPS in `game.cfg`.

## Rebuild `dinput8.dll` from Source
Open an **x86 Native Tools Command Prompt for VS** inside `src\` and run:

    cl /nologo /O2 /LD /MT dinput8_proxy.c /Fe:dinput8.dll

## Optional: Silence DXVK Log
In Steam -> God Mode -> Properties -> Launch Options:

    DXVK_LOG_LEVEL=none %command%
