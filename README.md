# Skyrim Mining Company

Source code of **Skyrim Mining Company 2.1** for Skyrim Special Edition / Anniversary Edition:
buy a mining company near Riverwood, hire workers, search for mines, mine and smelt ore, research better
methods and sell your goods for gold.

Copyright (C) 2026 LencevioX. Released under the GNU General Public License v3.0 (see `LICENSE`).
The SKSE plugin is built with [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG) (GPL-3.0).
`src/MagelightUI_API.h` is the API header of [Magelight UI](https://github.com/Severause/MagelightUI) by Severause,
unchanged, under the MIT License (`src/MagelightUI_LICENSE.txt`).

## Contents

| Folder | What |
|---|---|
| `src/` | SKSE plugin (C++23): company simulation, co-save, workers and AI packages, Prisma UI and Magelight UI bridge, MCM settings |
| `view/SkyrimMiningCompany/company.html` | Company windows (one page for Prisma UI and Magelight UI) |
| `scripts/source/` | Papyrus scripts (activators, MCM, native bindings `SMC_Native`) |
| `tools/SmcBuilder/` | Plugin builder (C#, [Mutagen](https://github.com/Mutagen-Modding/Mutagen)): builds `SMC.esp` from `esp/source/SMC.esp` and the specs |
| `tools/TradeBuilder/` | Builder for the optional add-on `SMC_Trade.esp` (workshops, achievements; C#, Mutagen) from `specs/trade.json` and the vanilla masters |
| `tools/package.ps1` | Builds the release archive |
| `dist/SkyrimMiningCompany.ini` | Default values |

## Company windows

The windows run on Prisma UI or Magelight UI, whichever is installed (Prisma UI first; `[UI] Host = 1` in
`SkyrimMiningCompany.ini` puts Magelight UI first). Both load the same page from
`Data/PrismaUI/views/SkyrimMiningCompany/company.html`. With Prisma UI the plugin forwards keyboard, mouse wheel
and controller to the page; with Magelight UI the page reads keyboard and mouse itself and the plugin forwards
only the controller.

## Building

1. SKSE plugin: put CommonLibSSE-NG 3.7.0 into `lib/commonlibsse-ng`, apply the Skyrim 1.7 patch
   (`cd lib/commonlibsse-ng && git apply --ignore-whitespace -p1 ../commonlib-1.7.patch`, see `lib/README.md`),
   then `xmake f -m release --skyrim_se=y --skyrim_ae=y --skyrim_vr=n` and `xmake build -y`.
2. Papyrus: compile `scripts/source/*.psc` with the Creation Kit compiler (needs SKSE and SkyUI script sources).
3. Plugin: `dotnet run --project tools/SmcBuilder` (see `Program.cs` for the arguments).
   Add-on: `dotnet run --project tools/TradeBuilder -- <Data folder> out tools/TradeBuilder/specs/trade.json` writes `out/SMC_Trade.esp`.

Meshes, textures and the modder's resources by Stroti, Tamira and Oaristys are not part of this repository
and are not covered by the GPL; they ship only in the mod download.
