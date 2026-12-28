/* ManyCoreFixTestDll.dll - stands in for a game's engine DLL (like Prototype's prototypeenginef.dll)
   in ManyCoreFixTest. It imports GetSystemInfo itself, so ManyCoreFix has to patch this DLL's
   import table, not just the exe's. Built twice: one copy is loaded before the plugin (like a DLL
   the exe links to), one after it (like a DLL the game loads later).
   No C runtime. Copyright (c) 2026 Meanderpaul_gaming. MIT License. */

typedef int BOOL; typedef unsigned long DWORD; typedef unsigned short WORD; typedef __SIZE_TYPE__ SIZE_T;
typedef SIZE_T DWORD_PTR; typedef void *LPVOID, *HMODULE; typedef __WCHAR_TYPE__ WCHAR;
#define WINAPI __stdcall
#define IMP __declspec(dllimport)
typedef struct {
    WORD wProcessorArchitecture, wReserved; DWORD dwPageSize;
    LPVOID lpMinimumApplicationAddress, lpMaximumApplicationAddress; DWORD_PTR dwActiveProcessorMask;
    DWORD dwNumberOfProcessors, dwProcessorType, dwAllocationGranularity; WORD wProcessorLevel, wProcessorRevision;
} SYSTEM_INFO;
IMP void WINAPI GetSystemInfo(SYSTEM_INFO *);
IMP HMODULE WINAPI GetModuleHandleW(const WCHAR *);
IMP void *WINAPI GetProcAddress(HMODULE, const char *);

/* CPU count this DLL sees through its import table */
__declspec(dllexport) DWORD TestCpuCount(void) { SYSTEM_INFO si; GetSystemInfo(&si); return si.dwNumberOfProcessors; }

/* CPU count this DLL sees when it looks GetSystemInfo up at runtime */
__declspec(dllexport) DWORD TestCpuCountDynamic(void) {
    SYSTEM_INFO si; void(WINAPI * f)(SYSTEM_INFO *) = (void(WINAPI *)(SYSTEM_INFO *))GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetSystemInfo");
    if (!f) return 0;
    f(&si); return si.dwNumberOfProcessors;
}

BOOL WINAPI DllMain(LPVOID inst, DWORD reason, LPVOID reserved) { (void)inst; (void)reason; (void)reserved; return 1; }
