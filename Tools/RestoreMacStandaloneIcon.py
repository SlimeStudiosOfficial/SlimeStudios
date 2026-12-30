#!/usr/bin/env python3
"""Repair only the macOS standalone icon of the published Lil Slam2 Lite 3.8.0."""
from __future__ import annotations
import argparse, base64, hashlib, json, os, pathlib, plistlib, shutil, struct
import subprocess, sys, tempfile, zipfile
from pathlib import Path

APP_NAME = "Lil Slam2 Lite.app"
BUNDLE_ID = "com.slimestudios.lilslam2.lite.release4x"
ICON_NAME = "LilSlam2Lite.icns"
EXPECTED_VERSION = "3.8.0"

def require(condition, message):
    if not condition:
        raise RuntimeError(message)

def run(*args, data=None, capture=True):
    result = subprocess.run([str(a) for a in args], input=data, stdout=subprocess.PIPE if capture else None,
                            stderr=subprocess.PIPE if capture else None, check=False)
    if result.returncode:
        detail = (result.stderr or b"").decode("utf-8", "replace").strip()
        raise RuntimeError(f"{Path(str(args[0])).name} failed ({result.returncode}): {detail[-1800:]}")
    return result.stdout or b""

def sha(path):
    h = hashlib.sha256()
    with Path(path).open("rb") as f:
        for part in iter(lambda:f.read(1024*1024), b""):
            h.update(part)
    return h.hexdigest()

def plist(app):
    return plistlib.loads((app/"Contents/Info.plist").read_bytes())

def app_exe(app, info):
    name = info.get("CFBundleExecutable")
    require(isinstance(name,str) and name == Path(name).name, "Unsafe executable name.")
    return app/"Contents/MacOS"/name

def identify(app):
    info=plist(app)
    require(info.get("CFBundleIdentifier")==BUNDLE_ID, f"Unexpected app identity: {app}")
    require(info.get("CFBundleShortVersionString")==EXPECTED_VERSION, f"Unexpected version: {app}")
    require(app_exe(app,info).is_file(), "Missing executable.")
    return info

def check_app(app):
    info=identify(app)
    archs=set(run("/usr/bin/lipo","-archs",app_exe(app,info)).decode().split())
    require(archs=={"arm64","x86_64"}, f"Not the expected universal binary: {archs}")
    run("/usr/bin/codesign","--verify","--deep","--strict",app)
    return info

def unsealed_hash(exe, folder):
    copy=folder/"unsigned-comparison"
    shutil.copy2(exe,copy)
    run("/usr/bin/codesign","--remove-signature",copy)
    result=sha(copy)
    copy.unlink()
    return result

def bundle_manifest(app, executable):
    omitted={"Contents/Info.plist", "Contents/Resources", executable.relative_to(app).as_posix(),
             f"Contents/Resources/{ICON_NAME}"}
    result={}
    for p in sorted(app.rglob("*")):
        rel=p.relative_to(app).as_posix()
        if rel in omitted or rel=="Contents/_CodeSignature" or rel.startswith("Contents/_CodeSignature/"):
            continue
        if p.is_symlink():
            result[rel]=("link",os.readlink(p))
        elif p.is_file():
            result[rel]=("file",sha(p))
        elif p.is_dir():
            result[rel]=("directory",)
    return result

def make_icon(png, out, temp):
    iconset=temp/"LilSlam2Lite.iconset"
    iconset.mkdir()
    for size in (16,32,128,256,512):
        for ratio in (1,2):
            suffix="" if ratio==1 else "@2x"
            dest=iconset/f"icon_{size}x{size}{suffix}.png"
            pixels=str(size*ratio)
            run("/usr/bin/sips","-z",pixels,pixels,png,"--out",dest)
    run("/usr/bin/iconutil","-c","icns",iconset,"-o",out)
    raw=out.read_bytes()
    require(len(raw)>1000 and raw[:4]==b"icns" and struct.unpack(">I",raw[4:8])[0]==len(raw),
            "Invalid generated ICNS.")
    verify=temp/"Roundtrip.iconset"
    run("/usr/bin/iconutil","-c","iconset",out,"-o",verify)
    require((verify/"icon_512x512@2x.png").is_file(), "Icon lost its full-resolution representation.")
    check=run("/usr/bin/sips","-g","pixelWidth","-g","pixelHeight",verify/"icon_512x512@2x.png").decode()
    require("pixelWidth: 1024" in check and "pixelHeight: 1024" in check,"1024px icon verification failed.")

def repair_bundle(app, png):
    """In-place repair of a *staged copy*, never an installed app."""
    app=Path(app); png=Path(png)
    old=check_app(app); exe=app_exe(app,old)
    (app/"Contents/Resources").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="ls2-icon-verify-") as td:
        td=Path(td)
        original_code=unsealed_hash(exe,td)
        original_resources=bundle_manifest(app,exe)
        original_entitlements=run("/usr/bin/codesign","-d","--entitlements",":-",app)
        make_icon(png,app/"Contents/Resources"/ICON_NAME,td)
        new=dict(old)
        new["CFBundleIconFile"]=ICON_NAME
        new.pop("CFBundleIconName",None)
        infofile=app/"Contents/Info.plist"
        # Respect the original plist format as well as its non-icon values.
        fmt=plistlib.FMT_BINARY if infofile.read_bytes().startswith(b"bplist") else plistlib.FMT_XML
        infofile.write_bytes(plistlib.dumps(new,fmt=fmt,sort_keys=False))
        run("/usr/bin/codesign","--force","--sign","-","--timestamp=none",
            "--preserve-metadata=identifier,entitlements,flags",app)
        require(check_app(app)==new,"Non-icon bundle metadata was unexpectedly modified.")
        require(unsealed_hash(exe,td)==original_code,"Executable bytes changed beyond the signature; refusing publication.")
        require(bundle_manifest(app,exe)==original_resources,"A non-icon resource changed; refusing publication.")
        require(run("/usr/bin/codesign","-d","--entitlements",":-",app)==original_entitlements,
                "App entitlements changed.")
    print("PASS: official 4× executable unchanged after stripping code signatures; all other resources, app identity, entitlements and both architectures preserved.")
    print("PASS: 1024px ICNS, bundle icon key, and strict macOS code signature verified.")
    return original_code


if __name__ == "__main__":
    if sys.platform != "darwin" or len(sys.argv) != 3:
        raise SystemExit("Usage on macOS: python3 Tools/RestoreMacStandaloneIcon.py /path/to/STAGED.app Assets/lil_slam2_icon.png")
    repair_bundle(Path(sys.argv[1]),Path(sys.argv[2]))
