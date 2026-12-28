# Inter z cyframi stałej szerokości: podmienia cyfry w cmap na ich odmiany „tnum", bo LVGL nie zna funkcji OpenType.
import sys
from fontTools.ttLib import TTFont

src, dst = sys.argv[1:3]
f = TTFont(src)
gsub = f['GSUB'].table
sub = {}
for rec in gsub.FeatureList.FeatureRecord:
    if rec.FeatureTag == 'tnum':
        for i in rec.Feature.LookupListIndex:
            for st in gsub.LookupList.Lookup[i].SubTable:
                st = getattr(st, 'ExtSubTable', st)
                sub.update(getattr(st, 'mapping', {}))
assert sub, 'font bez tnum'
for t in f['cmap'].tables:
    if t.isUnicode():
        for c in range(0x30, 0x3A):
            t.cmap[c] = sub.get(t.cmap[c], t.cmap[c])
f.save(dst)
