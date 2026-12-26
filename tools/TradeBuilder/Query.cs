// Query modes of TradeBuilder (look up vanilla templates without the Creation Kit).
using Mutagen.Bethesda;
using Mutagen.Bethesda.Plugins;
using Mutagen.Bethesda.Plugins.Records;
using Mutagen.Bethesda.Plugins.Order;
using Mutagen.Bethesda.Plugins.Cache;
using Mutagen.Bethesda.Skyrim;

static class Query
{
    static string T(object o) => o.GetType().Name.Replace("BinaryOverlay", "");

    public static int Run(string[] a)
    {
        var data = a[1];
        if (a[0] == "--find")  // --find <Data> <plugin> <edid filter> [type]
        {
            using var m = SkyrimMod.CreateFromBinaryOverlay(Path.Combine(data, a[2]), SkyrimRelease.SkyrimSE);
            foreach (var r in m.EnumerateMajorRecords().Where(r => (r.EditorID ?? "").Contains(a[3], StringComparison.OrdinalIgnoreCase) && (a.Length < 5 || T(r) == a[4])).Take(400))
            {
                string extra = r switch
                {
                    IArmorGetter ar => $" name={ar.Name?.String} slots={ar.BodyTemplate?.FirstPersonFlags} model={ar.WorldModel?.Male?.Model?.File}",
                    IWeaponGetter w => $" name={w.Name?.String} model={w.Model?.File}",
                    IStaticGetter s => $" model={s.Model?.File}",
                    IActivatorGetter ac => $" name={ac.Name?.String} model={ac.Model?.File}",
                    IFurnitureGetter f => $" name={f.Name?.String} model={f.Model?.File}",
                    IDoorGetter d => $" name={d.Name?.String} model={d.Model?.File}",
                    INpcGetter n => $" name={n.Name?.String}",
                    ICellGetter c => $" name={c.Name?.String}",
                    _ => ""
                };
                if (r is IObjectBoundedGetter obg && obg.ObjectBounds is { } ob) extra += $" obnd=[{ob.First.X},{ob.First.Y},{ob.First.Z}..{ob.Second.X},{ob.Second.Y},{ob.Second.Z}]";
                Console.WriteLine($"{r.FormKey.ID:X6} {T(r)} {r.EditorID}{extra}");
            }
            return 0;
        }
        if (a[0] == "--cell")  // --cell <Data> <plugin> <cell id hex>: refs of an interior cell
        {
            var names = new[] { "Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm", "Dragonborn.esm", a[2] }.Distinct().ToList();
            var mods = names.Select(n => (ISkyrimModGetter)SkyrimMod.CreateFromBinaryOverlay(Path.Combine(data, n), SkyrimRelease.SkyrimSE)).ToList();
            var cache = mods.ToImmutableLinkCache();
            var mod = mods.First(x => string.Equals(x.ModKey.FileName.String, a[2], StringComparison.OrdinalIgnoreCase));
            var id = new FormKey(mod.ModKey, Convert.ToUInt32(a[3], 16));
            var cell = mod.Cells.Records.SelectMany(b => b.SubBlocks).SelectMany(s => s.Cells).First(c => c.FormKey == id);
            Console.WriteLine($"cell {cell.EditorID} '{cell.Name?.String}' light={cell.LightingTemplate.FormKey} loc={cell.Location.FormKey} owner={cell.Owner.FormKey} navm={cell.NavigationMeshes.Count}");
            foreach (var r in cell.Persistent.Concat(cell.Temporary))
            {
                string be = "", bt = "";
                FormKey bk = r is IPlacedObjectGetter po ? po.Base.FormKey : r is IPlacedNpcGetter pn ? pn.Base.FormKey : FormKey.Null;
                if (!bk.IsNull && cache.TryResolve<IMajorRecordGetter>(bk, out var b)) { be = b.EditorID ?? ""; bt = r is IPlacedNpcGetter ? "NPC" : T(b); }
                var p = (r as IPlacedGetter)?.Placement;
                string own = r is IPlacedObjectGetter q && !q.Owner.IsNull ? " owned" : "";
                string tel = r is IPlacedObjectGetter q2 && q2.TeleportDestination != null ? $" ->{q2.TeleportDestination.Door.FormKey}" : "";
                Console.WriteLine($"  {r.FormKey.ID:X6} {T(r).Replace("Placed", "")} {bt} {be} pos=({p?.Position.X:F0},{p?.Position.Y:F0},{p?.Position.Z:F0}) rz={(p?.Rotation.Z ?? 0) * 180 / MathF.PI:F0}{own}{tel}");
            }
            return 0;
        }
        if (a[0] == "--near")  // --near <Data> <plugin> <ref id hex> <radius>: Tamriel refs around a placed ref
        {
            var names = new[] { "Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm", "Dragonborn.esm", a[2] }.Distinct().ToList();
            var mods = names.Select(n => (ISkyrimModGetter)SkyrimMod.CreateFromBinaryOverlay(Path.Combine(data, n), SkyrimRelease.SkyrimSE)).ToList();
            var cache = mods.ToImmutableLinkCache();
            var mod = mods.First(x => string.Equals(x.ModKey.FileName.String, a[2], StringComparison.OrdinalIgnoreCase));
            var all = new List<IPlacedGetter>();
            foreach (var w in mod.Worldspaces)
            {
                if (w.TopCell != null) all.AddRange(w.TopCell.Persistent.OfType<IPlacedGetter>().Concat(w.TopCell.Temporary.OfType<IPlacedGetter>()));
                foreach (var b in w.SubCells) foreach (var sb in b.Items) foreach (var c in sb.Items)
                    all.AddRange(c.Persistent.OfType<IPlacedGetter>().Concat(c.Temporary.OfType<IPlacedGetter>()));
            }
            var id = new FormKey(mod.ModKey, Convert.ToUInt32(a[3], 16));
            var ctr = all.First(r => ((IMajorRecordGetter)r).FormKey == id).Placement!.Position;
            var rad = float.Parse(a[4]);
            foreach (var r in all.Where(r => r.Placement != null && (r.Placement.Position - ctr).Magnitude <= rad))
            {
                var bk = r is IPlacedObjectGetter po ? po.Base.FormKey : r is IPlacedNpcGetter pn ? pn.Base.FormKey : FormKey.Null;
                string be = !bk.IsNull && cache.TryResolve<IMajorRecordGetter>(bk, out var b) ? $"{T(b)} {b.EditorID}" : "?";
                var p = r.Placement!; var d = p.Position - ctr;
                Console.WriteLine($"  {((IMajorRecordGetter)r).FormKey.ID:X6} {be} d=({d.X:F0},{d.Y:F0},{d.Z:F0}) rz={p.Rotation.Z * 180 / MathF.PI:F0} sc={(r as IPlacedObjectGetter)?.Scale}");
            }
            return 0;
        }
        Console.WriteLine("unknown query"); return 1;
    }
}
