"""Read-only reference and test verification helpers from the earlier Mac qualification."""

import argparse, hashlib, json, os, plistlib, re, shutil, subprocess, sys, xml.etree.ElementTree as ET

from pathlib import Path

REPO = "SlimeStudiosOfficial/SlimeStudios"

TAG = "v3.8.0"

ASSET = "Lil_Slam2_3.8.0_macOS_Universal_VST3.pkg"

def fail(message):
    raise RuntimeError(message)

def sha(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()

def native_plist(bundle, expected_name):
    with (bundle / "Contents/Info.plist").open("rb") as f:
        info = plistlib.load(f)
    if info.get("CFBundleShortVersionString") != "3.8.0":
        fail(f"{bundle}: expected 3.8.0; found {info.get('CFBundleShortVersionString')!r}")
    if info.get("CFBundleExecutable") != expected_name:
        fail(f"Unexpected executable identity in {bundle}")
    return info

def walk_matches(roots, filename, skip=()):
    found = set()
    for root in roots:
        root = Path(root).expanduser()
        if not root.is_dir():
            continue
        for directory, dirs, files in os.walk(root, followlinks=False):
            dirs[:] = [d for d in dirs if d not in skip and not d.startswith(".")]
            if filename in files:
                p = Path(directory) / filename
                if p.is_file() and p not in found:
                    found.add(p)
                    yield p

def find_pluginval(supplied):
    if supplied:
        p = Path(supplied).expanduser().resolve()
        if p.is_file() and os.access(p, os.X_OK):
            return p
        fail("Supplied pluginval is not an executable file.")
    candidates = [
        shutil.which("pluginval"),
        "/Applications/pluginval.app/Contents/MacOS/pluginval",
        str(Path.home() / "Applications/pluginval.app/Contents/MacOS/pluginval"),
    ]
    for p in candidates:
        if p and Path(p).is_file() and os.access(p, os.X_OK):
            return Path(p)
    for p in walk_matches([Path.home() / d for d in ("Downloads", "Desktop", "Applications")] +
                          [os.environ.get("TMPDIR") or "/tmp"], "pluginval",
                          skip=("_deps", "CMakeFiles", ".git", "official-portable", "lite-native")):
        if os.access(p, os.X_OK):
            return p
    fail("pluginval unavailable. Rerun with --pluginval /path/to/pluginval.")

def published_digest(release, work, gh):
    if release.get("tag_name") != TAG or release.get("draft") is not False:
        fail("Expected the published official v3.8.0 release.")
    assets = release.get("assets", [])
    matching = [a for a in assets if a.get("name") == ASSET and a.get("state") == "uploaded"]
    if len(matching) != 1:
        fail("Official v3.8.0 Mac VST3 PKG was not found in release metadata.")
    asset = matching[0]
    digest = asset.get("digest") or ""
    if re.fullmatch(r"sha256:[a-fA-F0-9]{64}", digest):
        return digest[7:].lower(), asset["size"]
    # Older GitHub releases may omit server-calculated digests. Use the
    # publisher's SHA256 manifest rather than trust an unverified download.
    checksums = [a["name"] for a in assets if re.search(r"sha256|checksums?", a.get("name", ""), re.I)
                 and a.get("state") == "uploaded" and a.get("name", "").lower().endswith((".txt", ".sha256", ".sha256sum", ".sums"))]
    for name in sorted(checksums, key=lambda n: (n.lower() != "sha256sums.txt", n)):
        if Path(name).name != name or any(c in name for c in "*?[]"):
            continue
        subprocess.run([gh, "release", "download", TAG, "--repo", REPO,
                        "--pattern", name, "--dir", str(work)], check=True)
        for line in (work / name).read_text(errors="replace").splitlines():
            m = re.fullmatch(r"([A-Fa-f0-9]{64})\s+\*?(?:\./)?(.+)", line.strip())
            if m and m.group(2).strip() == ASSET:
                return m.group(1).lower(), asset["size"]
            m = re.fullmatch(r"SHA256\s*\((.+)\)\s*=\s*([A-Fa-f0-9]{64})", line.strip())
            if m and m.group(1) == ASSET:
                return m.group(2).lower(), asset["size"]
    fail("No published SHA-256 digest for this package; refusing an unverified reference.")

def obtain_reference(args, work, builder):
    gh = shutil.which("gh")
    if not gh:
        fail("GitHub CLI (gh) is required to verify the official release checksum.")
    release = json.loads(subprocess.check_output([gh, "api", f"repos/{REPO}/releases/tags/{TAG}"], text=True))
    expected, size = published_digest(release, work, gh)
    print(f"Official release asset SHA-256: {expected}", flush=True)
    if args.package:
        paths = [Path(args.package).expanduser().resolve()]
        if not paths[0].is_file():
            fail("Specified original PKG does not exist.")
    else:
        paths = list(walk_matches([Path.home() / d for d in ("Downloads", "Desktop", "Documents")] +
                     [os.environ.get("TMPDIR") or "/tmp"], ASSET,
                     skip=("_deps", "CMakeFiles", ".git", "official-portable", "lite-native")))
    pkg = None
    for p in paths:
        if p.stat().st_size == size and sha(p) == expected:
            pkg = p
            print("Reusing verified original PKG without another asset download:", p, flush=True)
            break
    if pkg is None:
        if args.package:
            fail("Specified original package does not match the published release digest.")
        if not args.allow_download:
            fail("No verified local 3.8.0 PKG. Rerun with --allow-download to download exactly one official package.")
        print("Downloading the published 3.8.0 PKG for read-only testing. This counts as one GitHub download.", flush=True)
        subprocess.run([gh, "release", "download", TAG, "--repo", REPO, "--pattern", ASSET,
                        "--dir", str(work)], check=True)
        pkg = work / ASSET
        if pkg.stat().st_size != size or sha(pkg) != expected:
            fail("Downloaded 3.8.0 PKG does not match the published asset checksum.")
    (work / "official_reference_sha256.txt").write_text(f"{expected}  {ASSET}\n")
    extraction = work / "Official38_Extracted"
    # Extract, never install; no sudo, package scripts, or changes to installed VST3.
    builder.run(["pkgutil", "--expand-full", pkg, extraction])
    matches = [p for p in extraction.rglob("Lil Slam2.vst3") if p.is_dir()
               and (p / "Contents/Info.plist").is_file()]
    if len(matches) != 1:
        fail(f"Expected one original VST3 in the PKG payload, found {len(matches)}.")
    reference = matches[0]
    native_plist(reference, "Lil Slam2")
    builder.check_arch(reference, "Lil Slam2")
    builder.run(["codesign", "--verify", "--deep", "--strict", reference])
    print("PASS: official 3.8.0 reference extracted, not installed:", reference, flush=True)
    return reference

OFFICIAL_TEST_NAMES = {
    "dsp", "tuner", "bass_update", "clip_visual", "startup_visual",
    "historical_scream", "noise", "historical_headroom",
    "historical_input_conditioning", "historical_cabinet_voicing",
    "historical_forward_voicing", "song_cab_voicing",
    "startup_preset_and_spread", "chugzilla_original_engine_integrity",
    "winter_motion", "winter_master_stress", "tone_master_live_path",
    "studio_master_qualification", "studio_compressor",
    "performance_combined", "performance_exact", "release_defaults",
}

LITE_TEST_NAMES = {
    "lite_bit_exact_against_4x_control", "lite_120s_4x_stress",
    "lite_parameter_defaults", "lite_90s_4x_tail_recovery",
    "lite_original8_tonal_guard_model",
} | {f"lite_{kind}_{rate}" for kind in ("production4_exact", "selected4_tone")
     for rate in (44100, 48000, 96000, 192000)}

def check_ctest_names(data, expected):
    tests = data.get("tests", [])
    names = [test.get("name") for test in tests]
    if len(names) != len(expected) or set(names) != expected:
        fail(f"Unexpected CTest inventory. Missing {sorted(expected - set(names))}; extra {sorted(set(names) - expected)}")
    for test in tests:
        for prop in test.get("properties", []):
            if prop.get("name") == "DISABLED" and str(prop.get("value")).lower() in ("true", "on", "1"):
                fail(f"Required CTest case is disabled: {test['name']}")

def verify_junit(path, expected):
    if not path.is_file():
        fail(f"CTest did not write the mandatory JUnit results: {path}")
    root = ET.parse(path).getroot()
    cases = root.findall(".//testcase")
    names = [case.get("name") for case in cases]
    if len(cases) != len(expected) or set(names) != expected:
        fail(f"Incomplete CTest JUnit results in {path}. Expected {len(expected)} cases; got {len(cases)}.")
    for case in cases:
        status = case.get("status", "").lower()
        if case.find("failure") is not None or case.find("error") is not None or case.find("skipped") is not None or case.find("disabled") is not None or status not in ("", "run", "passed", "success", "completed"):
            fail(f"A required CTest case did not pass: {case.get('name')} ({status})")
    for suite in root.iter("testsuite"):
        for counter in ("failures", "errors", "skipped", "disabled"):
            if int(suite.get(counter, "0")) != 0:
                fail(f"CTest JUnit records {counter} in {path}")
    print(f"PASS: all {len(expected)} required tests verified in machine-readable CTest results.", flush=True)
