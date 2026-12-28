# ManyCoreFix

**Stops old PC games crashing on CPUs with lots of cores and threads.**

Many games from roughly 2005–2014 were written for 2–4 core CPUs. On a modern 12, 16, 24 or 32-thread CPU they crash on launch, on the first loading screen, or when you start a new game. The usual workaround is limiting cores in Task Manager or with a `start /affinity` shortcut, but that has to be redone every launch and Steam's Play button skips it.

> [!IMPORTANT]
> **ManyCoreFix only fixes the multi-core / thread-count crash.** It does not fix any of a game's other modern-PC bugs. Assassin's Creed (AC1), Prototype and Prototype 2 have more problems than that, so use their dedicated fix instead:
>
> | Game | Use this instead |
> |---|---|
> | Assassin's Creed: Director's Cut | [AC1 Modern Fix](../README.md) (this repo) |
> | Prototype (2009) | [Prototype Modern Fix](https://github.com/meanderpaul/Prototype-ModernFix) |
> | Prototype 2 (2012) | [Prototype 2 Modern Fix](https://github.com/meanderpaul/Prototype2-ModernFix) |
>
> Don't install ManyCoreFix in a game that has one of those.

ManyCoreFix is a tiny plugin, grown out of [AC1AffinityFix](HOW-IT-WORKS.md), that applies the fix from inside the game on every launch:

1. **Limits the game to `MaxCPUs` threads** (CPU affinity).
2. **Makes the game see only `MaxCPUs` CPUs** (`SpoofCPUCount=1`). Some games crash just from *counting* too many CPUs, even when limited. ManyCoreFix makes `GetSystemInfo`, `GetNativeSystemInfo`, `GetActiveProcessorCount` and `GetMaximumProcessorCount` report the lower number to the game.
   - Since 1.1 this reaches the game's **own DLLs** too (`PatchDLLs=1`), not just its exe. Many engines count CPUs inside a DLL (Prototype's `prototypeenginef.dll`, for example). ManyCoreFix patches every DLL loaded from the game folder or a folder inside it, catches DLLs the game loads later, and also covers code that looks the functions up at runtime with `GetProcAddress`. `ExtraDLLs` adds DLLs from anywhere else.

It changes no game files, and it has its own Windows test program (see [`tests/`](../tests) and [Building](BUILDING.md)).

## Install

### Easiest: the installer

Run **`ManyCoreFix-Setup.exe`**, pick the game's .exe, choose how many CPU threads it may use (start with 8), and click Install. It works out whether the game is 32-bit or 64-bit, downloads the matching Ultimate ASI Loader from its official GitHub release (hash-checked), and puts everything in the game folder. Windows may say "Windows protected your PC" because it isn't code-signed yet: click **More info → Run anyway**.

To try a different number, run it again. To remove it, uninstall **ManyCoreFix** from Windows Settings → Apps → Installed apps (that removes it from every game you installed it to).

### By hand


1. Find out whether the game is **32-bit or 64-bit**. Most games before about 2012 are 32-bit; PCGamingWiki lists it under "API".
2. Get **Ultimate ASI Loader** from [ThirteenAG's releases](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases): `Ultimate-ASI-Loader.zip` for 32-bit games, `Ultimate-ASI-Loader_x64.zip` for 64-bit games. Put `dinput8.dll` next to the game's exe.
3. Make a `scripts` folder next to the game's exe.
4. Copy into `scripts`:
   - 32-bit game: `ManyCoreFix.asi` and `ManyCoreFix.ini`
   - 64-bit game: `ManyCoreFix64.asi`, and `ManyCoreFix.ini` renamed to `ManyCoreFix64.ini`
5. Start the game. A `ManyCoreFix.log` (or `ManyCoreFix64.log`) should appear in `scripts`.

**No log file?** The loader isn't being loaded. Rename `dinput8.dll` to another name the loader supports that the game uses, such as `version.dll`, `winmm.dll`, `dsound.dll` or `d3d9.dll`, and try again.

## Settings (`ManyCoreFix.ini`)

| Setting | Default | What it does |
|---|---|---|
| `Enabled` | 1 | 0 turns the plugin off |
| `MaxCPUs` | 8 | Threads the game may use. Still crashing? Try 4, then 2 |
| `SpoofCPUCount` | 1 | Make the game see only `MaxCPUs` CPUs |
| `PatchDLLs` | 1 | 1 = the spoof also reaches every DLL in the game folder, including ones loaded later. 0 = exe only (1.0 behaviour) |
| `ExtraDLLs` | *(empty)* | More DLLs to patch by file name, comma-separated, e.g. `engine.dll,physics.dll` |
| `Log` | 1 | Write a log each launch |

## Games to try it on

**None of these have been tested with ManyCoreFix yet.** They're games with documented many-core crashes. If you try one, please [open an issue](https://github.com/meanderpaul/AC1-ModernFix/issues/new) saying whether it worked, with your CPU, the `MaxCPUs` you used and your log file. Confirmed games get their own one-click installer.

| Game | Reported problem | Suggested start |
|---|---|---|
| Prototype (2009) | Use [Prototype Modern Fix](https://github.com/meanderpaul/Prototype-ModernFix) instead: it fixes this crash and the game's other modern-PC bugs | — |
| Prototype 2 (2012) | Use [Prototype 2 Modern Fix](https://github.com/meanderpaul/Prototype2-ModernFix) instead | — |
| Far Cry 2 | Won't launch on high-core CPUs | `MaxCPUs=8` |
| Far Cry 3 | Won't launch on high-core CPUs | `MaxCPUs=8` |
| Rocksmith 2014 Remastered | Won't launch on high-core CPUs | `MaxCPUs=8` |
| Medal of Honor: Airborne | Crashes at 32 threads | `MaxCPUs=16` |
| Child of Light | Crashes with more than 16 threads, even when limited (needs `SpoofCPUCount=1`) | `MaxCPUs=8` |
| Fallout 3 | Freezes and crashes with more than 2 cores. The usual fix is `bUseThreadedAI=1` + `iNumHWThreads=2` in `fallout.ini` | `MaxCPUs=2` |

## Limits

- **CPU count only.** ManyCoreFix does nothing about a game's other bugs (controllers, frame rate, dead online servers, resolution). Use a game's dedicated fix where there is one (see the top of this page).
- The spoof covers the exe and the DLLs in the game folder (plus `ExtraDLLs`). A game that reads the CPU count through `GetLogicalProcessorInformation`, CPUID, or a DLL outside the game folder that isn't in `ExtraDLLs` still sees the real number. The affinity limit still applies.
- A DLL that counts CPUs while it is first loading (in its own startup code, before Ultimate ASI Loader loads plugins) sees the real number.
- Some anti-cheat systems block injected plugins. Don't use it in online games.
