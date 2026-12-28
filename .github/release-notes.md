Fixes Assassin's Creed: Director's Cut crashing on launch on modern many-core CPUs, and gets Xbox One / Series controllers working.

### Easiest: the one-click installer

Download **AC1ModernFix-Setup** below, unzip it, and run `AC1ModernFix-Setup.exe`. It:
- finds your Steam or GOG copy of the game
- checks your game exe is one EaglePatch supports
- downloads **Ultimate ASI Loader** (ThirteenAG) and **EaglePatch** (Sergeanur) from their official GitHub releases and checks their hashes
- installs **AC1AffinityFix** (the many-core CPU crash fix)
- installs the DirectX controller runtime if `xinput1_3.dll` is missing
- adds AC1 Modern Fix to Windows' Installed apps, so it uninstalls cleanly

Windows may show "Windows protected your PC" because the installer isn't code-signed yet. Click **More info → Run anyway**.

### Manual install

**AC1AffinityFix** zip: the plugin (32-bit, 2.5 KB, imports only kernel32), its ini and `install.bat`. You also need EaglePatch and Ultimate ASI Loader; follow the [install guide](https://github.com/meanderpaul/AC1-ModernFix/blob/main/docs/INSTALL.md).

Watch the fix in action: [Meanderpaul_gaming on YouTube](https://www.youtube.com/@meanderpaul_gaming/shorts)

### ManyCoreFix 1.1 (beta)

The **ManyCoreFix** zip and **ManyCoreFix-Setup** are the general many-core crash fix for other old games.

> **ManyCoreFix only fixes the multi-core / thread-count crash.** It does not fix any other modern-PC bug in a game. For Assassin's Creed use AC1 Modern Fix above; for Prototype and Prototype 2 use [Prototype Modern Fix](https://github.com/meanderpaul/Prototype-ModernFix) and [Prototype 2 Modern Fix](https://github.com/meanderpaul/Prototype2-ModernFix). Don't install ManyCoreFix in the same game as one of those.

New in 1.1:
- `SpoofCPUCount` now reaches the game's own DLLs (every DLL in the game folder, including ones loaded later, and runtime `GetProcAddress` lookups), not just the exe. Engines that count CPUs in a DLL, like Prototype's `prototypeenginef.dll`, now see `MaxCPUs` too.
- New settings: `PatchDLLs` (1 = on, 0 = exe only, as in 1.0) and `ExtraDLLs` (more DLLs to patch by name).
