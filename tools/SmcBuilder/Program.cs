// SmcBuilder - turns SMC.esp into an ESL-flagged plugin (own form ids renumbered to 0x800..0xFFF, order kept so
// consecutive ranges such as workerfree001..020 stay consecutive) and optionally moves the exterior entrance to a new
// place, built from a vanilla Dwemer entrance used as template.
// Usage: SmcBuilder <SMC.esp in> <out folder> <Skyrim Data folder> [entrance.json]
//   writes <out>\SMC.esp, <out>\formid-map.json (old local id -> new local id) and <out>\SmcBuilder.report.txt
// How: Mutagen remaps every link to the new ids and edits the entrance; the record headers and cell child group labels
// still carrying old ids are then patched in the written bytes (Mutagen cannot change a record's own FormKey in place).
using System.Text.Json;
using System.Text.Json.Nodes;
using Mutagen.Bethesda;
using Mutagen.Bethesda.Plugins;
using Mutagen.Bethesda.Plugins.Binary.Parameters;
using Mutagen.Bethesda.Plugins.Records;
using Mutagen.Bethesda.Skyrim;
using Noggog;

// dump mode: SmcBuilder --edid <Data> <plugin> <filter> - lists records whose EditorID contains the filter
if (args.Length >= 4 && args[0] == "--edid")
{
    var m = SkyrimMod.CreateFromBinaryOverlay(Path.Combine(args[1], args[2]), SkyrimRelease.SkyrimSE);
    foreach (var r in m.EnumerateMajorRecords().Where(r => (r.EditorID ?? "").Contains(args[3], StringComparison.OrdinalIgnoreCase)).Take(80))
        Console.WriteLine($"{r.FormKey.ID:X6} {r.GetType().Name.Replace("BinaryOverlay", "")} {r.EditorID}");
    return 0;
}
// dump mode: SmcBuilder --script <Data> <plugin> <script> - records carrying the script, and placed refs of those bases
if (args.Length >= 4 && args[0] == "--script")
{
    var m = SkyrimMod.CreateFromBinaryOverlay(Path.Combine(args[1], args[2]), SkyrimRelease.SkyrimSE);
    var bases = new HashSet<FormKey>();
    foreach (var r in m.EnumerateMajorRecords().OfType<IHaveVirtualMachineAdapterGetter>())
        if (r.VirtualMachineAdapter?.Scripts.Any(s => string.Equals(s.Name, args[3], StringComparison.OrdinalIgnoreCase)) == true)
        {
            var g = (IMajorRecordGetter)r; bases.Add(g.FormKey);
            Console.WriteLine($"{g.FormKey} {g.GetType().Name.Replace("BinaryOverlay", "")} {g.EditorID}");
        }
    foreach (var c in m.EnumerateMajorRecordContexts<IPlacedObject, IPlacedObjectGetter>(m.ToImmutableLinkCache()))
        if (bases.Contains(c.Record.Base.FormKey))
            Console.WriteLine($"  ref {c.Record.FormKey} pos={c.Record.Placement?.Position} cell={(c.Parent?.Record as IMajorRecordGetter)?.FormKey} {(c.Parent?.Record as IMajorRecordGetter)?.EditorID}");
    return 0;
}
// dump mode: SmcBuilder --markers <Data> <plugin> - lists placed map markers (name, type, flags, position, cell)
if (args.Length >= 3 && args[0] == "--markers")
{
    var m = SkyrimMod.CreateFromBinaryOverlay(Path.Combine(args[1], args[2]), SkyrimRelease.SkyrimSE);
    foreach (var c in m.EnumerateMajorRecordContexts<IPlacedObject, IPlacedObjectGetter>(m.ToImmutableLinkCache()))
    {
        var r = c.Record;
        if (r.MapMarker == null) continue;
        Console.WriteLine($"{r.FormKey} base={r.Base.FormKey} name={r.MapMarker.Name?.String} type={r.MapMarker.Type} flags={r.MapMarker.Flags} pos={r.Placement?.Position} parent={(c.Parent?.Record as IMajorRecordGetter)?.FormKey}");
    }
    return 0;
}
// dump mode: SmcBuilder --packs <Data> <plugin> <edid filter> - lists AI packages (template, inputs, schedule)
if (args.Length >= 4 && args[0] == "--packs")
{
    var m = SkyrimMod.CreateFromBinaryOverlay(Path.Combine(args[1], args[2]), SkyrimRelease.SkyrimSE);
    var tpl = m.Packages.ToDictionary(p => p.FormKey, p => p.EditorID);
    foreach (var p in m.Packages.Where(p => (p.EditorID ?? "").Contains(args[3], StringComparison.OrdinalIgnoreCase)).Take(60))
    {
        var t = p.PackageTemplate.FormKey;
        Console.WriteLine($"{p.FormKey.ID:X6} {p.EditorID} tpl={(tpl.TryGetValue(t, out var tn) ? tn : t.ToString())} sched month={p.ScheduleMonth} day={p.ScheduleDayOfWeek} hour={p.ScheduleHour} dur={p.ScheduleDurationInMinutes} flags={p.Flags} conds={p.Conditions.Count}");
        foreach (var c in p.Conditions)
            Console.WriteLine($"    cond {c.Data.GetType().Name.Replace("BinaryOverlay", "")} {c.CompareOperator} {(c as IConditionFloatGetter)?.ComparisonValue} {(c.Data is IGetGlobalValueConditionDataGetter g ? g.Global.Link.FormKey.ToString() : "")} {(c.Data is IGetActorValueConditionDataGetter a ? a.ActorValue.ToString() : "")} flags={c.Flags}");
        foreach (var (ix, d) in p.Data)
        {
            string v = d switch
            {
                IPackageDataBoolGetter b => $"bool {b.Data}",
                IPackageDataLocationGetter l => $"loc {l.Location.Target} r {l.Location.Radius}",
                IPackageDataTargetGetter tg => $"target {tg.Target}",
                IPackageDataFloatGetter f => $"float {f.Data}",
                IPackageDataIntGetter i => $"int {i.Data}",
                _ => d.GetType().Name
            };
            Console.WriteLine($"    [{ix}] {d.Name} = {v}");
        }
    }
    return 0;
}
if (args.Length < 3) { Console.WriteLine("usage: SmcBuilder <SMC.esp> <out folder> <Skyrim Data> [entrance.json]"); return 1; }
var inPath = args[0]; var outDir = args[1]; var dataDir = args[2];
var spec = args.Length > 3 ? JsonNode.Parse(File.ReadAllText(args[3]))! : null;
Directory.CreateDirectory(outDir);
var report = new List<string>();
var preview = new List<object>();
void Prev(FormKey b, P3Float p, P3Float r, float sc = 1f) => preview.Add(new { plugin = b.ModKey.FileName.String, id = b.ID.ToString("X6"), x = p.X, y = p.Y, z = p.Z, ax = r.X * 180 / MathF.PI, ay = r.Y * 180 / MathF.PI, az = r.Z * 180 / MathF.PI, scale = sc });
var mod = SkyrimMod.CreateFromBinary(inPath, SkyrimRelease.SkyrimSE);
var key = mod.ModKey;
var Tamriel = new FormKey(ModKey.FromNameAndExtension("Skyrim.esm"), 0x3C);
FormKey Old(string hex) => new FormKey(key, Convert.ToUInt32(hex, 16) & 0xFFFFFF);

// ---- 1. mapping old -> new, in old id order ----
var own = mod.EnumerateMajorRecords().Where(r => r.FormKey.ModKey == key).Select(r => r.FormKey).Distinct().OrderBy(k => k.ID).ToList();
var map = new Dictionary<FormKey, FormKey>();
uint next = 0x800;
foreach (var k in own) map[k] = new FormKey(key, next++);
report.Add($"own records: {own.Count} (ids {own.First().ID:X6}..{own.Last().ID:X6}) -> 000800..{next - 1:X6}");

// ---- 2. entrance move (still with the old keys) ----
// Two spec forms:
//  "pieces": explicit list of vanilla parts in the door frame (right, fwd = into the rock, up, rx, ry, drz in radians)
//  "templateDoor": copy the vanilla refs around a vanilla exterior door (first version, Mzulft)
if (spec != null)
{
    var world = mod.Worldspaces.First(w => w.FormKey == Tamriel);
    var top = world.TopCell ?? throw new Exception("SMC.esp has no persistent Tamriel cell");
    var anchor = spec["anchor"]!;
    var pA = new P3Float((float)anchor["x"]!, (float)anchor["y"]!, (float)anchor["z"]!);
    var rA = (float)((double)anchor["rotZ"]! * Math.PI / 180.0);
    float cA = MathF.Cos(rA), sA = MathF.Sin(rA);
    P3Float Local(float right, float fwd, float up) => new P3Float(pA.X + right * cA + fwd * sA, pA.Y - right * sA + fwd * cA, pA.Z + up);
    FormKey Base(JsonNode n) => new FormKey(ModKey.FromNameAndExtension((string)n["plugin"]!), Convert.ToUInt32((string)n["base"]!, 16));

    var temps = new List<(Cell cell, PlacedObject po)>();
    foreach (var b in world.SubCells) foreach (var sb in b.Items) foreach (Cell c in sb.Items)
        foreach (var p in c.Temporary.OfType<PlacedObject>().Concat(c.Persistent.OfType<PlacedObject>()).ToList()) temps.Add((c, p));
    PlacedObject Get(string hex)
    {
        var k = Old(hex);
        var p = top.Persistent.OfType<PlacedObject>().FirstOrDefault(x => x.FormKey == k);
        if (p != null) return p;
        var t = temps.First(x => x.po.FormKey == k);
        t.cell.Temporary.Remove(t.po); t.cell.Persistent.Remove(t.po);
        t.po.MajorRecordFlagsRaw |= 0x400;
        top.Persistent.Add(t.po);
        report.Add($"entrance: {hex} moved into the persistent cell");
        return t.po;
    }
    foreach (var hex in spec["remove"]!.AsArray().Select(x => (string)x!))
    {
        var k = Old(hex);
        var t = temps.FirstOrDefault(x => x.po.FormKey == k);
        if (t.po != null) { t.cell.Temporary.Remove(t.po); t.cell.Persistent.Remove(t.po); }
        else top.Persistent.RemoveAll(x => x.FormKey == k);
        map.Remove(k);
        report.Add($"entrance: removed old ref {hex}");
    }
    var door = Get((string)spec["door"]!);
    var inner = mod.Cells.Records.SelectMany(b => b.SubBlocks).SelectMany(sb => sb.Cells)
        .SelectMany(c => c.Persistent.Concat(c.Temporary)).OfType<PlacedObject>()
        .First(p => p.TeleportDestination != null && p.TeleportDestination.Door.FormKey == door.FormKey);
    void Land(P3Float cp, float cr)
    {
        inner.TeleportDestination!.Position = cp;
        inner.TeleportDestination.Rotation = new P3Float(0, 0, cr);
        report.Add($"entrance: inner door {inner.FormKey.ID:X6} now lands at {cp}");
        foreach (var hex in spec["atCoc"]!.AsArray().Select(x => (string)x!))
        { var m = Get(hex); m.Placement = new Placement { Position = cp, Rotation = new P3Float(0, 0, cr) }; }
    }
    void AddPiece(FormKey b, P3Float pos, P3Float rot, float sc, string what)
    {
        var po = new PlacedObject(new FormKey(key, next++), SkyrimRelease.SkyrimSE) { EditorID = null, Placement = new Placement { Position = pos, Rotation = rot } };
        po.Base.SetTo(b);
        if (Math.Abs(sc - 1f) > 1e-6) po.Scale = sc;
        po.MajorRecordFlagsRaw |= 0x400;
        top.Persistent.Add(po);
        Prev(b, pos, rot, sc);
        report.Add($"entrance: + {po.FormKey.ID:X6} {what} at {pos}");
    }

    if (spec["pieces"] != null)
    {
        // "scale": shrinks the whole entrance around the door (offsets and sizes of the pieces, the door itself)
        var S = (float?)spec["scale"] ?? 1f;
        door.Base.SetTo(Base(spec["doorBase"]!));
        door.Placement = new Placement { Position = pA, Rotation = new P3Float(0, 0, rA) };
        if (Math.Abs(S - 1f) > 1e-6) door.Scale = S;
        Prev(door.Base.FormKey, pA, door.Placement.Rotation, S);
        report.Add($"entrance: door {spec["door"]} -> base {door.Base.FormKey} at {pA} rotZ {anchor["rotZ"]}");
        var cc = spec["coc"]!.AsArray().Select(x => (float)x!).ToArray();
        Land(Local(cc[0], cc[1], cc[2]), rA + cc[3] * MathF.PI / 180f);
        foreach (var n in spec["pieces"]!.AsArray())
        {
            var pos = Local(S * (float)n!["right"]!, S * (float)n["fwd"]!, S * (float)n["up"]!);
            var rot = new P3Float((float?)n["rx"] ?? 0f, (float?)n["ry"] ?? 0f, rA + ((float?)n["drz"] ?? 0f));
            AddPiece(Base(n), pos, rot, S * ((float?)n["scale"] ?? 1f), (string?)n["name"] ?? (string)n["base"]!);
        }
    }
    else
    {
        using var skyrim = SkyrimMod.CreateFromBinaryOverlay(Path.Combine(dataDir, "Skyrim.esm"), SkyrimRelease.SkyrimSE);
        var cache = skyrim.ToImmutableLinkCache();
        var tw = skyrim.Worldspaces.First(w => w.FormKey == Tamriel);
        var tRefs = new List<IPlacedObjectGetter>();
        if (tw.TopCell != null) tRefs.AddRange(tw.TopCell.Persistent.OfType<IPlacedObjectGetter>());
        foreach (var b in tw.SubCells) foreach (var sb in b.Items) foreach (var c in sb.Items)
        { tRefs.AddRange(c.Persistent.OfType<IPlacedObjectGetter>()); tRefs.AddRange(c.Temporary.OfType<IPlacedObjectGetter>()); }
        var tDoorKey = new FormKey(skyrim.ModKey, Convert.ToUInt32((string)spec["templateDoor"]!, 16));
        var tDoor = tRefs.First(r => r.FormKey == tDoorKey);
        var pT = tDoor.Placement!.Position; var rT = tDoor.Placement!.Rotation.Z;
        var d = rA - rT;
        P3Float Xf(P3Float p)
        {
            float x = p.X - pT.X, y = p.Y - pT.Y;
            float c = MathF.Cos(d), s = MathF.Sin(d);
            return new P3Float(pA.X + x * c + y * s, pA.Y - x * s + y * c, pA.Z + (p.Z - pT.Z));
        }
        string BaseEdid(IPlacedObjectGetter r) => cache.TryResolve<IMajorRecordGetter>(r.Base.FormKey, out var b) ? b.EditorID ?? "" : "";
        var radius = (double)spec["templateRadius"]!;
        var inc = spec["templateInclude"]!.AsArray().Select(x => (string)x!).ToList();
        var exc = spec["templateExclude"]!.AsArray().Select(x => (string)x!).ToList();
        var near = tRefs.Where(r => r.Placement != null && r.FormKey != tDoorKey &&
            Math.Sqrt(Math.Pow(r.Placement.Position.X - pT.X, 2) + Math.Pow(r.Placement.Position.Y - pT.Y, 2) + Math.Pow(r.Placement.Position.Z - pT.Z, 2)) <= radius).ToList();
        var coc = near.FirstOrDefault(r => BaseEdid(r) == "COCMarkerHeading");
        door.Base.SetTo(tDoor.Base.FormKey);
        door.Placement = new Placement { Position = pA, Rotation = new P3Float(0, 0, rA) };
        Prev(tDoor.Base.FormKey, pA, new P3Float(0, 0, rA));
        report.Add($"entrance: door {spec["door"]} -> base {BaseEdid(tDoor)} at {pA} rotZ {anchor["rotZ"]}");
        if (coc != null) Land(Xf(coc.Placement!.Position), coc.Placement.Rotation.Z + d);
        foreach (var t in near)
        {
            var be = BaseEdid(t);
            if (!inc.Any(i => be.StartsWith(i)) || exc.Any(e => be.Contains(e))) continue;
            AddPiece(t.Base.FormKey, Xf(t.Placement!.Position), new P3Float(t.Placement.Rotation.X, t.Placement.Rotation.Y, t.Placement.Rotation.Z + d), t.Scale ?? 1f, be);
        }
    }
    // SMC refs at offsets in the door frame: [right, fwd (negative = out of the rock), up, extra rotZ degrees]
    foreach (var (hex, v) in spec["local"]!.AsObject())
    {
        var a = v!.AsArray().Select(x => (float)x!).ToArray();
        var p = Local(a[0], a[1], a[2]);
        var r = Get(hex); var rx = r.Placement?.Rotation ?? new P3Float();
        r.Placement = new Placement { Position = p, Rotation = new P3Float(rx.X, rx.Y, rA + a[3] * MathF.PI / 180f) };
        Prev(r.Base.FormKey, p, r.Placement.Rotation, r.Scale ?? 1f);
        report.Add($"entrance: {hex} at {p}");
    }
    // old exterior cells that are empty now: drop the overrides
    foreach (var b in world.SubCells) foreach (var sb in b.Items)
        foreach (var c in sb.Items.Where(c => c.Temporary.Count == 0 && c.Persistent.Count == 0 && c.NavigationMeshes.Count == 0 && c.Landscape == null).ToList())
        { sb.Items.Remove(c); report.Add($"entrance: dropped empty cell override {c.FormKey}"); }
    foreach (var b in world.SubCells) b.Items.RemoveWhere(sb => sb.Items.Count == 0);
    world.SubCells.RemoveWhere(b => b.Items.Count == 0);
}

// ---- 2b. NPC fixes: "npcPackagesFrom": {"<npc>": "<npc to copy the AI packages from>"} (old ids) ----
// 20.12.: the mining researcher (NPC 093C00) had the package for the chair at the smelting research table; the package
// for the mining research chair sat on NPC 093C04, which is never placed.
if (spec?["npcPackagesFrom"] is JsonObject fixes)
    foreach (var (to, from) in fixes)
    {
        var dst = mod.Npcs.First(n => n.FormKey == Old(to));
        var src = mod.Npcs.First(n => n.FormKey == Old((string)from!));
        dst.Packages.Clear();
        foreach (var pk in src.Packages) dst.Packages.Add(pk.FormKey);
        report.Add($"npc {to}: packages taken from {from}: {string.Join(", ", src.Packages.Select(x => x.FormKey.ID.ToString("X6")))}");
    }

// ---- 2c. delivery workers work at the packing table (21.12.): own NPC base (copy of the free worker, whose package
// sandboxes anywhere), a SandboxWorking package near the packing table, and work markers at the table owned by that NPC.
// (21.12. 2nd version: HammerTableMarker furniture like the smelters' SmelterMarker; WritingLedger idle markers were not used.)
// "delivery": {"npcFrom": old NPC, "actors": [old ACHR..], "packageFrom": old PACK, "table": old REFR, "radius": f,
//              "markerBase": {"plugin","base"}, "markers": [[x,y,z,rotZ deg], ..]}
if (spec?["delivery"] is JsonObject dl)
{
    var srcNpc = mod.Npcs.First(n => n.FormKey == Old((string)dl["npcFrom"]!));
    var npc = (Npc)srcNpc.Duplicate(new FormKey(key, next++));
    npc.EditorID = "EE_smc_workerdelivery";
    var srcPk = mod.Packages.First(p => p.FormKey == Old((string)dl["packageFrom"]!));
    var pk = (Package)srcPk.Duplicate(new FormKey(key, next++));
    pk.EditorID = "EE_packingpackage";
    var table = Old((string)dl["table"]!);
    int locs = 0;
    foreach (var d in pk.Data.Values.OfType<PackageDataLocation>())
    { var lr = (LocationTargetRadius)d.Location; ((LocationTarget)lr.Target).Link.SetTo(table); lr.Radius = (uint)(int)dl["radius"]!; locs++; }
    if (locs != 1) throw new Exception($"delivery: package copy has {locs} location inputs, expected 1");
    // "bools": {"<data index>": true|false} - SandboxWorking: 1 eating, 3 sleeping, 4 conversation, 5 idle markers,
    // 6 sitting, 7 wandering, 31 special furniture (names from the template's BNAM list)
    if (dl["bools"] is JsonObject bo)
        foreach (var (ix, val) in bo)
        {
            var d = (PackageDataBool)pk.Data[sbyte.Parse(ix)];
            d.Data = (bool)val!;
            report.Add($"delivery: package input {ix} = {d.Data}");
        }
    mod.Npcs.Add(npc); mod.Packages.Add(pk);
    npc.Packages.Clear(); npc.Packages.Add(pk.FormKey);
    report.Add($"delivery: npc {npc.FormKey.ID:X6} (copy of {srcNpc.EditorID}) with package {pk.FormKey.ID:X6} (copy of {srcPk.EditorID}) near {dl["table"]} r {dl["radius"]}");
    var allRefs = mod.Cells.Records.SelectMany(b => b.SubBlocks).SelectMany(sb => sb.Cells)
        .SelectMany(c => c.Persistent.Concat(c.Temporary).Select(p => (c, p))).ToList();
    foreach (var a in dl["actors"]!.AsArray().Select(x => Old((string)x!)))
    {
        var ach = (PlacedNpc)allRefs.First(x => x.p.FormKey == a).p;
        ach.Base.SetTo(npc.FormKey);
        report.Add($"delivery: actor {a.ID:X6} -> base {npc.FormKey.ID:X6}");
    }
    var hq = allRefs.First(x => x.p.FormKey == table).c;
    // "moveRefs": {"<old ref>": [x, y, z]} - e.g. the HQ arrival marker of a delivery worker that stood behind the
    // table (the HQ navmesh runs under the tables, so the worker walked across the table top)
    if (dl["moveRefs"] is JsonObject mv)
        foreach (var (hex, v) in mv)
        {
            var a = v!.AsArray().Select(x => (float)x!).ToArray();
            var r = allRefs.First(x => x.p.FormKey == Old(hex)).p;
            r.Placement = new Placement { Position = new P3Float(a[0], a[1], a[2]), Rotation = r.Placement?.Rotation ?? new P3Float() };
            report.Add($"delivery: ref {hex} moved to {r.Placement.Position}");
        }
    FormKey? firstMarker = null;
    var mb = dl["markerBase"]!;
    var mBase = new FormKey(ModKey.FromNameAndExtension((string)mb["plugin"]!), Convert.ToUInt32((string)mb["base"]!, 16));
    foreach (var m in dl["markers"]!.AsArray())
    {
        var v = m!.AsArray().Select(x => (float)x!).ToArray();
        var po = new PlacedObject(new FormKey(key, next++), SkyrimRelease.SkyrimSE)
        { Placement = new Placement { Position = new P3Float(v[0], v[1], v[2]), Rotation = new P3Float(0, 0, v[3] * MathF.PI / 180f) } };
        po.Base.SetTo(mBase);
        po.Owner.SetTo(npc.FormKey);
        hq.Temporary.Add(po);
        report.Add($"delivery: + marker {po.FormKey.ID:X6} at {po.Placement.Position} rotZ {v[3]}");
        firstMarker ??= po.FormKey;
    }
    // "anchorRadius": f - the package centres on the first work marker instead of the table (run 10: the markers stood
    // 155 units from the table centre, just outside the 150 radius, and were never used)
    if (dl["anchorRadius"] is JsonNode ar && firstMarker is FormKey fm)
        foreach (var d in pk.Data.Values.OfType<PackageDataLocation>())
        {
            var lr = (LocationTargetRadius)d.Location; ((LocationTarget)lr.Target).Link.SetTo(fm); lr.Radius = (uint)(int)ar;
            report.Add($"delivery: package centred on marker {fm.ID:X6} r {lr.Radius}");
        }
}

// ---- 2d. extra actors (21.12.): "placeActors": [{"npc": old NPC, "packages": [old PACK..], "at": old marker REFR}]
// The smelting research never had a figure: the NPC 093C04 (never placed) gets the chair package at the smelting
// research table (0B2287) and one persistent actor at the marker "researchersmelstorage" in the storage cell.
if (spec?["placeActors"] is JsonArray pa)
{
    var allRefs = mod.Cells.Records.SelectMany(b => b.SubBlocks).SelectMany(sb => sb.Cells)
        .SelectMany(c => c.Persistent.Concat(c.Temporary).Select(p => (c, p))).ToList();
    foreach (var e in pa)
    {
        var npc = mod.Npcs.First(n => n.FormKey == Old((string)e!["npc"]!));
        if (e["packages"] is JsonArray pks)
        {
            npc.Packages.Clear();
            foreach (var p in pks) npc.Packages.Add(Old((string)p!));
        }
        var at = allRefs.First(x => x.p.FormKey == Old((string)e["at"]!));
        var marker = (PlacedObject)at.p;
        var ach = new PlacedNpc(new FormKey(key, next++), SkyrimRelease.SkyrimSE)
        { Placement = new Placement { Position = marker.Placement!.Position, Rotation = marker.Placement.Rotation } };
        ach.Base.SetTo(npc.FormKey);
        ach.MajorFlags |= PlacedNpc.MajorFlag.Persistent;
        at.c.Persistent.Add(ach);
        report.Add($"actor {ach.FormKey.ID:X6} (base {npc.EditorID}, packages {string.Join(", ", npc.Packages.Select(x => x.FormKey.ID.ToString("X6")))}) at {e["at"]} in {at.c.EditorID}");
    }
}

// ---- 2e. worker health (21.12.): sick / injured workers lie in the beds upstairs, the company medic visits them.
// "health": {"workerNpcs": [old NPC..], "beds": [old REFR..], "sleepFrom": "<Skyrim.esm PACK hex>", "sandboxFrom": old PACK,
//   "av": "Variable09", "hqCell": old CELL, "storeCell": old CELL,
//   "medic": {"npcFrom": old NPC, "outfit": "<Skyrim.esm OTFT hex>", "hq": [x,y,z,rotZ], "store": [x,y,z,rotZ], "visit": [x,y,z],
//             "workAt": old REFR, "workRadius": f, "visitRadius": f}}
// Patients: the DLL sets the actor value `av` to 1 on the generic worker actors that are injured/sick; a Sleep package
// (copy of a vanilla one, any time, beds in the HQ owned by the faction EE_smc_patients) only runs while av == 1.
// Medic: own NPC (copy, monk robes) placed in the storage cell; the DLL moves him to his HQ marker while hired. Package 1
// (while the global EE_smc_patients >= 1): sandbox close to the marker EE_smc_medicvisit, which the DLL moves next to
// the patient being visited. Package 2: sandbox at his work table (alchemy).
if (spec?["health"] is JsonObject he)
{
    var skyrimKey = ModKey.FromNameAndExtension("Skyrim.esm");
    var sky = SkyrimMod.CreateFromBinaryOverlay(Path.Combine(dataDir, "Skyrim.esm"), SkyrimRelease.SkyrimSE);
    var allRefs = mod.Cells.Records.SelectMany(b => b.SubBlocks).SelectMany(sb => sb.Cells)
        .SelectMany(c => c.Persistent.Concat(c.Temporary).Select(p => (c, p))).ToList();
    var cells = mod.Cells.Records.SelectMany(b => b.SubBlocks).SelectMany(sb => sb.Cells).ToList();
    var hqCell = cells.First(c => c.FormKey == Old((string)he["hqCell"]!));
    var stCell = cells.First(c => c.FormKey == Old((string)he["storeCell"]!));
    var av = Enum.Parse<ActorValue>((string)he["av"]!);

    var fac = new Faction(new FormKey(key, next++), SkyrimRelease.SkyrimSE) { EditorID = "EE_smc_patients" };
    mod.Factions.Add(fac);
    var glob = new GlobalShort(new FormKey(key, next++), SkyrimRelease.SkyrimSE) { EditorID = "EE_smc_patients", Data = 0 };
    mod.Globals.Add(glob);
    report.Add($"health: faction {fac.FormKey.ID:X6}, global {glob.FormKey.ID:X6}");

    foreach (var hex in he["beds"]!.AsArray().Select(x => (string)x!))
    {
        var bed = (PlacedObject)allRefs.First(x => x.p.FormKey == Old(hex)).p;
        bed.Owner.SetTo(fac.FormKey);
    }
    report.Add($"health: {he["beds"]!.AsArray().Count} beds owned by EE_smc_patients");

    // patient sleep package: any time, any bed in the HQ cell
    var sleepSrc = sky.Packages.First(p => p.FormKey.ID == Convert.ToUInt32((string)he["sleepFrom"]!, 16));
    var sleep = (Package)sleepSrc.DeepCopy();
    sleep = (Package)sleep.Duplicate(new FormKey(key, next++));
    sleep.EditorID = "EE_smc_patientsleep";
    sleep.ScheduleMonth = -1; sleep.ScheduleDayOfWeek = Package.DayOfWeek.Any; sleep.ScheduleDate = 0; sleep.ScheduleHour = -1; sleep.ScheduleMinute = -1; sleep.ScheduleDurationInMinutes = 0;
    foreach (var d in sleep.Data.Values.OfType<PackageDataLocation>())
        d.Location = new LocationTargetRadius { Target = new LocationCell { Link = new FormLink<ICellGetter>(hqCell.FormKey) }, Radius = 0 };
    sleep.Conditions.Clear();
    sleep.Conditions.Add(new ConditionFloat { CompareOperator = CompareOperator.EqualTo, ComparisonValue = 1, Data = new GetActorValueConditionData { ActorValue = av } });
    mod.Packages.Add(sleep);
    foreach (var hex in he["workerNpcs"]!.AsArray().Select(x => (string)x!))
    {
        var npc = mod.Npcs.First(n => n.FormKey == Old(hex));
        npc.Packages.Insert(0, new FormLink<IPackageGetter>(sleep.FormKey));
        npc.Factions.Add(new RankPlacement { Faction = new FormLink<IFactionGetter>(fac.FormKey), Rank = 0 });
        report.Add($"health: npc {npc.EditorID}: + package {sleep.FormKey.ID:X6} (sleep while {av} == 1), + faction");
    }

    // medic
    var me = he["medic"]!;
    var src = mod.Npcs.First(n => n.FormKey == Old((string)me["npcFrom"]!));
    var medic = (Npc)src.Duplicate(new FormKey(key, next++));
    medic.EditorID = "EE_smc_medic";
    medic.Name = "Company Medic";
    medic.DefaultOutfit.SetTo(new FormKey(skyrimKey, Convert.ToUInt32((string)me["outfit"]!, 16)));
    mod.Npcs.Add(medic);
    PlacedObject Marker(string edid, JsonNode v, Cell cell, bool persistent)
    {
        var a = v.AsArray().Select(x => (float)x!).ToArray();
        var po = new PlacedObject(new FormKey(key, next++), SkyrimRelease.SkyrimSE)
        { EditorID = edid, Placement = new Placement { Position = new P3Float(a[0], a[1], a[2]), Rotation = new P3Float(0, 0, (a.Length > 3 ? a[3] : 0) * MathF.PI / 180f) } };
        po.Base.SetTo(new FormKey(skyrimKey, 0x3B));  // XMarker
        if (persistent) { po.MajorRecordFlagsRaw |= 0x400; cell.Persistent.Add(po); } else cell.Temporary.Add(po);
        return po;
    }
    var hqM = Marker("EE_smc_medichq", me["hq"]!, hqCell, true);
    var stM = Marker("EE_smc_medicstore", me["store"]!, stCell, true);
    var visit = Marker("EE_smc_medicvisit", me["visit"]!, hqCell, true);
    var sbSrc = mod.Packages.First(p => p.FormKey == Old((string)he["sandboxFrom"]!));
    Package Sandbox(string edid, FormKey center, uint radius, bool furniture)
    {
        var pk = (Package)sbSrc.Duplicate(new FormKey(key, next++));
        pk.EditorID = edid;
        int n = 0;
        foreach (var d in pk.Data.Values.OfType<PackageDataLocation>())
        { d.Location = new LocationTargetRadius { Target = new LocationTarget { Link = new FormLink<IPlacedGetter>(center) }, Radius = radius }; n++; }
        if (n != 1) throw new Exception($"health: sandbox copy has {n} location inputs");
        // SandboxWorking inputs (see delivery): 1 eating, 3 sleeping, 4 conversation, 5 idle markers, 6 sitting, 7 wandering, 31 special furniture
        foreach (var (ix, val) in new (sbyte, bool)[] { (1, false), (3, false), (4, false), (5, !furniture ? false : true), (6, furniture), (7, !furniture), (31, furniture) })
            if (pk.Data.TryGetValue(ix, out var dd) && dd is PackageDataBool b) b.Data = val;
        mod.Packages.Add(pk);
        return pk;
    }
    var pVisit = Sandbox("EE_smc_medicvisitpackage", visit.FormKey, (uint)(int)me["visitRadius"]!, false);
    pVisit.Conditions.Clear();
    var gd = new GetGlobalValueConditionData();
    gd.Global.Link.SetTo(glob.FormKey);
    pVisit.Conditions.Add(new ConditionFloat { CompareOperator = CompareOperator.GreaterThanOrEqualTo, ComparisonValue = 1, Data = gd });
    var pWork = Sandbox("EE_smc_medicworkpackage", Old((string)me["workAt"]!), (uint)(int)me["workRadius"]!, true);
    pWork.Conditions.Clear();
    medic.Packages.Clear();
    medic.Packages.Add(pVisit.FormKey);
    medic.Packages.Add(pWork.FormKey);
    var ach = new PlacedNpc(new FormKey(key, next++), SkyrimRelease.SkyrimSE)
    { EditorID = "EE_smc_medicactor", Placement = new Placement { Position = stM.Placement!.Position, Rotation = stM.Placement.Rotation } };
    ach.Base.SetTo(medic.FormKey);
    ach.MajorFlags |= PlacedNpc.MajorFlag.Persistent;
    stCell.Persistent.Add(ach);
    report.Add($"health: medic npc {medic.FormKey.ID:X6} (copy of {src.EditorID}), actor {ach.FormKey.ID:X6}, hq marker {hqM.FormKey.ID:X6}, store marker {stM.FormKey.ID:X6}, visit marker {visit.FormKey.ID:X6}, packages visit {pVisit.FormKey.ID:X6} / work {pWork.FormKey.ID:X6}");
}

// ---- 2f. own script names (23.12.): "renameScripts": {"<old>": "<new>"}. EE_forsale is shared with My Little Shop and
// The Booksmith (same original author); shipping a changed EE_forsale.pex hijacked their for-sale signs.
if (spec?["renameScripts"] is JsonObject rs)
{
    foreach (var r in mod.EnumerateMajorRecords().OfType<IHaveVirtualMachineAdapter>())
    {
        if (r.VirtualMachineAdapter is not { } vm) continue;
        foreach (var s in vm.Scripts)
            foreach (var (from, to) in rs)
                if (string.Equals(s.Name, from, StringComparison.OrdinalIgnoreCase))
                {
                    report.Add($"script rename: {((IMajorRecordGetter)r).FormKey.ID:X6} {((IMajorRecordGetter)r).EditorID} {s.Name} -> {to}");
                    s.Name = to!.GetValue<string>();
                }
    }
}

// ---- 2g. message texts (29.12.): "messageTexts": {"<MESG EditorID>": "<new text>"}. The sign's fallback dialog still
// said "Costs 40,000 Gold" (original mod) and "You don't have enough." also when the SKSE plugin was simply not loaded.
if (spec?["messageTexts"] is JsonObject mt)
{
    foreach (var (edid, txt) in mt)
    {
        var msg = mod.Messages.FirstOrDefault(m => string.Equals(m.EditorID, edid, StringComparison.OrdinalIgnoreCase));
        if (msg == null) { report.Add($"message text: {edid} NOT FOUND"); Console.WriteLine($"message {edid} not found"); continue; }
        report.Add($"message text: {msg.FormKey.ID:X6} {edid}: \"{msg.Description}\" -> \"{txt}\"");
        msg.Description = txt!.GetValue<string>();
    }
}

// ---- 3. remap all links, write, patch headers ----
var ownSet = own.ToHashSet();
foreach (var dead in mod.EnumerateMajorRecords().SelectMany(r => r.EnumerateFormLinks()).Select(l => l.FormKey)
    .Where(k => k.ModKey == key && !k.IsNull && !ownSet.Contains(k) && !map.ContainsValue(k) && k.ID > 0xFFF).Distinct().ToList())
{ map[dead] = FormKey.Null; report.Add($"dead link to {dead.ID:X6} (missing already in the original) set to null"); }
mod.RemapLinks(map);
mod.ModHeader.Stats.Version = 1.7f;  // header 1.70: plain Skyrim 1.5.97 does not load 1.71 plugins
mod.ModHeader.Stats.NextFormID = next;
var tmp = Path.Combine(outDir, "SMC.tmp.esp");
mod.WriteToBinary(tmp, new BinaryWriteParameters
{
    FormIDCompaction = FormIDCompactionOption.NoCheck, FormIDUniqueness = FormIDUniquenessOption.NoCheck,
    NextFormID = NextFormIDOption.NoCheck, ModKey = ModKeyOption.NoCheck,
    MastersListContent = MastersListContentOption.NoCheck,
    MastersListOrdering = new MastersListOrderingByLoadOrder(mod.ModHeader.MasterReferences.Select(m => m.Master).ToList()),
});
var bytes = File.ReadAllBytes(tmp);
var mIdx = (uint)mod.ModHeader.MasterReferences.Count << 24;
var full = map.Where(kv => !kv.Value.IsNull).ToDictionary(kv => mIdx | kv.Key.ID, kv => mIdx | kv.Value.ID);
int patchedRec = 0, patchedGrp = 0;
void Walk(int i, int end)
{
    while (i < end)
    {
        var t = System.Text.Encoding.ASCII.GetString(bytes, i, 4);
        var sz = BitConverter.ToInt32(bytes, i + 4);
        if (t == "GRUP")
        {
            var gt = BitConverter.ToInt32(bytes, i + 12);
            if (gt >= 6 && gt <= 10) { var lab = BitConverter.ToUInt32(bytes, i + 8); if (full.TryGetValue(lab, out var nl)) { BitConverter.GetBytes(nl).CopyTo(bytes, i + 8); patchedGrp++; } }
            Walk(i + 24, i + sz); i += sz; continue;
        }
        var fid = BitConverter.ToUInt32(bytes, i + 12);
        if (t == "TES4")
        {
            var fl = BitConverter.ToUInt32(bytes, i + 8) | 0x200;   // ESL
            BitConverter.GetBytes(fl).CopyTo(bytes, i + 8);
        }
        else if (full.TryGetValue(fid, out var nf)) { BitConverter.GetBytes(nf).CopyTo(bytes, i + 12); patchedRec++; }
        i += 24 + sz;
    }
}
Walk(0, bytes.Length);
var outPath = Path.Combine(outDir, "SMC.esp");
File.WriteAllBytes(outPath, bytes); File.Delete(tmp);
report.Add($"patched {patchedRec} record headers, {patchedGrp} group labels; ESL flag set; next form id {next:X}");

// ---- 4. verify ----
var check = SkyrimMod.CreateFromBinaryOverlay(outPath, SkyrimRelease.SkyrimSE);
var ids = check.EnumerateMajorRecords().Where(r => r.FormKey.ModKey == key).Select(r => r.FormKey).ToHashSet();
var bad = ids.Where(k => k.ID < 0x800 || k.ID > 0xFFF).ToList();
var dangling = check.EnumerateMajorRecords().SelectMany(r => r.EnumerateFormLinks().Select(l => (r, l)))
    .Where(x => x.l.FormKey.ModKey == key && !x.l.FormKey.IsNull && !ids.Contains(x.l.FormKey)).ToList();
report.Add($"verify: {ids.Count} own records, {bad.Count} outside 800..FFF, {dangling.Count} links to missing own records, light flag {check.ModHeader.Flags.HasFlag(SkyrimModHeader.HeaderFlag.Small)}");
foreach (var x in dangling.Take(20)) report.Add($"  dangling: {x.r.FormKey} {x.r.EditorID} -> {x.l.FormKey}");
// raw leftovers of old full ids (could be data that Mutagen does not see as a link)
var oldSet = own.Select(k => mIdx | k.ID).ToHashSet(); int left = 0;
for (int i = 0; i + 4 <= bytes.Length; i++) if (bytes[i + 3] == (byte)(mIdx >> 24) && oldSet.Contains(BitConverter.ToUInt32(bytes, i)) && !full.ContainsValue(BitConverter.ToUInt32(bytes, i))) left++;
report.Add($"verify: {left} raw byte matches of old own ids left (check if > 0)");

var mapJson = new JsonObject();
foreach (var kv in map.Where(k => !k.Value.IsNull).OrderBy(k => k.Key.ID)) mapJson[kv.Key.ID.ToString("X6")] = kv.Value.ID.ToString("X6");
File.WriteAllText(Path.Combine(outDir, "formid-map.json"), mapJson.ToJsonString(new JsonSerializerOptions { WriteIndented = true }) + "\n");
File.WriteAllLines(Path.Combine(outDir, "SmcBuilder.report.txt"), report);
File.WriteAllText(Path.Combine(outDir, "preview.json"), System.Text.Json.JsonSerializer.Serialize(preview));
foreach (var l in report) Console.WriteLine(l);
return bad.Count == 0 && dangling.Count == 0 ? 0 : 2;
