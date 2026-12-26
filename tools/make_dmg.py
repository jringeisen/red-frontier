# Makes the disk image players download. Run by make_app.sh:  make_dmg.py <app> <dmg> signed|unsigned
# The look of the window is written straight into the image's .DS_Store, so nobody's Finder is remote-controlled.
import ctypes, os, plistlib, shutil, struct, subprocess, sys, tempfile
app, dmg, kind = sys.argv[1:4]
NAME, repo = "Red Frontier", os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
unsigned = kind == "unsigned"
note = "Read me first.txt"
run = lambda *a: subprocess.run(a, check=True, stdout=subprocess.DEVNULL)

def ds_store(records): # Apple's "buddy" file with one page of records
    records = sorted(records, key=lambda r: (r[0].lower(), r[1]))
    leaf = struct.pack(">II", 0, len(records))
    for name, code, typ, data in records:
        leaf += struct.pack(">I", len(name)) + name.encode("utf-16-be") + code + typ
        leaf += struct.pack(">I", len(data)) + data if typ == b"blob" else data
    power = max(12, (len(leaf) - 1).bit_length()); page = 1 << power
    blocks = [0x800 | 11, 0x20 | 5, page | power] # allocator, tree header, page
    free = [[] for _ in range(32)]
    for p in range(6, 11): free[p].append(1 << p)
    for p in range(12, power): free[p].append(1 << p)
    for p in range(power + 1, 31): free[p].append(1 << p)
    root = struct.pack(">II", 3, 0) + b"".join(struct.pack(">I", b) for b in blocks) + bytes(4 * 253)
    root += struct.pack(">I", 1) + b"\x04DSDB" + struct.pack(">I", 1)
    for f in free: root += struct.pack(">I", len(f)) + b"".join(struct.pack(">I", o) for o in f)
    out = bytearray(4 + 2 * page)
    out[0:4] = struct.pack(">I", 1)
    def put(at, b): out[4 + at:4 + at + len(b)] = b
    put(0, b"Bud1" + struct.pack(">III", 0x800, 0x800, 0x800) + struct.pack(">IIII", 0x100c, 0x87, 0x200b, 0))
    put(0x20, struct.pack(">IIIII", 2, 0, len(records), 1, 0x1000))
    put(0x800, root); put(page, leaf)
    return bytes(out)

def references(path): # how Finder finds the picture: an old alias and a newer bookmark
    cs = ctypes.CDLL("/System/Library/Frameworks/CoreServices.framework/CoreServices")
    cf = ctypes.CDLL("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation")
    ref, handle = (ctypes.c_ubyte * 80)(), ctypes.c_void_p()
    if cs.FSPathMakeRef(path.encode(), ref, None) or cs.FSNewAlias(None, ref, ctypes.byref(handle)): raise SystemExit("No alias for the picture")
    cs.GetHandleSize.restype = ctypes.c_long; cs.GetHandleSize.argtypes = [ctypes.c_void_p]
    alias = ctypes.string_at(ctypes.cast(handle, ctypes.POINTER(ctypes.c_void_p))[0], cs.GetHandleSize(handle))
    P, L = ctypes.c_void_p, ctypes.c_long
    for f, r, a in ((cf.CFURLCreateFromFileSystemRepresentation, P, [P, ctypes.c_char_p, L, ctypes.c_bool]), (cf.CFURLCreateBookmarkData, P, [P, P, ctypes.c_ulong, P, P, P]), (cf.CFDataGetLength, L, [P]), (cf.CFDataGetBytePtr, P, [P])): f.restype = r; f.argtypes = a
    b = path.encode(); d = cf.CFURLCreateBookmarkData(None, cf.CFURLCreateFromFileSystemRepresentation(None, b, len(b), False), 0, None, None, None)
    if not d: raise SystemExit("No bookmark for the picture")
    return alias, ctypes.string_at(cf.CFDataGetBytePtr(d), cf.CFDataGetLength(d))

vol = "/Volumes/" + NAME
if os.path.exists(vol): raise SystemExit(f"A disk called {NAME} is open. Eject it first")
tmp = tempfile.mkdtemp(prefix="rf-", dir="/private/tmp") # a neutral place: the references remember it
try:
    src = tmp + "/src"; os.mkdir(src)
    run("ditto", app, f"{src}/{NAME}.app")
    os.symlink("/Applications", src + "/Applications")
    os.mkdir(src + "/.background"); shutil.copyfile(repo + "/packaging/dmg-background.tiff", src + "/.background/background.tiff")
    if unsigned: shutil.copyfile(f"{repo}/packaging/{note}", f"{src}/{note}")
    run("hdiutil", "create", "-volname", NAME, "-srcfolder", src, "-fs", "HFS+", "-format", "UDRW", "-ov", tmp + "/rw.dmg")
    run("hdiutil", "attach", tmp + "/rw.dmg", "-nobrowse", "-noautoopen", "-noverify")
    try:
        alias, bookmark = references(vol + "/.background/background.tiff")
        w, h = 640, 520 if unsigned else 400
        window = dict(WindowBounds=f"{{{{240, 180}}, {{{w}, {h + 28}}}}}", ShowSidebar=False, ContainerShowSidebar=False, ShowToolbar=False, ShowStatusBar=False, ShowPathbar=False, ShowTabView=False, SidebarWidth=0, PreviewPaneVisibility=False)
        icons = dict(viewOptionsVersion=1, backgroundType=2, backgroundImageAlias=alias, backgroundColorRed=1.0, backgroundColorGreen=1.0, backgroundColorBlue=1.0, gridOffsetX=0.0, gridOffsetY=0.0, gridSpacing=100.0, arrangeBy="none", showIconPreview=True, showItemInfo=False, labelOnBottom=True, textSize=14.0, iconSize=112.0, scrollPositionX=0.0, scrollPositionY=0.0)
        pl = lambda d: plistlib.dumps(d, fmt=plistlib.FMT_BINARY)
        at = lambda name, x, y: (name, b"Iloc", b"blob", struct.pack(">IIII", x, y, 0xffffffff, 0xffff0000))
        rec = [(".", b"bwsp", b"blob", pl(window)), (".", b"icvl", b"type", b"icnv"), (".", b"icvp", b"blob", pl(icons)), (".", b"pBBk", b"blob", bookmark), (".", b"vSrn", b"long", struct.pack(">I", 1)),
               at(NAME + ".app", 160, 215), at("Applications", 480, 215)]
        if unsigned: rec.append(at(note, 320, 400))
        data = ds_store(rec)
        if os.path.expanduser("~").encode() in data: raise SystemExit("The image names a folder of this computer")
        with open(vol + "/.DS_Store", "wb") as f: f.write(data)
        run("chflags", "hidden", vol + "/.background")
        subprocess.run(["rm", "-rf", vol + "/.fseventsd", vol + "/.Trashes"])
        run("sync")
    finally: run("hdiutil", "detach", vol)
    run("hdiutil", "convert", tmp + "/rw.dmg", "-format", "UDZO", "-imagekey", "zlib-level=9", "-ov", "-o", dmg)
finally: shutil.rmtree(tmp)
