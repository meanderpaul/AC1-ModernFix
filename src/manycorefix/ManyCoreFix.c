/* ManyCoreFix.asi - stops old PC games crashing on CPUs with lots of cores/threads.
   Loaded by Ultimate ASI Loader. Works in 32-bit and 64-bit games (build both).

   1. Limits the game to MaxCPUs logical CPUs (SetProcessAffinityMask), like AC1AffinityFix.
   2. Optionally makes the game *see* only MaxCPUs CPUs, for games that crash just from counting
      too many: GetSystemInfo, GetNativeSystemInfo, GetActiveProcessorCount and
      GetMaximumProcessorCount report at most MaxCPUs. This is done by patching import tables in
      memory, in the game exe and (PatchDLLs=1) in every DLL loaded from the game folder, including
      DLLs the game loads later, so engine DLLs such as Prototype's prototypeenginef.dll see the
      lower number too. ExtraDLLs names more DLLs to patch.
   ManyCoreFix only fixes the CPU core/thread count problem. Games with their own dedicated fix
   (Assassin's Creed: AC1 Modern Fix; Prototype: Prototype Modern Fix) should use that instead.
   Settings: ManyCoreFix.ini next to the .asi. Optional log: ManyCoreFix.log next to the .asi.

   No C runtime, no Windows SDK. Copyright (c) 2026 Meanderpaul_gaming. MIT License. */

#define FIX_NAME "ManyCoreFix"
#define FIX_VERSION "1.1"
#define FIX_SECTION L"ManyCoreFix"
#define FIX_NET 0
#define FIX_INPUT 0
#include "../common/fixcore.h"

BOOL WINAPI DllMain(HMODULE inst, DWORD reason, void *reserved) {
    static const FIXDEFAULTS def = { 8, 1, 1, 1, 0, 0, 0 };   /* MaxCPUs, SpoofCPUCount, PatchDLLs, Log */
    (void)reserved;
    if (reason == 1 /* DLL_PROCESS_ATTACH */) { DisableThreadLibraryCalls(inst); fix_start(inst, &def); }
    return 1;
}
