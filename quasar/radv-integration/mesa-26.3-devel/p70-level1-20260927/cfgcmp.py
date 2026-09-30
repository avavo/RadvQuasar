import sys, os
base, scene = sys.argv[1], sys.argv[2]
def files(tag):
    d = os.path.join(base, tag)
    return {x: os.path.join(d, x) for x in os.listdir(d) if x.startswith(scene + "__") and x.endswith(".bin")}
st = files("stock")
for tag in sorted(os.listdir(base)):
    if tag == "stock": continue
    q = files(tag)
    for name in sorted(st):
        bpp = int(name.rsplit("__", 1)[1].split(".")[0])
        s = open(st[name], "rb").read()
        if name not in q: print(f"{tag:14} {name.split('__')[1]:10} missing"); continue
        b = open(q[name], "rb").read()
        n = len(s) // bpp
        diff = [i for i in range(n) if s[bpp*i:bpp*i+bpp] != b[bpp*i:bpp*i+bpp]]
        mx = max((max(abs(x-y) for x, y in zip(s[bpp*i:bpp*i+bpp], b[bpp*i:bpp*i+bpp])) for i in diff), default=0)
        print(f"{tag:14} {name.split('__')[1]:10} differ={len(diff):6}/{n} max={mx:3}")
