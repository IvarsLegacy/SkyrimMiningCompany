# CommonLibSSE-NG for Skyrim Mining Company (Skyrim 1.7 patch)

In this repository: put CommonLibSSE-NG 3.7.0 into `lib/commonlibsse-ng` and apply `commonlib-1.7.patch`
with `git apply --ignore-whitespace -p1 ../commonlib-1.7.patch` from inside that folder.

Since 2.2.0 SMC builds against its own copy of CommonLibSSE-NG in `lib/commonlibsse-ng`
(locally a junction to `Y:\SkyrimArbeit\SkyrimMiningCompany\commonlibsse-ng`, copied on
29.12.2026 from the shared copy in `../ETHOS/lib/commonlibsse-ng`, which other projects use and
which stays unchanged). The changes are in `commonlib-1.7.patch` (unified diff against that copy).

Why: the Skyrim 1.7 update (1.7.99 / 1.7.104) broke every CommonLibSSE-NG plugin in two ways.

1. **Runtime detection.** `REL::Module` mapped only minor version 6 to AE. 1.7.x fell through to
   SE, so the plugin looked for `version-1-7-104-0.bin` (SE naming) and stopped with
   "REL/ID.h(223): failed to open address library file". Patch: minor version 7 is AE too, so the
   plugin loads `versionlib-1-7-xxx-0.bin` and uses the AE ids.
2. **Address Library format 5.** The 1.7 files use a new format: header of 96 bytes
   (format = 5, version[4] u32, executable name char[64], pointer size, data format, count) and
   then one u32 RVA per id (id = index, 0 = unused). Patch: `IDDatabase` reads format 5 into a
   private vector (not the shared memory mapping other plugins use); id lookup now requires an
   exact id match (format 5 has gaps; before, a missing id silently returned the next one).
3. **SKSE 2.3 flag.** The plugin declaration sets bit 1 of `versionIndependenceEx`
   (`StructCompatibility::IndependentAddressLibraryV5` = 3), which SKSE 2.3.x checks for plugins
   that read the new Address Library format.

Struct layouts: 1.7 is treated like AE after 1.6.629 (same as the other community 1.7 forks).
Not tested on a real 1.7 game (none installed here). SE 1.5.97 and AE 1.6.x keep working the same.

References: 1001Bits/CommonLibSSE-NG (commits "Add Address Library V5 and Skyrim 1.7 support",
"Fix Address Library V5 header parsing"), skyrim-multiplayer/skymp issue 2832,
doodlum/ScrambledUpdates PR 4 (versionIndependenceEx bit).
