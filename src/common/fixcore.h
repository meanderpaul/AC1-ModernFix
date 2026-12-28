/* fixcore.h - the shared hook engine behind Meanderpaul_gaming's .asi fixes.

   Include it once from a fix's .c file, after defining:
     FIX_NAME     "ManyCoreFix"   name used in the log
     FIX_SECTION  L"ManyCoreFix"  ini section
     FIX_NET      1 or 0          build the port 27015 / offline (dead ad server) hooks
     FIX_INPUT    1 or 0          build the DirectInput device filter
   then call fix_start(hinstDLL, &defaults) from DllMain.

   How it works (no game file is ever changed on disk):
   - Limits the process to MaxCPUs logical CPUs (SetProcessAffinityMask).
   - Patches import address tables (IATs) in memory, matching each entry by the address it points
     at, so it doesn't matter which DLL name or ordinal a module imports a function through.
     It patches the game exe, every DLL loaded from the game folder (or its subfolders), and any
     DLL named in ExtraDLLs. LoadLibrary* and GetProcAddress are hooked in those modules too, so a
     DLL the game loads later is patched as soon as it loads, and a function looked up at runtime
     gets the hook as well.
   - CPU hooks: GetSystemInfo, GetNativeSystemInfo, GetActiveProcessorCount and
     GetMaximumProcessorCount report at most MaxCPUs.
   - Net hooks (FIX_NET): connect / WSAConnect / sendto to a blocked local port behave as if nothing
     were listening there; OfflineMode makes internet look unplugged to the game (DNS lookups fail
     straight away, outside connections are refused, WinINet / WinHTTP / URLMon downloads fail).
   - Input hooks (FIX_INPUT): DirectInput only reports keyboards, mice and game controllers, and
     refuses to open anything else (media keys, "HID-compliant consumer control device", etc.).

   No C runtime, no Windows SDK; imports kernel32.dll only (other DLLs are looked up at runtime).
   Copyright (c) 2026 Meanderpaul_gaming. MIT License. */

typedef int BOOL; typedef long LONG; typedef unsigned long DWORD; typedef unsigned short WORD;
typedef unsigned char BYTE; typedef unsigned int UINT; typedef __WCHAR_TYPE__ WCHAR;
typedef __SIZE_TYPE__ SIZE_T; typedef SIZE_T DWORD_PTR; typedef long HRESULT;
typedef void *HANDLE, *HMODULE, *LPVOID; typedef const WCHAR *LPCWSTR;
#define WINAPI __stdcall
#define IMP __declspec(dllimport)

typedef struct {
    WORD wProcessorArchitecture, wReserved; DWORD dwPageSize;
    LPVOID lpMinimumApplicationAddress, lpMaximumApplicationAddress; DWORD_PTR dwActiveProcessorMask;
    DWORD dwNumberOfProcessors, dwProcessorType, dwAllocationGranularity; WORD wProcessorLevel, wProcessorRevision;
} SYSTEM_INFO;

IMP HMODULE WINAPI GetModuleHandleW(LPCWSTR);
IMP DWORD WINAPI GetModuleFileNameW(HMODULE, WCHAR *, DWORD);
IMP void *WINAPI GetProcAddress(HMODULE, const char *);
IMP UINT WINAPI GetPrivateProfileIntW(LPCWSTR, LPCWSTR, int, LPCWSTR);
IMP DWORD WINAPI GetPrivateProfileStringW(LPCWSTR, LPCWSTR, LPCWSTR, WCHAR *, DWORD, LPCWSTR);
IMP HANDLE WINAPI GetCurrentProcess(void);
IMP BOOL WINAPI GetProcessAffinityMask(HANDLE, DWORD_PTR *, DWORD_PTR *);
IMP BOOL WINAPI SetProcessAffinityMask(HANDLE, DWORD_PTR);
IMP BOOL WINAPI VirtualProtect(LPVOID, SIZE_T, DWORD, DWORD *);
IMP BOOL WINAPI DisableThreadLibraryCalls(HMODULE);
IMP HANDLE WINAPI CreateFileW(LPCWSTR, DWORD, DWORD, LPVOID, DWORD, DWORD, HANDLE);
IMP BOOL WINAPI WriteFile(HANDLE, const void *, DWORD, DWORD *, LPVOID);
IMP BOOL WINAPI CloseHandle(HANDLE);
IMP void WINAPI GetSystemInfo(SYSTEM_INFO *);
IMP void WINAPI GetNativeSystemInfo(SYSTEM_INFO *);
IMP DWORD WINAPI GetActiveProcessorCount(WORD);
IMP DWORD WINAPI GetMaximumProcessorCount(WORD);
IMP HMODULE WINAPI LoadLibraryA(const char *);
IMP HMODULE WINAPI LoadLibraryW(LPCWSTR);
IMP HMODULE WINAPI LoadLibraryExA(const char *, HANDLE, DWORD);
IMP HMODULE WINAPI LoadLibraryExW(LPCWSTR, HANDLE, DWORD);
IMP BOOL WINAPI K32EnumProcessModules(HANDLE, HMODULE *, DWORD, DWORD *);
IMP void WINAPI SetLastError(DWORD);
IMP DWORD WINAPI GetLastError(void);
IMP void WINAPI Sleep(DWORD);

#ifndef FIX_NET
#define FIX_NET 0
#endif
#ifndef FIX_INPUT
#define FIX_INPUT 0
#endif

#define MAXP 520
#define G_LOAD 1        /* LoadLibrary* / GetProcAddress: always on while patching */
#define G_CPU 2
#define G_PORT 4
#define G_NET 8
#define G_INPUT 16

/* Defaults for settings missing from the ini. */
typedef struct {
    int maxCpus, spoof, patchDlls, log;
    int blockPort, offline, inputFilter;   /* used only when FIX_NET / FIX_INPUT are built */
} FIXDEFAULTS;

static DWORD g_max = 0xFFFFFFFFul;     /* CPU count the game may see */
static DWORD_PTR g_mask;               /* affinity mask applied, 0 if unchanged */
static HANDLE g_log;
static int g_logLines;
static int g_groups;                   /* G_* bits that are on */
static int g_patchDlls = 1;
static HMODULE g_self;
static WCHAR g_gameDir[MAXP]; static DWORD g_gameDirLen;   /* lowercase, ends in '\' */
static WCHAR g_extra[1024];            /* ExtraDLLs list, lowercase */
static WCHAR g_netSkip[512];           /* modules the net hooks leave alone, lowercase */
static volatile long g_lock, g_dirty;
#if FIX_NET
static int g_blockPort = 27015, g_offline = 1;
#endif
#if FIX_INPUT
static int g_inputFilter = 1;
#endif

/* ---------------- small helpers (no CRT) ---------------- */
static WCHAR lw(WCHAR c) { return (c >= 'A' && c <= 'Z') ? (WCHAR)(c + 32) : c; }
static char lc(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static int str_ieq(const char *a, const char *b) { while (*a && lc(*a) == lc(*b)) { a++; b++; } return !*a && !*b; }
static const char *next_str(const char *d) { while (*d) d++; return d + 1; }
static void wlower(WCHAR *s) { for (; *s; s++) *s = lw(*s); }
static const WCHAR *wbase(const WCHAR *p) { const WCHAR *b = p; for (; *p; p++) if (*p == '\\' || *p == '/') b = p + 1; return b; }

/* Is `name` (lowercase) in a comma/semicolon separated, lowercase list? */
static int in_list(const WCHAR *list, const WCHAR *name) {
    while (*list) {
        const WCHAR *n = name;
        while (*list == ' ' || *list == ',' || *list == ';') list++;
        if (!*list) break;
        while (*list && *list != ',' && *list != ';' && *n == *list) { n++; list++; }
        while (*list == ' ') list++;
        if (!*n && (!*list || *list == ',' || *list == ';')) return 1;
        while (*list && *list != ',' && *list != ';') list++;
    }
    return 0;
}

/* ---------------- log: one WriteFile per line, so threads don't interleave ---------------- */
typedef struct { char b[600]; int n; } LINE;
static void ls(LINE *l, const char *s) { while (*s && l->n < 590) l->b[l->n++] = *s++; }
static void lws(LINE *l, const WCHAR *s) { while (*s && l->n < 590) { WCHAR c = *s++; l->b[l->n++] = (c >= 32 && c < 127) ? (char)c : '?'; } }
static void lu(LINE *l, SIZE_T v) { char t[24]; int i = 23; t[i] = 0; do { t[--i] = (char)('0' + (int)(v % 10)); v /= 10; } while (v && i); ls(l, t + i); }
static void lx(LINE *l, SIZE_T v) {
    static const char d[] = "0123456789ABCDEF"; char t[24]; int i = 23; t[i] = 0;
    do { t[--i] = d[v & 15]; v >>= 4; } while (v && i > 2);
    t[--i] = 'x'; t[--i] = '0'; ls(l, t + i);
}
static int lbegin(LINE *l) { l->n = 0; return g_log && g_logLines < 400; }
static void lend(LINE *l) {
    DWORD w;
    if (!g_log || g_logLines >= 400) return;
    l->b[l->n++] = '\r'; l->b[l->n++] = '\n';
    WriteFile(g_log, l->b, (DWORD)l->n, &w, 0);
    if (++g_logLines == 400) WriteFile(g_log, "(log limit reached)\r\n", 21, &w, 0);
}
static void log1(const char *s) { LINE l; if (lbegin(&l)) { ls(&l, s); lend(&l); } }

/* ---------------- hook table ---------------- */
typedef struct {
    const char *dlls;   /* exporting DLL base names, "\0"-separated, ends in "\0\0" */
    const char *name;   /* export name */
    void *hook;
    int group;          /* G_* bits; the hook is live if any of them is on */
    int nreal;
    void *real[6];      /* every address this export was found at (kernel32 + kernelbase, proxies...) */
} HOOK;

#define K32 "kernel32.dll\0kernelbase.dll\0"
static void *WINAPI hook_GetProcAddress(HMODULE, const char *);
static HMODULE WINAPI hook_LoadLibraryA(const char *);
static HMODULE WINAPI hook_LoadLibraryW(LPCWSTR);
static HMODULE WINAPI hook_LoadLibraryExA(const char *, HANDLE, DWORD);
static HMODULE WINAPI hook_LoadLibraryExW(LPCWSTR, HANDLE, DWORD);
static void WINAPI hook_GetSystemInfo(SYSTEM_INFO *);
static void WINAPI hook_GetNativeSystemInfo(SYSTEM_INFO *);
static DWORD WINAPI hook_GetActiveProcessorCount(WORD);
static DWORD WINAPI hook_GetMaximumProcessorCount(WORD);
#if FIX_NET
#define WS "ws2_32.dll\0wsock32.dll\0"
static int WINAPI hook_connect(SIZE_T, const BYTE *, int);
static int WINAPI hook_WSAConnect(SIZE_T, const BYTE *, int, void *, void *, void *, void *);
static int WINAPI hook_sendto(SIZE_T, const char *, int, int, const BYTE *, int);
static void *WINAPI hook_gethostbyname(const char *);
static int WINAPI hook_getaddrinfo(const char *, const char *, const void *, void **);
static int WINAPI hook_GetAddrInfoW(LPCWSTR, LPCWSTR, const void *, void **);
static void *WINAPI hook_InternetOpenUrlA(void *, const char *, const char *, DWORD, DWORD, DWORD_PTR);
static void *WINAPI hook_InternetOpenUrlW(void *, LPCWSTR, LPCWSTR, DWORD, DWORD, DWORD_PTR);
static void *WINAPI hook_InternetConnectA(void *, const char *, WORD, const char *, const char *, DWORD, DWORD, DWORD_PTR);
static void *WINAPI hook_InternetConnectW(void *, LPCWSTR, WORD, LPCWSTR, LPCWSTR, DWORD, DWORD, DWORD_PTR);
static void *WINAPI hook_WinHttpConnect(void *, LPCWSTR, WORD, DWORD);
static HRESULT WINAPI hook_URLDownloadToFileA(void *, const char *, const char *, DWORD, void *);
static HRESULT WINAPI hook_URLDownloadToFileW(void *, LPCWSTR, LPCWSTR, DWORD, void *);
#endif
#if FIX_INPUT
static HRESULT WINAPI hook_DirectInput8Create(HMODULE, DWORD, const DWORD *, void **, void *);
#endif

enum {
    H_GetProcAddress, H_LoadLibraryA, H_LoadLibraryW, H_LoadLibraryExA, H_LoadLibraryExW,
    H_GetSystemInfo, H_GetNativeSystemInfo, H_GetActiveProcessorCount, H_GetMaximumProcessorCount,
#if FIX_NET
    H_connect, H_WSAConnect, H_sendto, H_gethostbyname, H_getaddrinfo, H_GetAddrInfoW,
    H_InternetOpenUrlA, H_InternetOpenUrlW, H_InternetConnectA, H_InternetConnectW, H_WinHttpConnect,
    H_URLDownloadToFileA, H_URLDownloadToFileW,
#endif
#if FIX_INPUT
    H_DirectInput8Create,
#endif
    NHOOKS
};
static HOOK g_hooks[NHOOKS] = {
    { K32, "GetProcAddress", (void *)hook_GetProcAddress, G_LOAD, 0, { 0 } },
    { K32, "LoadLibraryA", (void *)hook_LoadLibraryA, G_LOAD, 0, { 0 } },
    { K32, "LoadLibraryW", (void *)hook_LoadLibraryW, G_LOAD, 0, { 0 } },
    { K32, "LoadLibraryExA", (void *)hook_LoadLibraryExA, G_LOAD, 0, { 0 } },
    { K32, "LoadLibraryExW", (void *)hook_LoadLibraryExW, G_LOAD, 0, { 0 } },
    { K32, "GetSystemInfo", (void *)hook_GetSystemInfo, G_CPU, 0, { 0 } },
    { K32, "GetNativeSystemInfo", (void *)hook_GetNativeSystemInfo, G_CPU, 0, { 0 } },
    { K32, "GetActiveProcessorCount", (void *)hook_GetActiveProcessorCount, G_CPU, 0, { 0 } },
    { K32, "GetMaximumProcessorCount", (void *)hook_GetMaximumProcessorCount, G_CPU, 0, { 0 } },
#if FIX_NET
    { WS, "connect", (void *)hook_connect, G_PORT | G_NET, 0, { 0 } },
    { WS, "WSAConnect", (void *)hook_WSAConnect, G_PORT | G_NET, 0, { 0 } },
    { WS, "sendto", (void *)hook_sendto, G_PORT, 0, { 0 } },
    { WS, "gethostbyname", (void *)hook_gethostbyname, G_NET, 0, { 0 } },
    { WS, "getaddrinfo", (void *)hook_getaddrinfo, G_NET, 0, { 0 } },
    { WS, "GetAddrInfoW", (void *)hook_GetAddrInfoW, G_NET, 0, { 0 } },
    { "wininet.dll\0", "InternetOpenUrlA", (void *)hook_InternetOpenUrlA, G_NET, 0, { 0 } },
    { "wininet.dll\0", "InternetOpenUrlW", (void *)hook_InternetOpenUrlW, G_NET, 0, { 0 } },
    { "wininet.dll\0", "InternetConnectA", (void *)hook_InternetConnectA, G_NET, 0, { 0 } },
    { "wininet.dll\0", "InternetConnectW", (void *)hook_InternetConnectW, G_NET, 0, { 0 } },
    { "winhttp.dll\0", "WinHttpConnect", (void *)hook_WinHttpConnect, G_NET, 0, { 0 } },
    { "urlmon.dll\0", "URLDownloadToFileA", (void *)hook_URLDownloadToFileA, G_NET, 0, { 0 } },
    { "urlmon.dll\0", "URLDownloadToFileW", (void *)hook_URLDownloadToFileW, G_NET, 0, { 0 } },
#endif
#if FIX_INPUT
    { "dinput8.dll\0", "DirectInput8Create", (void *)hook_DirectInput8Create, G_INPUT, 0, { 0 } },
#endif
};
#define REAL(id) (g_hooks[id].real[0])
static int live(const HOOK *h) { return (h->group & g_groups) != 0; }

/* ---------------- module scanning ---------------- */
static HMODULE g_mods[1024];
static HMODULE g_done[1024]; static int g_ndone; static int g_doneGen[1024];
static int g_gen;                      /* bumps whenever a new real address is found */

/* Records the address of every live hook's export in every loaded DLL of that name.
   Returns how many new addresses were found. */
static int refresh_reals(HMODULE *mods, int n) {
    WCHAR path[MAXP]; int added = 0, i, h, k;
    for (i = 0; i < n; i++) {
        const WCHAR *b; DWORD len = GetModuleFileNameW(mods[i], path, MAXP);
        if (!len || len >= MAXP) continue;
        b = wbase(path);
        for (h = 0; h < NHOOKS; h++) {
            HOOK *hk = &g_hooks[h]; const char *d; void *p; int known = 0;
            if (!live(hk) || hk->nreal >= 6) continue;
            for (d = hk->dlls; *d; d = next_str(d)) {
                const WCHAR *x = b; const char *y = d;
                while (*x && *y && lw(*x) == (WCHAR)lc(*y)) { x++; y++; }
                if (!*x && !*y) break;
            }
            if (!*d) continue;
            p = GetProcAddress(mods[i], hk->name);
            if (!p || p == hk->hook) continue;
            for (k = 0; k < hk->nreal; k++) if (hk->real[k] == p) known = 1;
            if (!known) { hk->real[hk->nreal] = p; __sync_synchronize(); hk->nreal++; added++; }
        }
    }
    return added;
}

/* Replaces matching entries in one import address table. */
static int patch_table(void **iat, int groups, const WCHAR *who) {
    int patched = 0, h, k;
    for (; *iat; iat++)
        for (h = 0; h < NHOOKS; h++) {
            HOOK *hk = &g_hooks[h];
            if (!(hk->group & groups) || !live(hk)) continue;
            for (k = 0; k < hk->nreal; k++)
                if (*iat == hk->real[k]) {
                    DWORD old; LINE l;
                    if (VirtualProtect(iat, sizeof(void *), 0x04 /* PAGE_READWRITE */, &old)) {
                        *iat = hk->hook;
                        VirtualProtect(iat, sizeof(void *), old, &old);
                        patched++;
                        if (hk->group != G_LOAD && lbegin(&l)) { ls(&l, "  "); lws(&l, who); ls(&l, ": hooked "); ls(&l, hk->name); lend(&l); }
                    }
                    h = NHOOKS; break;
                }
        }
    return patched;
}

/* Patches a module's normal and delay-load import tables. */
static int patch_module(BYTE *base, int groups, const WCHAR *who) {
    DWORD peoff, rva, *d; BYTE *dirs; int patched = 0;
    if (!base || base[0] != 'M' || base[1] != 'Z') return 0;
    peoff = *(DWORD *)(base + 0x3C);
    if (base[peoff] != 'P' || base[peoff + 1] != 'E') return 0;
    dirs = base + peoff + 24 + (*(WORD *)(base + peoff + 24) == 0x20B ? 112 : 96);  /* DataDirectory */
    if ((rva = *(DWORD *)(dirs + 1 * 8)) != 0)                       /* imports */
        for (d = (DWORD *)(base + rva); d[3]; d += 5)                /* Name != 0 */
            if (d[4]) patched += patch_table((void **)(base + d[4]), groups, who);   /* FirstThunk */
    if ((rva = *(DWORD *)(dirs + 13 * 8)) != 0)                      /* delay imports */
        for (d = (DWORD *)(base + rva); d[1]; d += 8)                /* DllNameRVA != 0 */
            if ((d[0] & 1) && d[3]) patched += patch_table((void **)(base + d[3]), groups, who);   /* RVA-based, IAT */
    return patched;
}

/* Which hook groups apply to a module: the exe, the game folder's DLLs, and ExtraDLLs. */
static int module_groups(HMODULE m, WCHAR *path, const WCHAR **name) {
    DWORD i, len; int inGame;
    *name = L"?";
    if (m == g_self) return 0;
    len = GetModuleFileNameW(m, path, MAXP);
    if (!len || len >= MAXP) return 0;
    wlower(path);
    *name = wbase(path);
    if (m == GetModuleHandleW(0)) return g_groups;
    inGame = len > g_gameDirLen;
    for (i = 0; inGame && i < g_gameDirLen; i++) if (path[i] != g_gameDir[i]) inGame = 0;
    if (!((inGame && g_patchDlls) || in_list(g_extra, *name))) return 0;
    return in_list(g_netSkip, *name) ? (g_groups & ~(G_PORT | G_NET)) : g_groups;
}

static int rescan_locked(int logEach) {
    WCHAR path[MAXP]; DWORD need = 0; int n, i, j, total = 0;
    if (!K32EnumProcessModules(GetCurrentProcess(), g_mods, sizeof g_mods, &need)) return 0;
    n = (int)(need / sizeof(HMODULE)); if (n > 1024) n = 1024;
    if (refresh_reals(g_mods, n)) g_gen++;
    for (i = 0; i < n; i++) {
        const WCHAR *name; int groups, p, found = -1;
        for (j = 0; j < g_ndone; j++) if (g_done[j] == g_mods[i]) { found = j; break; }
        if (found >= 0 && g_doneGen[found] == g_gen) continue;
        groups = module_groups(g_mods[i], path, &name);
        if (found < 0 && g_ndone < 1024) { found = g_ndone++; g_done[found] = g_mods[i]; }
        if (found >= 0) g_doneGen[found] = g_gen;
        if (!groups) continue;
        p = patch_module((BYTE *)g_mods[i], groups, name);
        total += p;
        if (logEach && p) { LINE l; if (lbegin(&l)) { ls(&l, "Patched "); lws(&l, name); ls(&l, " ("); lu(&l, (unsigned)p); ls(&l, " imports)"); lend(&l); } }
    }
    return total;
}

/* Called after anything might have loaded a DLL. Never waits on another thread (the loader lock
   could be held by it), it just leaves a note for the thread that is already scanning. */
static void rescan(int logEach) {
    if (!g_groups) return;
    if (__sync_lock_test_and_set(&g_lock, 1)) { g_dirty = 1; return; }
    do { g_dirty = 0; rescan_locked(logEach); } while (g_dirty);
    __sync_lock_release(&g_lock);
}

/* ---------------- loader hooks ---------------- */
static void *WINAPI hook_GetProcAddress(HMODULE m, const char *n) {
    void *p = GetProcAddress(m, n); int h, k, pass;
    if (!p) return p;
    for (pass = 0; pass < 2; pass++) {
        for (h = 0; h < NHOOKS; h++)
            if (live(&g_hooks[h]))
                for (k = 0; k < g_hooks[h].nreal; k++)
                    if (g_hooks[h].real[k] == p) return g_hooks[h].hook;
        /* not known yet: maybe its DLL was loaded by code we don't watch. Look again once. */
        if (pass || (SIZE_T)n <= 0xFFFF) break;
        for (h = 0; h < NHOOKS && !(live(&g_hooks[h]) && str_ieq(g_hooks[h].name, n)); h++) {}
        if (h == NHOOKS) break;
        { DWORD e = GetLastError(); rescan(1); SetLastError(e); }
    }
    return p;
}
#define AFTER_LOAD(r) do { if (r) { DWORD e_ = GetLastError(); rescan(1); SetLastError(e_); } } while (0)
static HMODULE WINAPI hook_LoadLibraryA(const char *f) { HMODULE r = LoadLibraryA(f); AFTER_LOAD(r); return r; }
static HMODULE WINAPI hook_LoadLibraryW(LPCWSTR f) { HMODULE r = LoadLibraryW(f); AFTER_LOAD(r); return r; }
static HMODULE WINAPI hook_LoadLibraryExA(const char *f, HANDLE h, DWORD fl) { HMODULE r = LoadLibraryExA(f, h, fl); if (!(fl & 0x62)) AFTER_LOAD(r); return r; }
static HMODULE WINAPI hook_LoadLibraryExW(LPCWSTR f, HANDLE h, DWORD fl) { HMODULE r = LoadLibraryExW(f, h, fl); if (!(fl & 0x62)) AFTER_LOAD(r); return r; }
/* 0x62 = LOAD_LIBRARY_AS_DATAFILE | _AS_IMAGE_RESOURCE | _AS_DATAFILE_EXCLUSIVE: not code, nothing to patch */

/* ---------------- CPU hooks ---------------- */
static void clamp(SYSTEM_INFO *si) {
    if (si->dwNumberOfProcessors > g_max) si->dwNumberOfProcessors = g_max;
    if (g_mask) si->dwActiveProcessorMask = g_mask;
}
static void WINAPI hook_GetSystemInfo(SYSTEM_INFO *si) { GetSystemInfo(si); clamp(si); }
static void WINAPI hook_GetNativeSystemInfo(SYSTEM_INFO *si) { GetNativeSystemInfo(si); clamp(si); }
static DWORD WINAPI hook_GetActiveProcessorCount(WORD g) { DWORD n = GetActiveProcessorCount(g); return n > g_max ? g_max : n; }
static DWORD WINAPI hook_GetMaximumProcessorCount(WORD g) { DWORD n = GetMaximumProcessorCount(g); return n > g_max ? g_max : n; }

/* ---------------- net hooks ---------------- */
#if FIX_NET
#define WSAECONNREFUSED 10061
#define WSAENETUNREACH 10051
#define WSAHOST_NOT_FOUND 11001
#define NAME_NOT_RESOLVED 12007        /* ERROR_INTERNET_NAME_NOT_RESOLVED / ERROR_WINHTTP_NAME_NOT_RESOLVED */

/* -1 = not IPv4/IPv6, 1 = this computer (loopback or unspecified), 0 = somewhere else */
static int sa_local(const BYTE *sa, int len, int *port) {
    int i, z = 1; *port = 0;
    if (!sa || len < 2) return -1;
    if (*(const WORD *)sa == 2 && len >= 8) {                     /* AF_INET */
        *port = (sa[2] << 8) | sa[3];
        return sa[4] == 127 || !(sa[4] | sa[5] | sa[6] | sa[7]);
    }
    if (*(const WORD *)sa == 23 && len >= 24) {                   /* AF_INET6 */
        const BYTE *a = sa + 8;
        *port = (sa[2] << 8) | sa[3];
        for (i = 0; i < 10; i++) if (a[i]) z = 0;
        if (z && a[10] == 0xFF && a[11] == 0xFF) return a[12] == 127 || !(a[12] | a[13] | a[14] | a[15]);   /* ::ffff:v4 */
        for (i = 10; i < 15; i++) if (a[i]) z = 0;
        return z && a[15] <= 1;                                   /* :: or ::1 */
    }
    return -1;
}

static void net_log(const char *what, const BYTE *sa, int port, const char *host, const WCHAR *whost) {
    LINE l;
    if (!lbegin(&l)) return;
    ls(&l, what);
    if (sa) { ls(&l, " port "); lu(&l, (unsigned)port); }
    if (host) { ls(&l, " "); ls(&l, host); }
    if (whost) { ls(&l, " "); lws(&l, whost); }
    lend(&l);
}

/* A port on this computer that nothing listens on: bind a UDP socket to any free port, note it,
   close it. Sending there gets "port unreachable", exactly as when 27015 is free. */
static int closed_udp_port(void) {
    static int port;
    typedef SIZE_T(WINAPI * SOCKETF)(int, int, int);
    typedef int(WINAPI * BINDF)(SIZE_T, const BYTE *, int);
    typedef int(WINAPI * NAMEF)(SIZE_T, BYTE *, int *);
    typedef int(WINAPI * CLOSEF)(SIZE_T);
    HMODULE ws = GetModuleHandleW(L"ws2_32.dll");
    if (!port && ws) {
        SOCKETF so = (SOCKETF)GetProcAddress(ws, "socket"); BINDF bi = (BINDF)GetProcAddress(ws, "bind");
        NAMEF gn = (NAMEF)GetProcAddress(ws, "getsockname"); CLOSEF cl = (CLOSEF)GetProcAddress(ws, "closesocket");
        BYTE a[16]; int i, n = 16; SIZE_T s;
        if (so && bi && gn && cl && (s = so(2, 2, 17)) != (SIZE_T)-1) {   /* AF_INET, SOCK_DGRAM, UDP */
            for (i = 0; i < 16; i++) a[i] = 0;
            a[0] = 2; a[4] = 127; a[7] = 1;
            if (bi(s, a, 16) == 0 && gn(s, a, &n) == 0) port = (a[2] << 8) | a[3];
            cl(s);
        }
    }
    return port;
}

static int sock_is_udp(SIZE_T s) {
    typedef int(WINAPI * GSO)(SIZE_T, int, int, char *, int *);
    HMODULE ws = GetModuleHandleW(L"ws2_32.dll");
    GSO g = ws ? (GSO)GetProcAddress(ws, "getsockopt") : 0;
    int t = 0, n = sizeof t;
    return g && g(s, 0xFFFF /* SOL_SOCKET */, 0x1008 /* SO_TYPE */, (char *)&t, &n) == 0 && t == 2;   /* SOCK_DGRAM */
}

/* Decides what happens to a connect/sendto. 0 = let it through (maybe to *alt), else an error code. */
static int net_check(SIZE_T s, const BYTE *sa, int len, BYTE *alt, int *altLen, int isSend) {
    int port, local = sa_local(sa, len, &port), i;
    if (local < 0) return 0;
    if (local == 1 && g_blockPort && port == g_blockPort && (g_groups & G_PORT)) {
        if (isSend || sock_is_udp(s)) {               /* UDP: send it to a closed port instead */
            int cp = closed_udp_port();
            if (cp && len <= 28) {
                for (i = 0; i < len; i++) alt[i] = sa[i];
                alt[2] = (BYTE)(cp >> 8); alt[3] = (BYTE)cp; *altLen = len;
                net_log("Local port in use, redirected UDP", sa, port, 0, 0);
                return 0;
            }
        }
        net_log("Local port in use, refused connection to", sa, port, 0, 0);
        return WSAECONNREFUSED;                        /* TCP: same as nothing listening */
    }
    if (local == 0 && g_offline && (g_groups & G_NET) && !isSend) {
        net_log("Offline: refused connection to internet address,", sa, port, 0, 0);
        return WSAENETUNREACH;
    }
    return 0;
}

typedef int(WINAPI *CONNECTF)(SIZE_T, const BYTE *, int);
typedef int(WINAPI *WSACONNECTF)(SIZE_T, const BYTE *, int, void *, void *, void *, void *);
typedef int(WINAPI *SENDTOF)(SIZE_T, const char *, int, int, const BYTE *, int);
static int WINAPI hook_connect(SIZE_T s, const BYTE *sa, int len) {
    BYTE alt[28]; int altLen = 0, e = net_check(s, sa, len, alt, &altLen, 0);
    if (e) { SetLastError((DWORD)e); return -1; }
    return ((CONNECTF)REAL(H_connect))(s, altLen ? alt : sa, altLen ? altLen : len);
}
static int WINAPI hook_WSAConnect(SIZE_T s, const BYTE *sa, int len, void *a, void *b, void *c, void *d) {
    BYTE alt[28]; int altLen = 0, e = net_check(s, sa, len, alt, &altLen, 0);
    if (e) { SetLastError((DWORD)e); return -1; }
    return ((WSACONNECTF)REAL(H_WSAConnect))(s, altLen ? alt : sa, altLen ? altLen : len, a, b, c, d);
}
static int WINAPI hook_sendto(SIZE_T s, const char *buf, int n, int fl, const BYTE *sa, int len) {
    BYTE alt[28]; int altLen = 0;
    net_check(s, sa, len, alt, &altLen, 1);
    return ((SENDTOF)REAL(H_sendto))(s, buf, n, fl, altLen ? alt : sa, altLen ? altLen : len);
}

/* Names that stay on this computer: no dot ("localhost", the PC's own name), *.localhost,
   numeric IPv4 addresses and anything with ':' (IPv6). */
static int name_local(const char *h, const WCHAR *w) {
    int dot = 0, digitsOnly = 1, n = 0, i; char c, t[11];
    if (!h && !w) return 1;
    for (;; n++) {
        c = h ? h[n] : (char)(w[n] < 128 ? w[n] : 'x');
        if (!c) break;
        if (c == ':') return 1;
        if (c == '.') dot = 1; else if (c < '0' || c > '9') digitsOnly = 0;
    }
    if (!dot || digitsOnly) return 1;
    if (n >= 10) {                                                /* *.localhost */
        for (i = 0; i < 10; i++) t[i] = h ? h[n - 10 + i] : (char)w[n - 10 + i];
        t[10] = 0;
        if (str_ieq(t, ".localhost")) return 1;
    }
    return 0;
}

typedef void *(WINAPI *GHBNF)(const char *);
typedef int(WINAPI *GAIF)(const char *, const char *, const void *, void **);
typedef int(WINAPI *GAIWF)(LPCWSTR, LPCWSTR, const void *, void **);
static void *WINAPI hook_gethostbyname(const char *n) {
    if (g_offline && !name_local(n, 0)) { net_log("Offline: no DNS for", 0, 0, n, 0); SetLastError(WSAHOST_NOT_FOUND); return 0; }
    return ((GHBNF)REAL(H_gethostbyname))(n);
}
static int WINAPI hook_getaddrinfo(const char *n, const char *sv, const void *hi, void **res) {
    if (g_offline && n && !name_local(n, 0)) { net_log("Offline: no DNS for", 0, 0, n, 0); if (res) *res = 0; SetLastError(WSAHOST_NOT_FOUND); return WSAHOST_NOT_FOUND; }
    return ((GAIF)REAL(H_getaddrinfo))(n, sv, hi, res);
}
static int WINAPI hook_GetAddrInfoW(LPCWSTR n, LPCWSTR sv, const void *hi, void **res) {
    if (g_offline && n && !name_local(0, n)) { net_log("Offline: no DNS for", 0, 0, 0, n); if (res) *res = 0; SetLastError(WSAHOST_NOT_FOUND); return WSAHOST_NOT_FOUND; }
    return ((GAIWF)REAL(H_GetAddrInfoW))(n, sv, hi, res);
}
/* WinINet / WinHTTP / URLMon: only patched while OfflineMode is on (group G_NET) */
static void *net_fail(const char *what, const char *a, const WCHAR *w) { net_log(what, 0, 0, a, w); SetLastError(NAME_NOT_RESOLVED); return 0; }
static void *WINAPI hook_InternetOpenUrlA(void *h, const char *u, const char *hd, DWORD n, DWORD f, DWORD_PTR c) { (void)h; (void)hd; (void)n; (void)f; (void)c; return net_fail("Offline: blocked download", u, 0); }
static void *WINAPI hook_InternetOpenUrlW(void *h, LPCWSTR u, LPCWSTR hd, DWORD n, DWORD f, DWORD_PTR c) { (void)h; (void)hd; (void)n; (void)f; (void)c; return net_fail("Offline: blocked download", 0, u); }
static void *WINAPI hook_InternetConnectA(void *h, const char *s, WORD p, const char *u, const char *pw, DWORD sv, DWORD f, DWORD_PTR c) { (void)h; (void)p; (void)u; (void)pw; (void)sv; (void)f; (void)c; return net_fail("Offline: blocked connection to", s, 0); }
static void *WINAPI hook_InternetConnectW(void *h, LPCWSTR s, WORD p, LPCWSTR u, LPCWSTR pw, DWORD sv, DWORD f, DWORD_PTR c) { (void)h; (void)p; (void)u; (void)pw; (void)sv; (void)f; (void)c; return net_fail("Offline: blocked connection to", 0, s); }
static void *WINAPI hook_WinHttpConnect(void *h, LPCWSTR s, WORD p, DWORD r) { (void)h; (void)p; (void)r; return net_fail("Offline: blocked connection to", 0, s); }
static HRESULT WINAPI hook_URLDownloadToFileA(void *c, const char *u, const char *f, DWORD r, void *cb) { (void)c; (void)f; (void)r; (void)cb; net_fail("Offline: blocked download", u, 0); return (HRESULT)0x800C0005L; }
static HRESULT WINAPI hook_URLDownloadToFileW(void *c, LPCWSTR u, LPCWSTR f, DWORD r, void *cb) { (void)c; (void)f; (void)r; (void)cb; net_fail("Offline: blocked download", 0, u); return (HRESULT)0x800C0005L; }
#endif /* FIX_NET */

/* ---------------- DirectInput device filter ---------------- */
#if FIX_INPUT
#include "inputfilter.h"

typedef HRESULT(WINAPI *DI8CREATEF)(HMODULE, DWORD, const DWORD *, void **, void *);
typedef int(WINAPI *ENUMCB)(const BYTE *, void *);
typedef HRESULT(WINAPI *ENUMF)(void *, DWORD, ENUMCB, void *, DWORD);
typedef HRESULT(WINAPI *CREATEDEVF)(void *, const void *, void **, void *);
typedef HRESULT(WINAPI *GETINFOF)(void *, BYTE *);
typedef unsigned long(WINAPI *RELEASEF)(void *);

/* one entry per IDirectInput8 vtable seen (normally one ANSI, one Unicode) */
typedef struct { void **vtbl; int wide; ENUMF en; CREATEDEVF cr; } DIVT;
static DIVT g_divt[4]; static volatile long g_divtLock;

static DIVT *divt_of(void *self) {
    void **v = *(void ***)self; int i;
    for (i = 0; i < 4; i++) if (g_divt[i].vtbl == v) return &g_divt[i];
    return 0;
}

static void log_device(const BYTE *ddi, int allowed) {
    LINE l; DWORD size = *(const DWORD *)ddi; char name[64]; int i;
    if (!lbegin(&l)) return;
    if (size >= 1096) { for (i = 0; i < 63 && ((const WCHAR *)(ddi + 560))[i]; i++) { WCHAR c = ((const WCHAR *)(ddi + 560))[i]; name[i] = (c >= 32 && c < 127) ? (char)c : '?'; } }
    else for (i = 0; i < 63 && ddi[300 + i]; i++) name[i] = (char)ddi[300 + i];
    name[i] = 0;
    ls(&l, allowed ? "  DirectInput device kept: " : "  DirectInput device hidden: "); ls(&l, name);
    ls(&l, " (type "); lx(&l, *(const DWORD *)(ddi + 36));
    if (size == 580 || size == 1100) { ls(&l, ", usage page "); lx(&l, *(const WORD *)(ddi + size - 4)); ls(&l, " usage "); lx(&l, *(const WORD *)(ddi + size - 2)); }
    ls(&l, ")"); lend(&l);
}

typedef struct { ENUMCB cb; void *ref; } ENUMCTX;
static int WINAPI filter_cb(const BYTE *ddi, void *ref) {
    ENUMCTX *c = (ENUMCTX *)ref; int ok = di_device_allowed(ddi);
    log_device(ddi, ok);
    return ok ? c->cb(ddi, c->ref) : 1;   /* 1 = DIENUM_CONTINUE */
}
static HRESULT WINAPI hook_EnumDevices(void *self, DWORD type, ENUMCB cb, void *ref, DWORD flags) {
    DIVT *t = divt_of(self); ENUMCTX c;
    if (!t) return (HRESULT)0x80004005L;
    if (!cb) return t->en(self, type, cb, ref, flags);
    c.cb = cb; c.ref = ref;
    return t->en(self, type, filter_cb, &c, flags);
}
static HRESULT WINAPI hook_CreateDevice(void *self, const void *guid, void **out, void *outer) {
    DIVT *t = divt_of(self); HRESULT r; BYTE info[1100]; void **dv;
    if (!t) return (HRESULT)0x80004005L;
    r = t->cr(self, guid, out, outer);
    if (r < 0 || !out || !*out) return r;
    dv = *(void ***)*out;
    *(DWORD *)info = t->wide ? 1100 : 580;
    if (((GETINFOF)dv[15])(*out, info) >= 0 && !di_device_allowed(info)) {    /* IDirectInputDevice8::GetDeviceInfo */
        log_device(info, 0);
        ((RELEASEF)dv[2])(*out);
        *out = 0;
        return (HRESULT)0x80040154L;                                        /* DIERR_DEVICENOTREG */
    }
    return r;
}

static void wrap_di8(void *obj, int wide) {
    void **v = *(void ***)obj; int i; DWORD old;
    while (__sync_lock_test_and_set(&g_divtLock, 1)) Sleep(0);
    for (i = 0; i < 4 && g_divt[i].vtbl && g_divt[i].vtbl != v; i++) {}
    if (i < 4 && !g_divt[i].vtbl && v[4] != (void *)hook_EnumDevices &&
        VirtualProtect(&v[3], 2 * sizeof(void *), 0x04, &old)) {
        g_divt[i].wide = wide;
        g_divt[i].cr = (CREATEDEVF)v[3];
        g_divt[i].en = (ENUMF)v[4];
        g_divt[i].vtbl = v;
        v[3] = (void *)hook_CreateDevice;    /* IDirectInput8::CreateDevice */
        v[4] = (void *)hook_EnumDevices;     /* IDirectInput8::EnumDevices */
        VirtualProtect(&v[3], 2 * sizeof(void *), old, &old);
        log1(wide ? "DirectInput (Unicode) filtered: only keyboards, mice and game controllers" :
                    "DirectInput (ANSI) filtered: only keyboards, mice and game controllers");
    }
    __sync_lock_release(&g_divtLock);
}

static HRESULT WINAPI hook_DirectInput8Create(HMODULE h, DWORD ver, const DWORD *riid, void **out, void *outer) {
    HRESULT r = ((DI8CREATEF)REAL(H_DirectInput8Create))(h, ver, riid, out, outer);
    /* IID_IDirectInput8A = BF798030-..., IID_IDirectInput8W = BF798031-... */
    if (r >= 0 && out && *out && riid && (riid[0] == 0xBF798030ul || riid[0] == 0xBF798031ul))
        wrap_di8(*out, riid[0] == 0xBF798031ul);
    return r;
}
#endif /* FIX_INPUT */

/* ---------------- start ---------------- */
static int ini_int(LPCWSTR ini, LPCWSTR key, int def) { return ini ? (int)GetPrivateProfileIntW(FIX_SECTION, key, def, ini) : def; }

static void fix_start(HMODULE self, const FIXDEFAULTS *def) {
    WCHAR ini[MAXP], logp[MAXP], *have = 0; DWORD n = GetModuleFileNameW(self, ini, MAXP - 4), i;
    int enabled = 1, maxCpus = def->maxCpus, spoof = def->spoof, logOn = def->log, count = 0;
    DWORD_PTR proc = 0, sys = 0, mask = 0; HANDLE cur = GetCurrentProcess(); LINE l;
    g_self = self;
    g_extra[0] = 0;
    /* default: leave Steam's own DLLs and the overlay alone */
    {
        const char *d = "steam_api.dll,steam_api64.dll,steamclient.dll,steamclient64.dll,gameoverlayrenderer.dll,gameoverlayrenderer64.dll";
        for (i = 0; d[i] && i < 511; i++) g_netSkip[i] = (WCHAR)d[i];
        g_netSkip[i] = 0;
    }
    g_patchDlls = def->patchDlls;
    if (n > 4 && n < MAXP - 4) {                                    /* same path, .asi -> .ini / .log */
        for (i = 0; i <= n; i++) logp[i] = ini[i];
        ini[n - 3] = 'i'; ini[n - 2] = 'n'; ini[n - 1] = 'i';
        logp[n - 3] = 'l'; logp[n - 2] = 'o'; logp[n - 1] = 'g';
        have = ini;
        enabled = ini_int(have, L"Enabled", 1);
        maxCpus = ini_int(have, L"MaxCPUs", maxCpus);
        spoof = ini_int(have, L"SpoofCPUCount", spoof);
        g_patchDlls = ini_int(have, L"PatchDLLs", g_patchDlls);
        GetPrivateProfileStringW(FIX_SECTION, L"ExtraDLLs", L"", g_extra, 1024, have); wlower(g_extra);
#if FIX_NET
        g_blockPort = ini_int(have, L"BlockLocalPort", def->blockPort);
        g_offline = ini_int(have, L"OfflineMode", def->offline);
        {
            WCHAR d[512];
            for (i = 0; i < 512 && (d[i] = g_netSkip[i]) != 0; i++) {}
            GetPrivateProfileStringW(FIX_SECTION, L"NetSkipDLLs", d, g_netSkip, 512, have); wlower(g_netSkip);
        }
#endif
#if FIX_INPUT
        g_inputFilter = ini_int(have, L"InputFilter", def->inputFilter);
#endif
        logOn = ini_int(have, L"Log", logOn);
        if (logOn) {
            g_log = CreateFileW(logp, 0x40000000ul /* GENERIC_WRITE */, 1 /* share read */, 0, 2 /* CREATE_ALWAYS */, 0x80, 0);
            if (g_log == (HANDLE)(SIZE_T)-1) g_log = 0;
        }
    }
#if !FIX_NET && !FIX_INPUT
    (void)def;
#endif
    if (lbegin(&l)) {
        ls(&l, FIX_NAME " " FIX_VERSION " ("); ls(&l, sizeof(void *) == 8 ? "64-bit" : "32-bit"); ls(&l, ")"); lend(&l);
    }
    if (lbegin(&l)) {
        ls(&l, "Enabled="); lu(&l, (unsigned)enabled); ls(&l, " MaxCPUs="); lu(&l, (unsigned)maxCpus);
        ls(&l, " SpoofCPUCount="); lu(&l, (unsigned)spoof); ls(&l, " PatchDLLs="); lu(&l, (unsigned)g_patchDlls);
        ls(&l, " ExtraDLLs="); lws(&l, g_extra[0] ? g_extra : L"(none)");
#if FIX_NET
        ls(&l, " BlockLocalPort="); lu(&l, (unsigned)g_blockPort); ls(&l, " OfflineMode="); lu(&l, (unsigned)g_offline);
#endif
#if FIX_INPUT
        ls(&l, " InputFilter="); lu(&l, (unsigned)g_inputFilter);
#endif
        lend(&l);
    }
    if (!enabled) { log1("Disabled, nothing changed."); return; }

    /* 1. affinity */
    if (maxCpus >= 1 && GetProcessAffinityMask(cur, &proc, &sys) && proc) {
        for (i = 0; i < sizeof(DWORD_PTR) * 8 && count < maxCpus; i++)
            if (proc & ((DWORD_PTR)1 << i)) { mask |= (DWORD_PTR)1 << i; count++; }
        if (lbegin(&l)) {
            ls(&l, "Process affinity "); lx(&l, proc);
            if (mask && mask != proc && SetProcessAffinityMask(cur, mask)) {
                g_mask = mask; ls(&l, " -> "); lx(&l, mask); ls(&l, " ("); lu(&l, (unsigned)count); ls(&l, " CPUs)");
            } else ls(&l, " unchanged");
            lend(&l);
        } else if (mask && mask != proc && SetProcessAffinityMask(cur, mask)) g_mask = mask;
    }

    /* 2. which hooks are on */
    if (spoof && maxCpus >= 1) { g_groups |= G_CPU; g_max = (DWORD)maxCpus; }
#if FIX_NET
    if (g_blockPort > 0 && g_blockPort < 65536) g_groups |= G_PORT; else g_blockPort = 0;
    if (g_offline) g_groups |= G_NET;
#endif
#if FIX_INPUT
    if (g_inputFilter) g_groups |= G_INPUT;
#endif
    if (!g_groups) { log1("No import patching needed."); return; }
    g_groups |= G_LOAD;

    /* 3. game folder = the exe's folder */
    n = GetModuleFileNameW(0, g_gameDir, MAXP);
    if (n && n < MAXP) {
        wlower(g_gameDir);
        g_gameDirLen = (DWORD)(wbase(g_gameDir) - g_gameDir);
        g_gameDir[g_gameDirLen] = 0;
    }
    if (lbegin(&l)) { ls(&l, "Game folder: "); lws(&l, g_gameDir); lend(&l); }
    rescan(1);
    if (g_groups & G_CPU) { if (lbegin(&l)) { ls(&l, "Game sees at most "); lu(&l, (unsigned)maxCpus); ls(&l, " CPUs"); lend(&l); } }
    log1("Watching for DLLs the game loads later.");
}
