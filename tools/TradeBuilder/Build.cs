// Builds SMC_Trade.esp. Ids: masterpieces 800-805, HQ displays 810-815 (refs), shop workers 900 + 16 * shop + k (refs),
// everything else from A00 on in creation order. See src\trade.h for the ids the DLL uses.
using System.Text.Json.Nodes;
using Mutagen.Bethesda;
using Mutagen.Bethesda.Plugins;
using Mutagen.Bethesda.Plugins.Binary.Parameters;
using Mutagen.Bethesda.Plugins.Records;
using Mutagen.Bethesda.Skyrim;
using Noggog;
using Activator = Mutagen.Bethesda.Skyrim.Activator;

static class Build
{
    static readonly ModKey Sky = ModKey.FromNameAndExtension("Skyrim.esm");
    static readonly ModKey Smc = ModKey.FromNameAndExtension("SMC.esp");
    static FormKey SkyK(uint id) => new FormKey(Sky, id);
    static float Rad(double deg) => (float)(deg * Math.PI / 180.0);
    static uint Hex(JsonNode n) => Convert.ToUInt32((string)n!, 16);

    public static int Run(string dataDir, string outDir, string specPath)
    {
        var spec = JsonNode.Parse(File.ReadAllText(specPath))!;
        Directory.CreateDirectory(outDir);
        var report = new List<string>();
        var skyrim = SkyrimMod.CreateFromBinaryOverlay(Path.Combine(dataDir, "Skyrim.esm"), SkyrimRelease.SkyrimSE);
        var smc = SkyrimMod.CreateFromBinaryOverlay(Path.Combine(dataDir, "SMC.esp"), SkyrimRelease.SkyrimSE);
        var key = ModKey.FromNameAndExtension("SMC_Trade.esp");
        var mod = new SkyrimMod(key, SkyrimRelease.SkyrimSE);
        mod.ModHeader.Flags |= SkyrimModHeader.HeaderFlag.Small;
        mod.ModHeader.Author = "IvarsLegacy";
        mod.ModHeader.Description = "Skyrim Mining Company - Trade & Achievements (add-on). Needs SMC.esp and SkyrimMiningCompany.dll.";
        uint next = 0xA00;
        FormKey New() => new FormKey(key, next++);
        FormKey Fixed(uint id) => new FormKey(key, id);

        // ---------------- masterpieces (800-805) ----------------
        var mpSrc = new (uint id, string name, string edid)[] {
            (0x0139B1, "Company Blade", "SMC_MasterpieceBlade"), (0x013961, "Company Cuirass", "SMC_MasterpieceCuirass"),
            (0x013964, "Company Shield", "SMC_MasterpieceShield"), (0x013963, "Company Helmet", "SMC_MasterpieceHelmet"),
            (0x013962, "Company Gauntlets", "SMC_MasterpieceGauntlets"), (0x013960, "Company Boots", "SMC_MasterpieceBoots") };
        var mpModel = new string[6];
        for (int i = 0; i < 6; ++i)
        {
            var fk = Fixed(0x800 + (uint)i);
            if (i == 0)
            {
                var src = skyrim.Weapons.First(w => w.FormKey.ID == mpSrc[i].id);
                var w = (Weapon)src.Duplicate(fk);
                w.EditorID = mpSrc[i].edid; w.Name = mpSrc[i].name;
                mod.Weapons.Add(w);
                mpModel[i] = src.Model!.File.DataRelativePath.ToString();
            }
            else
            {
                var src = skyrim.Armors.First(a => a.FormKey.ID == mpSrc[i].id);
                var a = (Armor)src.Duplicate(fk);
                a.EditorID = mpSrc[i].edid; a.Name = mpSrc[i].name;
                mod.Armors.Add(a);
                mpModel[i] = src.WorldModel!.Male!.Model!.File.DataRelativePath.ToString();
            }
            report.Add($"masterpiece {fk.ID:X3} {mpSrc[i].name} (copy of {mpSrc[i].id:X6})");
        }

        // ---------------- activators ----------------
        Activator Acti(string edid, string name, string model, string? page)
        {
            var a = new Activator(New(), SkyrimRelease.SkyrimSE) { EditorID = edid, Name = name, Model = new Model { File = model } };
            a.ObjectBounds = new ObjectBounds { First = new P3Int16(-30, -30, 0), Second = new P3Int16(30, 30, 20) };
            a.VirtualMachineAdapter = new VirtualMachineAdapter();
            var s = new ScriptEntry { Name = "SMC_TradeStation" };
            if (page != null) s.Properties.Add(new ScriptStringProperty { Name = "Page", Data = page });
            a.VirtualMachineAdapter.Scripts.Add(s);
            mod.Activators.Add(a);
            return a;
        }
        const string Ledger = @"Clutter\Quest\TGRBusinessLedger.nif";
        var aTrade = Acti("SMC_TradeLedgerHQ", "Trade Ledger", Ledger, "shops");
        var aAch = Acti("SMC_AchievementLedger", "Company Achievements", Ledger, "achievements");
        var aShopLedger = Acti("SMC_WorkshopLedger", "Workshop Ledger", Ledger, null);
        var aSign = Acti("SMC_WorkshopSign", "Workshop for Sale", @"TheSMC\PropertySign.nif", null);
        ScriptEntry PageScript(string page) => new ScriptEntry { Name = "SMC_TradeStation", Properties = { new ScriptStringProperty { Name = "Page", Data = page } } };

        // display statics (models of the masterpieces)
        var dispStat = new FormKey[6];
        for (int i = 0; i < 6; ++i)
        {
            var st = new Static(New(), SkyrimRelease.SkyrimSE) { EditorID = $"SMC_DisplayMasterpiece{i}", Model = new Model { File = mpModel[i] } };
            st.ObjectBounds = new ObjectBounds { First = new P3Int16(-40, -40, -10), Second = new P3Int16(40, 40, 40) };
            mod.Statics.Add(st);
            dispStat[i] = st.FormKey;
        }

        // ---------------- workers: templated on the SMC blacksmiths (face from SMC.esp), own sandbox package ----------------
        var smcSmiths = smc.Npcs.Where(n => (n.EditorID ?? "").StartsWith("EE_smc_workersmelting")).OrderBy(n => n.EditorID).ToList();
        var smcFree = smc.Npcs.First(n => n.EditorID == "EE_smc_workerfree");
        string[] shopTitle = { "Weaponsmith", "Armorer", "Shieldwright", "Helmsmith", "Leatherworker" };
        var workerBase = new FormKey[5, 4];
        for (int s = 0; s < 5; ++s)
            for (int k = 0; k < 4; ++k)
            {
                var src = k < smcSmiths.Count ? smcSmiths[k] : smcFree;
                var n = (Npc)src.Duplicate(New());
                n.EditorID = $"SMC_ShopWorker{s}{k}";
                n.Name = k == 0 ? $"Master {shopTitle[s]}" : $"{shopTitle[s]} Apprentice";
                n.Template.SetTo(src.FormKey);
                n.Configuration.TemplateFlags = NpcConfiguration.TemplateFlag.Traits;
                n.Packages.Clear();
                n.Packages.Add(SkyK(0x0996E1));  // DefaultSandboxEditorLocation512NoWeapons
                n.VirtualMachineAdapter = null;
                n.Factions.Clear();
                mod.Npcs.Add(n);
                workerBase[s, k] = n.FormKey;
            }

        // ---------------- shop interiors: copies of Warmaiden's without people, goods and containers ----------------
        var tplId = Hex(spec["interiorTemplate"]!);
        var tpl = skyrim.Cells.Records.SelectMany(b => b.SubBlocks).SelectMany(sb => sb.Cells).First(c => c.FormKey.ID == tplId);
        var frontId = Hex(spec["interiorFrontDoor"]!); var backId = Hex(spec["interiorBackDoor"]!);
        var linkCache = new ISkyrimModGetter[] { skyrim }.ToImmutableLinkCache();
        bool Skip(IPlacedGetter r, out string why)
        {
            why = "";
            if (r is IPlacedNpcGetter) { why = "npc"; return true; }
            if (r is not IPlacedObjectGetter po) { why = r.GetType().Name; return true; }
            if (!linkCache.TryResolve<IMajorRecordGetter>(po.Base.FormKey, out var b)) { why = "base?"; return true; }
            switch (b)
            {
                case IMiscItemGetter: case IWeaponGetter: case IArmorGetter: case IIngestibleGetter: case IBookGetter: case IIngredientGetter:
                case IAmmunitionGetter: case IKeyGetter: case IScrollGetter: case ISoulGemGetter: case IContainerGetter:
                    why = b.GetType().Name.Replace("BinaryOverlay", ""); return true;
                case ILightGetter l when l.Flags.HasFlag(Light.Flag.CanBeCarried): why = "carry light"; return true;
            }
            return false;
        }

        // goods on racks/shelves/tables stay as decoration: one STAT per item base with the item's model (nothing to take, no free loot)
        var decoStat = new Dictionary<FormKey, FormKey?>();
        FormKey? Deco(IPlacedObjectGetter po)
        {
            if (decoStat.TryGetValue(po.Base.FormKey, out var have)) return have;
            FormKey? res = null;
            if (linkCache.TryResolve<IMajorRecordGetter>(po.Base.FormKey, out var b))
            {
                string? model = b switch
                {
                    IWeaponGetter w => w.Model?.File,
                    IArmorGetter a => a.WorldModel?.Male?.Model?.File ?? a.WorldModel?.Female?.Model?.File,
                    IMiscItemGetter m => m.Model?.File,
                    IAmmunitionGetter am => am.Model?.File,
                    _ => null
                };
                var ob = (b as IObjectBoundedGetter)?.ObjectBounds;
                if (!string.IsNullOrEmpty(model) && ob != null)
                {
                    var st = new Static(New(), SkyrimRelease.SkyrimSE) { EditorID = "SMC_Deco_" + (b.EditorID ?? b.FormKey.ID.ToString("X6")), Model = new Model { File = model } };
                    st.ObjectBounds = new ObjectBounds { First = ob.First, Second = ob.Second };
                    mod.Statics.Add(st);
                    res = st.FormKey;
                }
            }
            decoStat[po.Base.FormKey] = res;
            return res;
        }

        var shops = spec["shops"]!.AsArray();
        var ids = new JsonObject();
        var cellsOut = new List<Cell>();
        var exterior = new List<PlacedObject>();
        var interiorFront = new FormKey[5]; var exteriorDoor = new FormKey[5];
        var shopCells = new Cell[5];
        var frontTpl = tpl.Persistent.Concat(tpl.Temporary).OfType<IPlacedObjectGetter>().First(r => r.FormKey.ID == frontId);
        foreach (var sh in shops)
        {
            int s = (int)sh!["id"]!;
            var cell = new Cell(New(), SkyrimRelease.SkyrimSE)
            {
                EditorID = (string)sh["edid"]!, Name = (string)sh["name"]!,
                Flags = tpl.Flags, Lighting = tpl.Lighting?.DeepCopy(), MajorFlags = tpl.MajorFlags,
            };
            cell.LightingTemplate.SetTo(tpl.LightingTemplate.FormKey);
            cell.AcousticSpace.SetTo(tpl.AcousticSpace.FormKey);
            cell.Music.SetTo(tpl.Music.FormKey);
            cell.Owner.SetTo(SkyK(0x000DB1));  // PlayerFaction: the workshop belongs to the player
            if (tpl.ImageSpace.FormKey != FormKey.Null) cell.ImageSpace.SetTo(tpl.ImageSpace.FormKey);
            var map = new Dictionary<FormKey, FormKey>();
            map[tpl.FormKey] = cell.FormKey;
            var copies = new List<(IMajorRecordGetter src, MajorRecord copy, bool persistent)>();
            int skipped = 0, deco = 0;
            foreach (var (r, pers) in tpl.Persistent.Select(x => (x, true)).Concat(tpl.Temporary.Select(x => (x, false))))
            {
                if (Skip((IPlacedGetter)r, out _))
                {
                    skipped++;
                    if (r is IPlacedObjectGetter it && it.Placement != null && Deco(it) is FormKey dk)
                    {
                        var d = new PlacedObject(New(), SkyrimRelease.SkyrimSE) { Placement = new Placement { Position = it.Placement.Position, Rotation = it.Placement.Rotation } };
                        d.Base.SetTo(dk);
                        if (it.Scale is float sc) d.Scale = sc;
                        cell.Temporary.Add(d); deco++;
                    }
                    continue;
                }
                var c = (MajorRecord)r.Duplicate(New());
                map[r.FormKey] = c.FormKey;
                copies.Add((r, c, pers));
            }
            foreach (var nv in tpl.NavigationMeshes)
            {
                var c = (MajorRecord)nv.Duplicate(New());
                map[nv.FormKey] = c.FormKey;
                copies.Add((nv, c, false));
            }
            foreach (var (src, c, pers) in copies)
            {
                c.RemapLinks(map);
                if (c is PlacedObject po)
                {
                    po.Owner.Clear();
                    po.EditorID = null;
                    if (!po.EnableParent?.Reference.FormKey.IsNull == true && po.EnableParent!.Reference.FormKey.ModKey == Sky) po.EnableParent = null;
                    if (po.LinkedReferences.Any(l => l.Reference.FormKey.ModKey == Sky)) po.LinkedReferences.RemoveWhere(l => l.Reference.FormKey.ModKey == Sky);
                    if (po.LocationReference.FormKey.ModKey == Sky) po.LocationReference.Clear();
                    po.LocationRefTypes = null;
                    if (src.FormKey.ID == frontId) { interiorFront[s] = po.FormKey; po.MajorRecordFlagsRaw |= 0x400; po.Lock = null; }
                    else if (src.FormKey.ID == backId) { po.TeleportDestination = null; po.Lock = new LockData { Level = LockLevel.RequiresKey }; po.MapMarker = null; }
                    else if (po.TeleportDestination != null && !map.ContainsKey(((IPlacedObjectGetter)src).TeleportDestination!.Door.FormKey)) po.TeleportDestination = null;
                    if (pers || src.FormKey.ID == frontId) cell.Persistent.Add(po); else cell.Temporary.Add(po);
                }
                else if (c is NavigationMesh nm) cell.NavigationMeshes.Add(nm);
            }
            report.Add($"shop {s} interior {cell.EditorID}: {copies.Count(x => x.copy is PlacedObject)} refs, {cell.NavigationMeshes.Count} navmeshes copied, {skipped} skipped, {deco} goods kept as decoration");

            // ledger, props, workers
            P3Float V(JsonNode n) => new P3Float((float)n[0]!, (float)n[1]!, (float)n[2]!);
            P3Float R(JsonNode n) => new P3Float(0, 0, Rad((double)n[3]!));
            var lp = spec["interiorLedger"]!;
            var led = new PlacedObject(New(), SkyrimRelease.SkyrimSE) { Placement = new Placement { Position = V(lp), Rotation = R(lp) } };
            led.Base.SetTo(aShopLedger.FormKey);
            led.VirtualMachineAdapter = new VirtualMachineAdapter { Scripts = { PageScript($"shop{s}") } };
            cell.Temporary.Add(led);
            foreach (var pr in spec["interiorProps"]!.AsArray())
            {
                var p = pr!["p"]!;
                var po = new PlacedObject(New(), SkyrimRelease.SkyrimSE) { Placement = new Placement { Position = V(p), Rotation = R(p) } };
                po.Base.SetTo(new FormKey(ModKey.FromNameAndExtension((string)pr["plugin"]!), Hex(pr["base"]!)));
                cell.Temporary.Add(po);
            }
            var wk = spec["workers"]!.AsArray();
            for (int k = 0; k < 4; ++k)
            {
                var ach = new PlacedNpc(Fixed(0x900 + 16 * (uint)s + (uint)k), SkyrimRelease.SkyrimSE) { Placement = new Placement { Position = V(wk[k]!), Rotation = R(wk[k]!) } };
                ach.Base.SetTo(workerBase[s, k]);
                ach.MajorFlags |= PlacedNpc.MajorFlag.Persistent | PlacedNpc.MajorFlag.InitiallyDisabled;
                cell.Persistent.Add(ach);
            }
            shopCells[s] = cell;
            cellsOut.Add(cell);

            // ---- exterior: Farmhouse05, stairs, door, sign, map marker (persistent refs in Tamriel) ----
            float dx = (float)sh["x"]!, dy = (float)sh["y"]!, dz = (float)sh["z"]!;
            float rz = Rad((double)sh["rotZ"]!);
            float fx = MathF.Sin(rz), fy = MathF.Cos(rz), rx = MathF.Cos(rz), ry = -MathF.Sin(rz);
            P3Float W(float right, float fwd, float z) => new P3Float(dx + right * rx + fwd * fx, dy + right * ry + fwd * fy, z);
            float z0 = dz - 200f;  // house origin: ~200 under the ground at the door (measured on the vanilla Farmhouse05)
            PlacedObject Ext(FormKey b, P3Float p, float rot)
            {
                var po = new PlacedObject(New(), SkyrimRelease.SkyrimSE) { Placement = new Placement { Position = p, Rotation = new P3Float(0, 0, rot) } };
                po.Base.SetTo(b);
                po.MajorRecordFlagsRaw |= 0x400;
                exterior.Add(po);
                return po;
            }
            // vanilla 19053: door at house (0, -256, +224), stairs at (21, -530, +211) rotated -90
            Ext(SkyK(0x02A745), W(0, 257, z0), rz);
            Ext(SkyK(0x04D7AF), W(21, -273, z0 + 211), rz - MathF.PI / 2);
            var door = Ext(SkyK(0x012EB1), W(0, 0, z0 + 224), rz);
            exteriorDoor[s] = door.FormKey;
            var sign = Ext(aSign.FormKey, W(260, -420, (float)sh["zSign"]!), rz + MathF.PI);
            sign.VirtualMachineAdapter = new VirtualMachineAdapter { Scripts = { PageScript($"shop{s}") } };
            var mk = Ext(SkyK(0x000010), W(0, -900, (float)sh["zMarker"]! + 30), rz);
            mk.MapMarker = new MapMarker { Name = (string)sh["name"]!, Flags = MapMarker.Flag.Visible | MapMarker.Flag.CanTravelTo, Type = MapMarker.MarkerType.Shack };
            report.Add($"shop {s} exterior: door {door.FormKey.ID:X3} at {door.Placement!.Position} rotZ {sh["rotZ"]}");
            ids[$"shop{s}"] = new JsonObject { ["cell"] = cell.FormKey.ID.ToString("X3"), ["edid"] = cell.EditorID, ["door"] = door.FormKey.ID.ToString("X3"),
                ["sign"] = sign.FormKey.ID.ToString("X3"), ["marker"] = mk.FormKey.ID.ToString("X3"), ["ledger"] = led.FormKey.ID.ToString("X3"), ["inner"] = interiorFront[s].ID.ToString("X3") };
        }
        // doors: exterior <-> interior front door (landing points in front of each door)
        var frontLand = frontTpl.Placement!;
        for (int s = 0; s < 5; ++s)
        {
            var sh = shops[s]!;
            var ext = exterior.First(p => p.FormKey == exteriorDoor[s]);
            var inn = shopCells[s].Persistent.OfType<PlacedObject>().First(p => p.FormKey == interiorFront[s]);
            float rz = Rad((double)sh["rotZ"]!);
            float fx = MathF.Sin(rz), fy = MathF.Cos(rz);
            // arriving outside: 380 in front of the door, facing away from the house
            var outPos = new P3Float((float)sh["x"]! - fx * 380, (float)sh["y"]! - fy * 380, (float)sh["zLanding"]! + 10);
            inn.TeleportDestination = new TeleportDestination { Position = outPos, Rotation = new P3Float(0, 0, rz + MathF.PI) };
            inn.TeleportDestination.Door.SetTo(ext.FormKey);
            // arriving inside: 110 into the room from the Warmaiden's front door (its rotZ 90, the room lies towards +y = rotZ - 90; checked in game)
            var ip = frontLand.Position; var ir = frontLand.Rotation.Z - MathF.PI / 2;
            var inPos = new P3Float(ip.X + MathF.Sin(ir) * 110, ip.Y + MathF.Cos(ir) * 110, ip.Z - 50);
            ext.TeleportDestination = new TeleportDestination { Position = inPos, Rotation = new P3Float(0, 0, ir) };
            ext.TeleportDestination.Door.SetTo(inn.FormKey);
        }

        // ---------------- write cells into blocks ----------------
        foreach (var c in cellsOut)
        {
            int blk = (int)(c.FormKey.ID % 10), sub = (int)((c.FormKey.ID / 10) % 10);
            var block = mod.Cells.Records.FirstOrDefault(b => b.BlockNumber == blk);
            if (block == null) { block = new CellBlock { BlockNumber = blk, GroupType = GroupTypeEnum.InteriorCellBlock }; mod.Cells.Records.Add(block); }
            var sb = block.SubBlocks.FirstOrDefault(x => x.BlockNumber == sub);
            if (sb == null) { sb = new CellSubBlock { BlockNumber = sub, GroupType = GroupTypeEnum.InteriorCellSubBlock }; block.SubBlocks.Add(sb); }
            sb.Cells.Add(c);
        }

        // ---------------- HQ: trade ledger, achievements, masterpiece displays (override of the SMC HQ cell) ----------------
        var hqSrc = smc.Cells.Records.SelectMany(b => b.SubBlocks).SelectMany(sb => sb.Cells).First(c => c.EditorID == "EEsmcheadquarter");
        var hq = hqSrc.DeepCopy(new Cell.TranslationMask(true) { Persistent = false, Temporary = false, NavigationMeshes = false, Landscape = false, Timestamp = false });
        {
            var h = spec["hq"]!;
            P3Float V(JsonNode n) => new P3Float((float)n[0]!, (float)n[1]!, (float)n[2]!);
            P3Float R(JsonNode n) => new P3Float(0, 0, Rad((double)n[3]!));
            PlacedObject Hq(FormKey fk, FormKey b, JsonNode p, bool pers)
            {
                var po = new PlacedObject(fk, SkyrimRelease.SkyrimSE) { Placement = new Placement { Position = V(p), Rotation = R(p) } };
                po.Base.SetTo(b);
                if (pers) { po.MajorRecordFlagsRaw |= 0x400; hq.Persistent.Add(po); } else hq.Temporary.Add(po);
                return po;
            }
            foreach (var tb in h["tables"]!.AsArray()) Hq(New(), SkyK(0x063DEE), tb!, false);
            Hq(New(), aTrade.FormKey, h["tradeLedger"]!, false);
            Hq(New(), aAch.FormKey, h["achievementBoard"]!, false);
            var disp = h["display"]!.AsArray();
            for (int i = 0; i < 6; ++i)
            {
                var po = Hq(Fixed(0x810 + (uint)i), dispStat[i], disp[i]!, true);
                po.MajorRecordFlagsRaw |= 0x800;  // initially disabled: the DLL shows it once the masterpiece is made
            }
        }
        int hb = (int)(hqSrc.FormKey.ID % 10), hs = (int)((hqSrc.FormKey.ID / 10) % 10);
        {
            var block = mod.Cells.Records.FirstOrDefault(b => b.BlockNumber == hb);
            if (block == null) { block = new CellBlock { BlockNumber = hb, GroupType = GroupTypeEnum.InteriorCellBlock }; mod.Cells.Records.Add(block); }
            var sb = block.SubBlocks.FirstOrDefault(x => x.BlockNumber == hs);
            if (sb == null) { sb = new CellSubBlock { BlockNumber = hs, GroupType = GroupTypeEnum.InteriorCellSubBlock }; block.SubBlocks.Add(sb); }
            sb.Cells.Add(hq);
        }

        // ---------------- Tamriel: persistent refs ----------------
        // take the winning vanilla version of Tamriel (Update.esm changes the worldspace record and its persistent cell)
        var update = SkyrimMod.CreateFromBinaryOverlay(Path.Combine(dataDir, "Update.esm"), SkyrimRelease.SkyrimSE);
        var tam = update.Worldspaces.FirstOrDefault(w => w.FormKey == SkyK(0x3C)) ?? skyrim.Worldspaces.First(w => w.FormKey == SkyK(0x3C));
        if (tam.TopCell == null) tam = skyrim.Worldspaces.First(w => w.FormKey == SkyK(0x3C));
        report.Add($"Tamriel record from {(update.Worldspaces.Any(w => w.FormKey == SkyK(0x3C)) ? "Update.esm" : "Skyrim.esm")}, top cell from {(ReferenceEquals(tam.TopCell, null) ? "?" : tam == null ? "?" : "same")}");
        var wOut = tam.DeepCopy(new Worldspace.TranslationMask(true) { SubCells = false, TopCell = false });
        var top = tam.TopCell!.DeepCopy(new Cell.TranslationMask(true) { Persistent = false, Temporary = false, NavigationMeshes = false, Landscape = false, Timestamp = false });
        foreach (var p in exterior) top.Persistent.Add(p);
        wOut.TopCell = top;
        mod.Worldspaces.Add(wOut);

        mod.ModHeader.Stats.Version = 1.7f;  // header 1.70: plain Skyrim 1.5.97 does not load 1.71 plugins
        mod.ModHeader.Stats.NextFormID = next;
        var outPath = Path.Combine(outDir, "SMC_Trade.esp");
        mod.WriteToBinary(outPath, new BinaryWriteParameters { MastersListOrdering = new MastersListOrderingByLoadOrder(new[] { Sky, ModKey.FromNameAndExtension("Update.esm"), ModKey.FromNameAndExtension("Dawnguard.esm"), ModKey.FromNameAndExtension("HearthFires.esm"), ModKey.FromNameAndExtension("Dragonborn.esm"), Smc }) });
        // verify
        var check = SkyrimMod.CreateFromBinaryOverlay(outPath, SkyrimRelease.SkyrimSE);
        var own = check.EnumerateMajorRecords().Where(r => r.FormKey.ModKey == key).Select(r => r.FormKey).ToHashSet();
        var bad = own.Where(k => k.ID < 0x800 || k.ID > 0xFFF).ToList();
        var dangling = check.EnumerateMajorRecords().SelectMany(r => r.EnumerateFormLinks().Select(l => (r, l))).Where(x => x.l.FormKey.ModKey == key && !x.l.FormKey.IsNull && !own.Contains(x.l.FormKey)).ToList();
        report.Add($"verify: {own.Count} own records (next {next:X}), {bad.Count} outside 800..FFF, {dangling.Count} dangling, light {check.ModHeader.Flags.HasFlag(SkyrimModHeader.HeaderFlag.Small)}, masters {string.Join(",", check.ModHeader.MasterReferences.Select(m => m.Master.FileName))}");
        foreach (var x in dangling.Take(20)) report.Add($"  dangling: {x.r.FormKey} {x.r.EditorID} -> {x.l.FormKey}");
        File.WriteAllLines(Path.Combine(outDir, "TradeBuilder.report.txt"), report);
        ids["tradeLedger"] = aTrade.FormKey.ID.ToString("X3"); ids["achievementLedger"] = aAch.FormKey.ID.ToString("X3");
        File.WriteAllText(Path.Combine(outDir, "trade-ids.json"), ids.ToJsonString(new System.Text.Json.JsonSerializerOptions { WriteIndented = true }));
        foreach (var l in report) Console.WriteLine(l);
        return bad.Count == 0 && dangling.Count == 0 && next <= 0x1000 ? 0 : 2;
    }
}
