# widths.py IMAGE... : stroke widths in pixels, from the runs of dark pixels
# along rows (strokes running north-south) and along columns (strokes running east-west);
# 10th percentile of the runs, as oblique crossings give longer runs
import sys
import numpy as np
from PIL import Image
def runs(a):
    out = []
    for line in a:
        n = 0
        for v in line:
            if v: n += 1
            elif n: out.append(n); n = 0
    return [r for r in out if r <= 40]
for f in sys.argv[1:]:
    a = np.array(Image.open(f).convert('L')) < 128
    h, v = runs(a), runs(a.T)
    print(f'{f.split("/")[-2]+"/"+f.split("/")[-1]:28s} across N-S strokes {np.percentile(h,10):5.1f} px   across E-W strokes {np.percentile(v,10):5.1f} px')
