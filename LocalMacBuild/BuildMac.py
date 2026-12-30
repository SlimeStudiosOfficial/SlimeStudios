#!/usr/bin/env python3
"""Build exact Windows-qualified Lite source locally on macOS, without installing or publishing."""
import argparse, csv, hashlib, importlib.util, json, math, os, plistlib, platform
from pathlib import Path
import re, shutil, subprocess, sys, tempfile, zipfile
import LocalReferenceHelpers as h

KIT = Path(__file__).resolve().parent
ARCHIVE = KIT / "Lil_Slam2_Lite_ReleaseCandidate_Source.zip"
SOURCE_SHA = "1ac9b011288ace307fdd9974a666067e7648b36d1a8bf8b6876a890146ddd0fb"
PREVIOUS_SOURCE_SHA = "333c1ba92751116e238d09c248b9a31581a56e24172b51afa8b9f765d3c7149c"
HOME = Path.home()
DL = HOME / "Downloads"
OLD = DL / "LilSlam2_Lite_4x_Test_Qualification_mrhuriie"
OLD_SOURCE = DL / "LilSlam2_Lite_4x_Test"
OLD_RESUME = OLD / "Resume_3.8.0_yv3x6v9p"
WORK = DL / "LilSlam2_Lite_macOS_Final_3.8.0"
PRODUCT = "Lil Slam2 Lite"
BUNDLE_ID = "com.slimestudios.lilslam2.lite.release4x"
PREFIX = "Lil_Slam2_Lite_3.8.0"
FIELDS = ("edition","interface","signal","buffer","callbacks","host_cpu_percent_one_core","host_rss_MB","mean_callback_budget_percent","p99_callback_budget_percent","callback_overruns","schedule_late","ui_dispatch_p99_ms")
sys.dont_write_bytecode = True

def fail(msg): raise RuntimeError(msg)
def load_builder(source):
    spec = importlib.util.spec_from_file_location("verified_release_builder", source/"Tools/BuildLite.py")
    m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m); m.verify_sources()
    return m

def treehash(path):
    digest = hashlib.sha256()
    for file in sorted(path.rglob("*")):
        if file.is_file():
            digest.update(str(file.relative_to(path)).encode()+b"\0"+h.sha(file).encode()+b"\n")
    return digest.hexdigest()

def atomic_json(p, data):
    tmp = p.with_suffix(".tmp"); tmp.write_text(json.dumps(data, indent=2)+"\n"); tmp.replace(p)

def init_work():
    if h.sha(ARCHIVE) != SOURCE_SHA: fail("Source archive does not match the exact Windows-qualified build.")
    marker = WORK/"WINDOWS_QUALIFIED_SOURCE_SHA256.txt"
    if WORK.exists():
        if not marker.is_file() or marker.read_text().strip() != SOURCE_SHA:
            fail(f"Unrecognized existing folder {WORK}. Nothing was overwritten.")
    else:
        WORK.mkdir(); marker.write_text(SOURCE_SHA+"\n")
    source = WORK/"LilSlam2_Lite_ReleaseCandidate"
    if not source.is_dir():
        with zipfile.ZipFile(ARCHIVE) as z:
            if z.testzip(): fail("Source ZIP is damaged.")
            z.extractall(WORK)
    b = load_builder(source)
    # Ensure every file listed in the pinned archive manifest is still identical.
    with zipfile.ZipFile(ARCHIVE) as z:
        pinned = z.read(source.name+"/SOURCE-SHA256.txt")
    if (source/"SOURCE-SHA256.txt").read_bytes()!=pinned: fail("Source manifest changed.")
    logs=WORK/"Logs"; logs.mkdir(exist_ok=True)
    print("PASS: exact Windows-qualified source. Private local workspace:", WORK, flush=True)
    return source,b,logs

def official_reference(args,b,logs):
    # Reuse a locally preserved, independently digest-verified extraction on resumes.
    checkpoint=WORK/"ReferenceCheckpoint.json"
    if checkpoint.is_file():
        d=json.loads(checkpoint.read_text()); p=Path(d["reference"])
        if p.is_dir() and treehash(p)==d["tree_sha256"]:
            h.native_plist(p,"Lil Slam2"); b.check_arch(p,"Lil Slam2")
            b.run(["codesign","--verify","--deep","--strict",p])
            print("Reusing previously verified local official 3.8.0 VST3:",p,flush=True); return p
    refwork=Path(tempfile.mkdtemp(prefix="OfficialReference_",dir=WORK))
    p=h.obtain_reference(args,refwork,b)
    shutil.copy2(refwork/"official_reference_sha256.txt",logs/"Official_3.8.0_Reference_SHA256.txt")
    atomic_json(checkpoint,{"reference":str(p),"tree_sha256":treehash(p)})
    return p

def juce_path(b):
    target=WORK/"PinnedJUCE806"
    if (target/"CMakeLists.txt").is_file() and (WORK/"JUCE806-source.json").is_file():
        data=json.loads((WORK/"JUCE806-source.json").read_text())
        if treehash(target)==data["tree_sha256"]:
            print("Reusing local verified JUCE 8.0.6 snapshot.",flush=True); return target
        fail("Local JUCE snapshot changed; refusing to use changed dependency.")
    candidates=[OLD/"lite-native/_deps/juce-src"]
    candidates.extend(DL.glob("LilSlam2_Lite_4x_Test_Qualification_*/lite-native/_deps/juce-src"))
    for root in dict.fromkeys(candidates):
        if not (root/".git").exists(): continue
        try:
            head=subprocess.check_output(["git","-C",root,"rev-parse","HEAD"],text=True).strip()
            tag=subprocess.check_output(["git","-C",root,"rev-parse","8.0.6^{commit}"],text=True,stderr=subprocess.DEVNULL).strip()
        except subprocess.CalledProcessError: continue
        if head!=tag: continue
        # Re-export the clean tagged tree, not the old build's patched working tree.
        archive=WORK/"JUCE806-local.tar"
        b.run(["git","-C",root,"archive","--format=tar","-o",archive,"HEAD"])
        target.mkdir(exist_ok=False); b.run(["tar","-xf",archive,"-C",target])
        archive.unlink()
        atomic_json(WORK/"JUCE806-source.json",{"commit":head,"tree_sha256":treehash(target)})
        print("Reused existing tagged JUCE source; no network download.",flush=True); return target
    print("Existing local JUCE tag unavailable; CMake may fetch pinned JUCE 8.0.6 once.",flush=True)
    return None

def prior_official(source,logs):
    # Reuse only the previous complete machine-readable 22/22 baseline result
    # and only when the original baseline source is identical to the pinned RC.
    try:
        if h.sha(OLD_SOURCE/"SOURCE-SHA256.txt") != PREVIOUS_SOURCE_SHA:return False
        if treehash(OLD_SOURCE/"Qualification/Official") != treehash(source/"Qualification/Official"):return False
        xml=OLD_RESUME/"Logs/03-official-ctest.xml"
        h.verify_junit(xml,h.OFFICIAL_TEST_NAMES)
        shutil.copy2(xml,logs/"03-official-ctest-historical.xml")
        print("PASS: reused previous Mac official 22/22 tests (identical baseline sources).",flush=True)
        return True
    except (OSError,RuntimeError,ValueError):return False

def run_ctest(b,build,logs,label,names,token=None):
    xml=logs/(label+".xml"); log=logs/(label+".txt")
    mark=logs/(label+".pass.json")
    if token and mark.is_file():
        m=json.loads(mark.read_text())
        if m.get("token")==token and xml.is_file() and h.sha(xml)==m.get("xml_sha256"):
            h.verify_junit(xml,names); print("Reusing completed:",label,flush=True); return
    ctest=b.locate("ctest")
    h.check_ctest_names(json.loads(subprocess.check_output([str(ctest),"--test-dir",str(build),"-C","Release","--show-only=json-v1"],text=True)),names)
    b.run([ctest,"--test-dir",build,"-C","Release","--parallel","1","--no-tests=error","--output-on-failure","--output-junit",xml],log)
    h.verify_junit(xml,names)
    if token:atomic_json(mark,{"token":token,"xml_sha256":h.sha(xml)})

def get_exe(build,target,name):
    base=build/(target+"_artefacts/Release")
    matches=[p for p in base.rglob("*") if p.is_file() and p.name in (name,target)]
    if len(matches)!=1:fail("Cannot uniquely locate "+name)
    return matches[0]

def check_bundle(b,path,product,final=False,sign=False):
    info=h.native_plist(path,product); b.check_arch(path,product)
    if final and not (info.get("CFBundleIdentifier")==BUNDLE_ID or str(info.get("CFBundleIdentifier","")).startswith(BUNDLE_ID+".")):
        fail("Unexpected final bundle ID: "+repr(info.get("CFBundleIdentifier")))
    if sign and subprocess.run(["codesign","--verify","--deep","--strict",path],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL).returncode:
        b.sign(path)
    b.run(["codesign","--verify","--deep","--strict",path])

def stage(b,logs,name,args,token,marker):
    log=logs/(name+".txt"); state=logs/(name+".pass.json")
    if state.is_file() and log.is_file():
        d=json.loads(state.read_text())
        if d.get("token")==token and d.get("log_sha256")==h.sha(log) and re.search(marker,log.read_text(errors="replace"),re.M):
            print("Reusing completed:",name,flush=True);return
    output=b.run(args,log)
    if not re.search(marker,output,re.M):fail("Required success marker missing: "+name)
    atomic_json(state,{"token":token,"log_sha256":h.sha(log)})

def read_bench_row(output,key,duration):
    rows=[l[6:].split(",") for l in output.splitlines() if l.startswith("BENCH,")]
    if len(rows)!=1 or len(rows[0])!=len(FIELDS):fail("Incomplete benchmark "+str(key))
    r=rows[0]
    if tuple(r[:4])!=(*key,"256") or any(not math.isfinite(float(x)) or float(x)<0 for x in r[4:]):
        fail("Invalid benchmark "+str(key))
    if int(r[4])<int(.90*duration*48000/256):
        # Preserve real benchmark evidence, but record insufficient callback
        # coverage as an unresolved timing flag instead of mistaking it for clean.
        print("WARNING: insufficient scheduled callback coverage",key,flush=True)
    return r

def benchmark(b,logs,host,ref,bundle,token):
    out=[]
    # Fresh final-identity 256-sample matrix and sustained pair. The earlier
    # identical-engine 128-sample measurements remain historical, not rerun.
    for mode,signal,duration in [(m,s,8) for m in ("closed","open") for s in ("idle","playing")]+[("open","playing",60)]:
        for edition,path in (("official",ref),("lite",bundle)):
            key=(edition,mode,signal)
            name="Bench-"+ "-".join(key)+f"-256-{duration}s"
            stage(b,logs,name,[host,"--bench",path,edition,mode,signal,256,duration],token,r"^BENCH,")
            r=read_bench_row((logs/(name+".txt")).read_text(),key,duration)
            out.append((r,duration))
    for filename,seconds in [("NativePerformance_256.csv",8),("NativeSustained60s.csv",60)]:
        with (logs/filename).open("w",newline="") as f:
            w=csv.writer(f);w.writerow(FIELDS);w.writerows(r for r,d in out if d==seconds)
    flags=[{"condition":r[:4],"seconds":d,"overruns":int(r[9]),"p99_budget_percent":float(r[8]),"callbacks":int(r[4])} for r,d in out if r[0]=="lite" and (int(r[9]) or float(r[8])>50 or int(r[4])<int(.95*d*48000/256))]
    return flags

def package(b,source,logs,bundle,app):
    # No package installation: extract both deliverables to a private directory
    # and verify their exact binaries and signatures. Non-relocatable PKG payload.
    staging=Path(tempfile.mkdtemp(prefix="Packaging_",dir=WORK))
    root=staging/"VST3Payload";root.mkdir()
    b.run(["ditto",bundle,root/bundle.name])
    component=staging/"Components.plist"
    b.run(["pkgbuild","--analyze","--root",root,component])
    with component.open("rb") as f: components=plistlib.load(f)
    if len(components)!=1 or components[0].get("RootRelativeBundlePath")!=bundle.name:
        fail("Unexpected installer component payload.")
    components[0]["BundleIsRelocatable"]=False
    components[0]["BundleHasStrictIdentifier"]=True
    with component.open("wb") as f:plistlib.dump(components,f)
    out=staging/"PrivateCandidatePackages";out.mkdir()
    pkg=out/f"{PREFIX}_macOS_Universal_VST3.pkg"
    b.run(["pkgbuild","--root",root,"--component-plist",component,"--identifier",
           BUNDLE_ID+".vst3.pkg","--version","3.8.0","--install-location","/Library/Audio/Plug-Ins/VST3",pkg])
    payload=subprocess.check_output(["pkgutil","--payload-files",pkg],text=True)
    entries=[x.removeprefix("./") for x in payload.splitlines() if x not in ("",".","./")]
    if not entries or not all(x==bundle.name or x.startswith(bundle.name+"/") for x in entries):
        fail("PKG payload includes unexpected files.")
    extraction=staging/"PKGCheck";b.run(["pkgutil","--expand-full",pkg,extraction])
    matches=[p for p in extraction.rglob(bundle.name) if p.is_dir() and (p/"Contents/Info.plist").is_file()]
    if len(matches)!=1:fail("PKG must contain exactly one Lite VST3.")
    check_bundle(b,matches[0],PRODUCT,True)
    if treehash(matches[0])!=treehash(bundle):fail("Packaged VST3 files differ from tested bundle.")
    appstage=staging/"Standalone";appstage.mkdir()
    b.run(["ditto",app,appstage/app.name]);b.copy_notices(appstage)
    z=out/f"{PREFIX}_macOS_Universal_Standalone.zip"
    b.run(["ditto","-c","-k","--sequesterRsrc","--keepParent",appstage,z]); b.inspect_zip(z)
    expanded=staging/"ZIPCheck";expanded.mkdir();b.run(["ditto","-x","-k",z,expanded])
    apps=[p for p in expanded.rglob(app.name) if p.is_dir() and (p/"Contents/Info.plist").is_file()]
    if len(apps)!=1:fail("ZIP must contain exactly one Lite app.")
    check_bundle(b,apps[0],PRODUCT,True)
    if treehash(apps[0])!=treehash(app):fail("Packaged app files differ from tested bundle.")
    (out/"SHA256SUMS.txt").write_text("".join(f"{h.sha(p)}  {p.name}\n" for p in (pkg,z)))
    shutil.copytree(logs,out/"QualificationLogs")
    print("\nMAC PACKAGES CREATED AND VERIFIED:",out,flush=True)
    print("No installation, original-version changes, remote build or publication performed.",flush=True)
    print("For local standalone listening without installation, open:",app,flush=True)
    subprocess.run(["open",out],check=False)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--package",help="Exact local original 3.8.0 PKG")
    parser.add_argument("--pluginval",help="Exact executable path if not detected")
    parser.add_argument("--allow-download",action="store_true",help="Allow ONE original official reference package download if no local copy exists")
    parser.add_argument("--jobs",type=int,default=3)
    args=parser.parse_args()
    if platform.system()!="Darwin":fail("Run on your Mac, not a remote runner.")
    if not 1<=args.jobs<=8:fail("Use 1–8 jobs.")
    source,b,logs=init_work()
    pluginval=h.find_pluginval(args.pluginval); print("Using pluginval:",pluginval,flush=True)
    ref=official_reference(args,b,logs)
    cmake=b.locate("cmake")
    config=["-DCMAKE_BUILD_TYPE=Release","-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64","-DCMAKE_OSX_DEPLOYMENT_TARGET=11.0"]
    reused=prior_official(source,logs)
    if not reused:
        print("Previous verified baseline results unavailable; running official 22 tests locally.",flush=True)
        official=WORK/"official-portable"
        b.run([cmake,"-S",source/"Qualification/Official","-B",official,"-DBUILD_PLUGIN=OFF",*config],logs/"01-official-configure.txt")
        b.run([cmake,"--build",official,"--config","Release","--parallel",args.jobs],logs/"02-official-build.txt")
        run_ctest(b,official,logs,"03-official-ctest",h.OFFICIAL_TEST_NAMES)
    build=WORK/"lite-native"
    juce=juce_path(b)
    options=["-DBUILD_PLUGIN=ON","-DLITE_FORMATS=Standalone;VST3"]
    if juce:options.append("-DJUCE_PATH="+str(juce))
    art=build/"LilSlam2LiteApp_artefacts/Release"
    bundle=art/"VST3"/(PRODUCT+".vst3");app=art/"Standalone"/(PRODUCT+".app")
    raw=build/"LilSlam2LiteReference4_artefacts/Release/VST3"/(b.REFERENCE_PRODUCT+".vst3")
    def build_fingerprint():
        host=get_exe(build,"LiteNativeQualification","Lil Slam2 Lite Qualification")
        controls=get_exe(build,"LiteNativeControls","Lil Slam2 Lite Controls Test")
        tests=[build/name for name in ("LiteNullTests","LiteParametersTests","LiteLongStress","Lite4ProductionAudit","LiteNativeGuardModel")]
        if not all(p.is_dir() for p in (bundle,app,raw)) or not all(p.is_file() for p in tests):
            fail("Incomplete final build")
        return hashlib.sha256((SOURCE_SHA+treehash(bundle)+treehash(app)+treehash(raw)+h.sha(host)+h.sha(controls)+"".join(h.sha(p) for p in tests)).encode()).hexdigest()
    build_checkpoint=WORK/"NativeBuildCheckpoint.json"
    complete=False
    if build_checkpoint.is_file():
        try:complete=json.loads(build_checkpoint.read_text()).get("fingerprint")==build_fingerprint()
        except (OSError,RuntimeError,ValueError):complete=False
    if complete:
        print("PASS: final native binaries and test executables unchanged; no compilation needed.",flush=True)
    else:
        b.run([cmake,"-S",source,"-B",build,*config,*options],logs/"04-lite-configure.txt")
        b.run([cmake,"--build",build,"--config","Release","--parallel",args.jobs],logs/"05-lite-build.txt")
    for item in (bundle,app):
        resources=item/"Contents/Resources"; resources.mkdir(parents=True,exist_ok=True)
        for n in ("LICENSE","NOTICE"):
            if not (resources/n).is_file() or h.sha(resources/n)!=h.sha(source/n):shutil.copy2(source/n,resources/n)
        check_bundle(b,item,PRODUCT,True,True)
    check_bundle(b,raw,b.REFERENCE_PRODUCT,False,True)
    fingerprint=build_fingerprint()
    atomic_json(build_checkpoint,{"fingerprint":fingerprint})
    host=get_exe(build,"LiteNativeQualification","Lil Slam2 Lite Qualification")
    controls=get_exe(build,"LiteNativeControls","Lil Slam2 Lite Controls Test")
    token=hashlib.sha256((fingerprint+treehash(ref)+h.sha(pluginval)).encode()).hexdigest()
    run_ctest(b,build,logs,"06-lite-ctest",h.LITE_TEST_NAMES,token)
    stage(b,logs,"07-native-vst3-strict-4x-null",[host,"--null4",raw,bundle],token,r"PASS NATIVE_VST3_4X_NULL cases=384\b[^\n]*delta=0\b")
    stage(b,logs,"07b-native-vst3-original-8x-tonal-guard",[host,"--compare8",ref,bundle],token,r"PASS NATIVE_8X_GROSS_TONAL_GUARD cases=384\b")
    stage(b,logs,"08-state-presets",[host,"--state",bundle],token,r"PASS NATIVE_STATE_AND_PRESET")
    stage(b,logs,"08b-controls",[controls,logs/"Native-Lite-UI.png"],token,r"PASS 10 bidirectional knobs")
    stage(b,logs,"09-pluginval",[pluginval,"--strictness-level","10","--validate-in-process","--validate",bundle],token,r"^\s*SUCCESS\s*$")
    print("All required audio, state, controls and pluginval gates passed. Keep Mac quiet for final timing measurements.",flush=True)
    flags=benchmark(b,logs,host,ref,bundle,token)
    report={"functional_audio_state_and_controls":"passed","source_archive_sha256":SOURCE_SHA,"official_tests":"22/22 previously verified Mac baseline, identical sources" if reused else "22/22 fresh","lite_tests":"13/13","native_null":"384 cases, bit exact against selected 4x","pluginval_strictness":10,"pluginval_gui_skipped":False,"original_256_timing_gate":"unresolved" if flags else "passed","timing_flags":flags,"public_release_authorized":False,"scope":"private local macOS candidate","actual_DAW_and_standalone_guitar_test":"user still needs to perform","windows_candidate_qualification_run":52654375850}
    atomic_json(logs/"QualificationStatus.json",report)
    if flags:print("MAC TIMING FLAG(S):",json.dumps(flags),"Private listening packages only; not a clean timing pass.",flush=True)
    else:print("PASS: final Mac timing gate.",flush=True)
    package(b,source,logs,bundle,app)

if __name__=="__main__":
    try:main()
    except (RuntimeError,OSError,ValueError,KeyError,subprocess.CalledProcessError) as e:
        print("MAC BUILD / QUALIFICATION STOPPED:",e,file=sys.stderr)
        print("Your regular plugin/app and prior builds are untouched. Rerun the same command after resolving the reported issue.",file=sys.stderr)
        sys.exit(1)
