import sys, zipfile, os

# Usage:  python make_model_pack.py /path/to/oot.o2r
# Makes model_pack.zip (only the item / Link-hand files) + model_index.txt, small enough to upload.

KEYS = ["object_link_child/", "object_link_boy/", "gameplay_keep/", "object_gi_", "icon_item_static/"]

if len(sys.argv) < 2:
    print("usage: python make_model_pack.py oot.o2r")
    sys.exit(1)

src = sys.argv[1]
if not os.path.exists(src):
    print("file not found:", src)
    sys.exit(1)

n = total = 0
with zipfile.ZipFile(src) as zin, \
     zipfile.ZipFile("model_pack.zip", "w", zipfile.ZIP_DEFLATED) as zout, \
     open("model_index.txt", "w", encoding="utf-8") as idx:
    names = zin.namelist()
    print("entries in", src, ":", len(names))
    for name in names:
        if any(k in name for k in KEYS):
            data = zin.read(name)
            zout.writestr(name, data)
            idx.write("%s\t%d\n" % (name, len(data)))
            n += 1
            total += len(data)

print("copied", n, "files,", total // 1024, "KB")
print("size of model_pack.zip:", os.path.getsize("model_pack.zip") // 1024, "KB")
if n == 0:
    print("nothing matched - send me the first 30 names instead:")
    for name in names[:30]:
        print(name)
