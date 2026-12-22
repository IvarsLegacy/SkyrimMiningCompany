# FaceGen for the ESL SMC.esp: the original files are named by the old form ids (esp\source\facegen). The game looks
# them up by the new ids (00000xxx), so copy them under the new names; the tint path inside the NIF is patched too.
# Old -> new from SmcBuilder's formid-map.json, plus NPCs that SmcBuilder copied (EXTRA: new id -> old source id).
# Usage: python tools\facegen.py build\esl-d\formid-map.json   -> writes dist\facegen\{meshes,textures}\...
import json, os, sys
proj = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
m = json.load(open(sys.argv[1]))
EXTRA = {'000DD7': '005976', '000DDF': '093C00'}   # EE_smc_workerdelivery (copy of EE_smc_workerfree), EE_smc_medic (copy of EE_smc_workerresearcher)
src = os.path.join(proj, 'esp', 'source', 'facegen')
out = os.path.join(proj, 'dist', 'facegen')
geo = os.path.join(out, 'meshes', 'actors', 'character', 'facegendata', 'facegeom', 'SMC.esp')
tin = os.path.join(out, 'textures', 'actors', 'character', 'facegendata', 'facetint', 'SMC.esp')
os.makedirs(geo, exist_ok=True); os.makedirs(tin, exist_ok=True)
pairs = [(m[f[:-4][2:]], f[:-4][2:]) for f in os.listdir(os.path.join(src, 'geom'))] + list(EXTRA.items())
for new, old in pairs:
    o8, n8 = '00' + old, '00000' + new[-3:]
    nif = open(os.path.join(src, 'geom', o8 + '.NIF'), 'rb').read()
    k = nif.count(o8.encode() + b'.dds')
    if k != 1: raise SystemExit(f'{o8}.NIF: {k} tint paths')
    open(os.path.join(geo, n8 + '.NIF'), 'wb').write(nif.replace(o8.encode() + b'.dds', n8.encode() + b'.dds'))
    open(os.path.join(tin, n8 + '.dds'), 'wb').write(open(os.path.join(src, 'tint', o8 + '.dds'), 'rb').read())
    print(f'{o8} -> {n8}')
