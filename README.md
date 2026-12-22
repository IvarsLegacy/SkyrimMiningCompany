# Skyrim Mining Company

Source code of **Skyrim Mining Company 2.0** for Skyrim Special Edition / Anniversary Edition:
buy a mining company near Riverwood, hire workers, search for mines, mine and smelt ore, research better
methods and sell your goods for gold.

Copyright (C) 2026 LencevioX. Released under the GNU General Public License v3.0 (see `LICENSE`).
The SKSE plugin is built with [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG) (GPL-3.0).

## Contents

| Folder | What |
|---|---|
| `src/` | SKSE plugin (C++23): company simulation, co-save, workers and AI packages, Prisma UI bridge, MCM settings |
| `view/SkyrimMiningCompany/company.html` | Prisma UI company windows |
| `scripts/source/` | Papyrus scripts (activators, MCM, native bindings `SMC_Native`) |
| `tools/SmcBuilder/` | Plugin builder (C#, [Mutagen](https://github.com/Mutagen-Modding/Mutagen)): builds `SMC.esp` from `esp/source/SMC.esp` and the specs |
| `tools/package.ps1` | Builds the release archive |
| `dist/SkyrimMiningCompany.ini` | Default values |

## Building

1. SKSE plugin: clone CommonLibSSE-NG into `lib/commonlibsse-ng`, then `xmake build -y`.
2. Papyrus: compile `scripts/source/*.psc` with the Creation Kit compiler (needs SKSE and SkyUI script sources).
3. Plugin: `dotnet run --project tools/SmcBuilder` (see `Program.cs` for the arguments).

Meshes, textures and the modder's resources by Stroti, Tamira and Oaristys are not part of this repository
and are not covered by the GPL; they ship only in the mod download.
