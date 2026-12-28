# AC1 Modern Fix

**Get Assassin's Creed: Director's Cut running on a modern Windows PC — no launch crash, working Xbox controller.**

By **Meanderpaul_gaming** · [Watch the Short on YouTube](https://youtube.com/shorts/zE7y_Yyxaws)

The Steam and GOG versions of Assassin's Creed (2008) often crash the moment you press Play on a current PC, and Xbox One / Series controllers do nothing even though the store page lists controller support. This repo packages a tested fix for both, built around the community's EaglePatch plus a small plugin of my own that fixes the many-core CPU crash on every launch path, including Steam's Play button.

**Get the one-click installer on [itch.io](https://meanderpaul.itch.io/ac1-modern-fix).** This GitHub repo holds the source code: the plugin, the installer script and the docs.

| Problem | Cause | Fixed by |
|---|---|---|
| Crashes on launch | The game breaks on CPUs with lots of threads, and tries to reach a Ubisoft server that no longer exists | **AC1AffinityFix** (this repo) + **EaglePatch** |
| Xbox controller ignored | The game only recognises the original Xbox 360 pad | **EaglePatch** |
| `xinput1_3.dll` missing | Not included in Windows 10/11 | DirectX installer already in your game folder |

## One-click install (about 1 minute)

1. Download **AC1ModernFix-Setup** from the [AC1 Modern Fix page on itch.io](https://meanderpaul.itch.io/ac1-modern-fix). It's free (name your own price).
2. Unzip it and run **`AC1ModernFix-Setup.exe`**. Windows may say "Windows protected your PC" because the installer isn't code-signed yet: click **More info → Run anyway**.
3. Check it found your game folder, click through to **Install**, then tick **Launch Assassin's Creed** on the last page.

The installer finds your Steam or GOG copy, downloads EaglePatch and Ultimate ASI Loader from their official GitHub releases (and checks their hashes), installs AC1AffinityFix, and installs the DirectX controller runtime if it's missing. To remove everything, uninstall **AC1 Modern Fix** from Windows Settings → Apps → Installed apps.

Prefer to do it by hand? Follow the steps below.

## Manual install (about 3 minutes)

You need the **original, unmodified** Steam or GOG game files. EaglePatch checks the exe and won't load on a modified one.

1. **Get the two community files** (official pages only):
   - **EaglePatchAC1.zip** by Sergeanur — [github.com/Sergeanur/EaglePatch/releases](https://github.com/Sergeanur/EaglePatch/releases)
   - **Ultimate-ASI-Loader.zip** by ThirteenAG — [direct download, v4.68](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/download/v4.68/Ultimate-ASI-Loader.zip)
2. **Get AC1AffinityFix** — build it from the source in this repo (see [Building from source](docs/BUILDING.md)), or take `AC1AffinityFix.asi` and `AC1AffinityFix.ini` from the [`release` folder](release/).
3. **Open your game folder.** In Steam: right-click Assassin's Creed → Manage → Browse local files.
4. Copy **`dinput8.dll`** from the ASI Loader zip into the game folder.
5. Create a folder called **`scripts`** inside the game folder.
6. Copy **`EaglePatchAC1.asi`** and **`EaglePatchAC1.ini`** into `scripts`.
7. Copy **`AC1AffinityFix.asi`** and **`AC1AffinityFix.ini`** into `scripts`.
8. Run **`DirectX\DXSETUP.exe`** from the game folder once (installs `xinput1_3.dll` if it's missing).
9. Plug in your controller and press **Play** in Steam. If asked, choose **DirectX 9**.

Your game folder should end up like this:

```
Assassins Creed\
├── AssassinsCreed_Dx9.exe
├── AssassinsCreed_Dx10.exe
├── dinput8.dll                  ← ASI Loader
└── scripts\
    ├── EaglePatchAC1.asi
    ├── EaglePatchAC1.ini
    ├── AC1AffinityFix.asi       ← this repo
    └── AC1AffinityFix.ini
```

The [`release` folder](release/) also has an `install.bat` that checks your folder and copies the AC1AffinityFix files into `scripts` for you.

## Recommended settings

In `scripts\EaglePatchAC1.ini`:

- `SkipIntroVideos=1` — skip the logo videos at startup.
- `PS3Controls=1` — optional; swaps triggers and bumpers so R1/RB is "run".

In `scripts\AC1AffinityFix.ini`:

- `MaxCPUs=8` — how many CPU threads the game may use. Lower it to 4 if you still crash.
- `Enabled=0` — turn the CPU fix off.

## Other old games: ManyCoreFix

Other games that crash on many-core CPUs (Far Cry 2/3, Child of Light and more) can try **[ManyCoreFix](docs/MANYCOREFIX.md)**, the general version of AC1AffinityFix for 32- and 64-bit games. It's in beta; reports welcome.

ManyCoreFix only fixes the CPU core/thread crash, not a game's other bugs. Prototype and Prototype 2 have dedicated fixes that cover the rest: [Prototype Modern Fix](https://github.com/meanderpaul/Prototype-ModernFix) and [Prototype 2 Modern Fix](https://github.com/meanderpaul/Prototype2-ModernFix).

## Docs

- [Detailed install guide](docs/INSTALL.md)
- [Troubleshooting](docs/TROUBLESHOOTING.md)
- [How it works](docs/HOW-IT-WORKS.md)
- [Building from source](docs/BUILDING.md)
- [ManyCoreFix](docs/MANYCOREFIX.md)

## Uninstall

Delete `dinput8.dll` and the `scripts` folder from the game folder. Nothing else is changed.

## Support

AC1 Modern Fix is free. If it got your game running, a donation on [Ko-fi](https://ko-fi.com/meanderpaul) helps fund more fixes for old PC games.

## Credits

- **EaglePatch** — [Sergeanur](https://github.com/Sergeanur/EaglePatch). Does the heavy lifting: XInput controller support, hot-plug detection, telemetry removal. Not included in this repo; download it from the official page.
- **Ultimate ASI Loader** — [ThirteenAG](https://github.com/ThirteenAG/Ultimate-ASI-Loader). Loads the plugins.
- **PCGamingWiki** — [Assassin's Creed page](https://www.pcgamingwiki.com/wiki/Assassin%27s_Creed), for documenting the known issues.
- **AC1AffinityFix**, install script and docs — Meanderpaul_gaming. MIT licensed.

Assassin's Creed is a trademark of Ubisoft. This project is not affiliated with or endorsed by Ubisoft, Valve, or Microsoft.
