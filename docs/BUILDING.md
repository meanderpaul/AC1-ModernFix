# Building from source

Both the plugin and the installer are plain C with no C runtime, so they build with clang and lld on Linux, macOS or Windows. No Visual Studio or Windows SDK is required.

## Requirements

- clang (with the `i686-pc-windows-msvc` target, included in standard LLVM builds)
- `lld-link`, `llvm-dlltool` and `llvm-rc` from LLVM

On Ubuntu/Debian: `sudo apt install clang lld llvm`

## Build

```sh
./build.sh
```

Outputs:

- `dist/AC1AffinityFix.asi`: the AC1 plugin, a 32-bit Windows DLL of about 2.5 KB that imports only `kernel32.dll`.
- `dist/ManyCoreFix.asi` / `dist/ManyCoreFix64.asi`: the general many-core fix for 32- and 64-bit games.
- `dist/tests/ManyCoreFixTest*.exe`: test programs to run on Windows.
- `dist/tests/ManyCoreFixTestDll*.dll`: stand-ins for a game's engine DLL, loaded by the test program before and after the plugin.

Warnings are treated as errors, and `tools/check-build.sh` runs at the end to check each file's CPU type and that it imports only the expected Windows DLLs. If `./build.sh` finishes, the build is clean.

**On Windows**, install [LLVM](https://github.com/llvm/llvm-project/releases) and run the script from Git Bash:

```sh
MSYS_NO_PATHCONV=1 CLANG=clang LLVM_BIN="/c/Program Files/LLVM/bin" ./build.sh
```

(`MSYS_NO_PATHCONV=1` stops Git Bash turning linker options such as `/dll` into file paths.)

## Testing on Windows

`ManyCoreFixTest.exe` stands in for a game. After `./build.sh`, open PowerShell in the repo folder and run:

```powershell
"[ManyCoreFix]`r`nMaxCPUs=1" | Set-Content -Encoding ascii dist\ManyCoreFix.ini
dist\tests\ManyCoreFixTest.exe "$PWD\dist\ManyCoreFix.asi" 1
"[AC1AffinityFix]`r`nMaxCPUs=1" | Set-Content -Encoding ascii dist\AC1AffinityFix.ini
dist\tests\ManyCoreFixTest.exe "$PWD\dist\AC1AffinityFix.asi" 1 affinity
```

For the 64-bit ManyCoreFix, use `ManyCoreFix64.ini`, `ManyCoreFix64.asi` and `ManyCoreFixTest64.exe`. `MaxCPUs=1` makes sure the limit really changes something, even on a PC with few CPUs.

It checks that the affinity is limited and, for ManyCoreFix, that `GetSystemInfo`, `GetNativeSystemInfo`, and `GetActiveProcessorCount` all report `MaxCPUs`, in the exe and in two "engine DLLs": one loaded before the plugin and one loaded after it, through their import tables and through `GetProcAddress`. It prints PASS or FAIL for each check and exits with 0 when all pass. With `affinity`, only the affinity limit is checked (AC1AffinityFix doesn't spoof the CPU count).

## Making a release

Build the plugins and both installers, then zip them by hand and upload the zips to a GitHub Release (or itch.io). `.github/release-notes.md` has the release text.

| Zip | Contents |
|---|---|
| `AC1ModernFix-Setup-vX.Y.zip` | `dist\AC1ModernFix-Setup.exe` |
| `AC1AffinityFix-vX.Y.zip` | `dist\AC1AffinityFix.asi`, `release\AC1AffinityFix.ini`, `release\install.bat` |
| `ManyCoreFix-Setup-vX.Y.zip` | `dist\ManyCoreFix-Setup.exe` |
| `ManyCoreFix-vX.Y.zip` | `dist\ManyCoreFix.asi`, `dist\ManyCoreFix64.asi`, `release\ManyCoreFix.ini`, `docs\MANYCOREFIX.md` |

## What the build does

**Plugin**

1. `llvm-dlltool` creates a minimal `kernel32.lib` import library from `build/kernel32.def`, so no Windows SDK is needed.
2. `clang` compiles `src/AC1AffinityFix.c` for 32-bit Windows without builtins or stack probes. ManyCoreFix is built the same way from `src/manycorefix/ManyCoreFix.c`, which uses the import-patching engine in `src/common/fixcore.h` (shared with Prototype Modern Fix and Prototype 2 Modern Fix).
3. `lld-link` links it as a DLL with `DllMain` as the entry point and no default libraries.

**Installers** (`installer/AC1ModernFix.iss`, `installer/ManyCoreFix.iss`)

Both installers are built with [Inno Setup 6](https://jrsoftware.org/isinfo.php), a widely used installer tool, on Windows. After `./build.sh`:

```bat
"C:\Program Files (x86)\Inno Setup 6\ISCC.exe" installer\AC1ModernFix.iss
"C:\Program Files (x86)\Inno Setup 6\ISCC.exe" installer\ManyCoreFix.iss
```

They write `dist\AC1ModernFix-Setup.exe` and `dist\ManyCoreFix-Setup.exe`.

## What the installer downloads

EaglePatch has no license, so it is never bundled. The installer downloads these exact files from their official GitHub releases, and refuses them if the SHA-256 doesn't match:

| File | Source | SHA-256 |
|---|---|---|
| `Ultimate-ASI-Loader.zip` | ThirteenAG/Ultimate-ASI-Loader v4.68 | `7517c7d5bd8c475f18e6545b7998df379eed6e2e0a19fcd2139669152f9bcddb` |
| `EaglePatchAC1.zip` | Sergeanur/EaglePatch v1.1 | `6dc496ac6b298b92fb70c3f90a34e323f77ac88e6ea97544f84e52435038aeea` |
| `Ultimate-ASI-Loader_x64.zip` (ManyCoreFix, 64-bit games) | ThirteenAG/Ultimate-ASI-Loader v4.68 | `b4d08398c60498cb8772763aefc8db100d0309bed267850731a0dabc9f87e171` |

When EaglePatch releases a new version, update `EpUrl` and `EpSha256` in `installer/AC1ModernFix.iss`.

## Building the AC1 plugin with Visual Studio instead

From an x86 Developer Command Prompt:

```bat
cl /O2 /GS- /LD src\AC1AffinityFix.c /link /NODEFAULTLIB /ENTRY:DllMain kernel32.lib /OUT:AC1AffinityFix.asi
```
