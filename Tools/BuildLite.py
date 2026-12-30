#!/usr/bin/env python3
"""Local, private, fail-closed build and packaging. Does not install or publish."""
import argparse, csv, hashlib, json, os, pathlib, platform, shutil, subprocess, sys, tempfile, zipfile
ROOT=pathlib.Path(__file__).resolve().parents[1]
PRODUCT="Lil Slam2 Lite"
REFERENCE_PRODUCT="Lil Slam2 Lite 4x Reference"
PREFIX="Lil_Slam2_Lite_3.8.0"
def fail(message): raise RuntimeError(message)
def run(args, log=None, cwd=None):
    args=list(map(str,args)); print("+",subprocess.list2cmdline(args),flush=True)
    if log is None: subprocess.run(args,check=True,cwd=cwd);return ""
    log=pathlib.Path(log);log.parent.mkdir(parents=True,exist_ok=True)
    lines=[]
    with log.open("w",encoding="utf-8") as f:
        p=subprocess.Popen(args,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,encoding="utf-8",errors="replace",cwd=cwd)
        for line in p.stdout:
            print(line,end="",flush=True);f.write(line);lines.append(line)
        result=p.wait()
    if result: fail(f"Command failed ({result}), see {log}")
    return "".join(lines)
def locate(name,candidates=()):
    found=shutil.which(name)
    if found:return pathlib.Path(found)
    for candidate in candidates:
        if pathlib.Path(candidate).is_file():return pathlib.Path(candidate)
    fail(f"{name} unavailable. Install it or supply its path.")
def hashfile(path):
    h=hashlib.sha256()
    with open(path,"rb") as f:
        for chunk in iter(lambda:f.read(2**20),b""): h.update(chunk)
    return h.hexdigest()
def verify_sources():
    manifest=ROOT/"SOURCE-SHA256.txt"
    for line in manifest.read_text().splitlines():
        if not line:continue
        digest,name=line.split("  ",1); f=ROOT/name
        if not f.is_file() or hashfile(f)!=digest:fail("Source verification failed: "+name)
    print("PASS: isolated source and pinned reference integrity")
def find_reference(supplied,mac):
    options=[pathlib.Path(supplied).expanduser()] if supplied else []
    if mac:
        options.extend([pathlib.Path("/Library/Audio/Plug-Ins/VST3/Lil Slam2.vst3"),pathlib.Path.home()/"Library/Audio/Plug-Ins/VST3/Lil Slam2.vst3"])
    elif os.environ.get("CommonProgramFiles"):
        options.append(pathlib.Path(os.environ["CommonProgramFiles"])/"VST3/Lil Slam2.vst3")
    for p in options:
        if p.is_dir() and p.name=="Lil Slam2.vst3":return p.resolve()
    fail("The original official 3.8.0 VST3 is required for a read-only real-plugin comparison. Specify --reference-vst3; no existing plugin will be installed or modified.")
def inspect_zip(p):
    with zipfile.ZipFile(p) as z:
        if z.testzip() is not None:fail("ZIP integrity failure: "+str(p))
def zip_tree(directory,path):
    with zipfile.ZipFile(path,"w",zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for p in sorted(directory.rglob("*")):
            if p.is_file():z.write(p,p.relative_to(directory))
    inspect_zip(path)
def check_arch(bundle,product=PRODUCT):
    binary=bundle/"Contents/MacOS"/product
    arch=subprocess.check_output(["lipo","-archs",str(binary)],text=True).split()
    if not {"arm64","x86_64"}.issubset(arch):fail("Not universal: "+str(bundle)+" "+str(arch))
    print("Universal binary verified:",bundle)
def sign(bundle):
    run(["codesign","--force","--deep","--sign","-","--timestamp=none",bundle])
    run(["codesign","--verify","--deep","--strict",bundle])
def package_mac(bundle,app,stage,dist):
    for item in (bundle,app):check_arch(item);sign(item)
    pkg=dist/f"{PREFIX}_macOS_Universal_VST3.pkg"
    run(["pkgbuild","--component",bundle,"--identifier","com.slimestudios.lilslam2.lite.release4x.vst3.pkg","--version","3.8.0","--install-location","/Library/Audio/Plug-Ins/VST3",pkg])
    payload=subprocess.check_output(["pkgutil","--payload-files",pkg],text=True)
    entries=[x.removeprefix("./") for x in payload.splitlines() if x not in ("",".","./")]
    if not entries or not all(x==PRODUCT+".vst3" or x.startswith(PRODUCT+".vst3/") for x in entries):
        fail("PKG has a payload outside the isolated 4x test VST3 bundle")
    appstage=stage/"Standalone";appstage.mkdir()
    run(["ditto",app,appstage/app.name])
    copy_notices(appstage)
    target=dist/f"{PREFIX}_macOS_Universal_Standalone.zip"
    run(["ditto","-c","-k","--sequesterRsrc","--keepParent",appstage,target]);inspect_zip(target)
def copy_notices(folder):
    for name in ("LICENSE","NOTICE","INSTALL.txt"):shutil.copy2(ROOT/name,folder/name)
def package_win(bundle,stage,dist,args):
    pe=bundle/"Contents/x86_64-win"/(PRODUCT+".vst3")
    run([sys.executable,ROOT/"Tools/CheckPE.py",pe])
    iscc=pathlib.Path(args.iscc) if args.iscc else locate("ISCC.exe",[pathlib.Path(os.environ.get("ProgramFiles(x86)","C:/Program Files (x86)"))/"Inno Setup 6/ISCC.exe"])
    deps=stage/"dependencies";deps.mkdir()
    runtime=deps/"vc_redist.x64.exe"
    if args.vc_redist:shutil.copy2(args.vc_redist,runtime)
    else:
        run(["powershell","-NoProfile","-Command",f"Invoke-WebRequest -UseBasicParsing -Uri 'https://aka.ms/vs/17/release/vc_redist.x64.exe' -OutFile '{str(runtime).replace(chr(39),chr(39)*2)}'"])
    run(["powershell","-NoProfile","-Command",f"$s=Get-AuthenticodeSignature -LiteralPath '{str(runtime).replace(chr(39),chr(39)*2)}'; if ($s.Status -ne 'Valid' -or $s.SignerCertificate.Subject -notmatch 'Microsoft Corporation') {{ exit 1 }}; Write-Output $s.SignerCertificate.Subject"])
    manual=stage/"Manual";manual.mkdir();shutil.copytree(bundle,manual/bundle.name);copy_notices(manual)
    zip_tree(manual,dist/f"{PREFIX}_Windows_x64_VST3_Manual.zip")
    run([iscc,f"/DBundleLocation={bundle}",f"/DRuntimeLocation={runtime}",f"/DOutputLocation={dist}",ROOT/"Packaging/LiteWindows.iss"])
    setup=dist/f"{PREFIX}_Windows_x64_VST3_Setup.exe"
    if not setup.is_file() or setup.stat().st_size<100000:fail("Installer was not successfully generated")
def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--reference-vst3",help="Official 3.8.0 VST3 path (read only)")
    ap.add_argument("--pluginval",help="pluginval executable path")
    ap.add_argument("--juce-path",help="Optional local JUCE 8.0.6 source (copied)")
    ap.add_argument("--iscc");ap.add_argument("--vc-redist")
    ap.add_argument("--jobs",type=int,default=min(4,os.cpu_count() or 2))
    ap.add_argument("--ci-private-candidate",action="store_true",help="Windows only: retain timing outliers as unresolved qualification flags, stage PRIVATE artifacts only after all functional/audio gates pass")
    ap.add_argument("--portable-only",action="store_true",help="Run source-level tests on any platform, not packaging")
    args=ap.parse_args()
    verify_sources()
    cmake=locate("cmake");ctest=locate("ctest")
    mac=platform.system()=="Darwin"; win=platform.system()=="Windows"
    if args.ci_private_candidate and (not win or args.portable_only):fail("CI private candidate mode requires native Windows")
    if not args.portable_only and not (mac or win):fail("Native packaging requires macOS or Windows.")
    if not args.portable_only:
        reference=find_reference(args.reference_vst3,mac)
        pluginval=pathlib.Path(args.pluginval).expanduser() if args.pluginval else locate("pluginval",["/Applications/pluginval.app/Contents/MacOS/pluginval",pathlib.Path.home()/"Applications/pluginval.app/Contents/MacOS/pluginval"])
        if not pluginval.is_file():fail("pluginval path unavailable")
        if win and not args.iscc:
            args.iscc=str(locate("ISCC.exe",[pathlib.Path(os.environ.get("ProgramFiles(x86)","C:/Program Files (x86)"))/"Inno Setup 6/ISCC.exe"]))
    # A unique directory for each run. Never remove or overwrite another build.
    workspace=pathlib.Path(tempfile.mkdtemp(prefix="LilSlam2_Lite_ReleaseCandidate_Qualification_",dir=ROOT.parent))
    logs=workspace/"Logs";logs.mkdir()
    print("Private build:",workspace,flush=True)
    config=["-DCMAKE_BUILD_TYPE=Release"]
    if win:config+=["-G","Visual Studio 17 2022","-A","x64"]
    if mac and not args.portable_only:config+=["-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64","-DCMAKE_OSX_DEPLOYMENT_TARGET=11.0"]
    refbuild=workspace/"official-portable";litebuild=workspace/"lite-native"
    run([cmake,"-S",ROOT/"Qualification/Official","-B",refbuild,"-DBUILD_PLUGIN=OFF",*config],logs/"01-official-configure.txt")
    run([cmake,"--build",refbuild,"--config","Release","--parallel",args.jobs],logs/"02-official-build.txt")
    run([ctest,"--test-dir",refbuild,"-C","Release","--output-on-failure"],logs/"03-official-ctest.txt")
    options=["-DBUILD_PLUGIN=OFF"] if args.portable_only else ["-DBUILD_PLUGIN=ON",f"-DLITE_FORMATS={'Standalone;VST3' if mac else 'VST3'}"]
    if args.juce_path:options+=["-DJUCE_PATH="+str(pathlib.Path(args.juce_path).resolve())]
    run([cmake,"-S",ROOT,"-B",litebuild,*config,*options],logs/"04-lite-configure.txt")
    run([cmake,"--build",litebuild,"--config","Release","--parallel",args.jobs],logs/"05-lite-build.txt")
    run([ctest,"--test-dir",litebuild,"-C","Release","--output-on-failure"],logs/"06-lite-ctest.txt")
    if args.portable_only:
        print("PORTABLE TESTS PASSED. No native packages created.");return
    artefacts=litebuild/"LilSlam2LiteApp_artefacts/Release"
    bundle=artefacts/"VST3"/(PRODUCT+".vst3")
    app=artefacts/"Standalone"/(PRODUCT+".app")
    ref4=litebuild/"LilSlam2LiteReference4_artefacts/Release/VST3"/(REFERENCE_PRODUCT+".vst3")
    if not ref4.is_dir():fail("Missing private raw 4x qualification VST3")
    if not bundle.is_dir():fail("Missing candidate VST3")
    for native in ([bundle,app] if mac else [bundle]):
        if not native.is_dir():fail("Missing native bundle: "+str(native))
        resources=native/"Contents/Resources";resources.mkdir(parents=True,exist_ok=True)
        for notice in ("LICENSE","NOTICE"):shutil.copy2(ROOT/notice,resources/notice)
    if mac:
        check_arch(bundle);sign(bundle)
        check_arch(ref4,REFERENCE_PRODUCT);sign(ref4)
        if not app.is_dir():fail("Missing candidate standalone app")
        check_arch(app);sign(app)
    else:
        run([sys.executable,ROOT/"Tools/CheckPE.py",bundle/"Contents/x86_64-win"/(PRODUCT+".vst3")])
        run([sys.executable,ROOT/"Tools/CheckPE.py",ref4/"Contents/x86_64-win"/(REFERENCE_PRODUCT+".vst3")])
    hostbase=litebuild/"LiteNativeQualification_artefacts/Release"
    host=hostbase/("Lil Slam2 Lite Qualification.exe" if win else "Lil Slam2 Lite Qualification")
    if not host.is_file():
        matches=[p for p in hostbase.rglob("*") if p.is_file() and p.name in ("Lil Slam2 Lite Qualification","Lil Slam2 Lite Qualification.exe","LiteNativeQualification","LiteNativeQualification.exe")]
        if len(matches)!=1:fail("Could not locate native qualification executable")
        host=matches[0]
    run([host,"--null4",ref4,bundle],logs/"07-native-vst3-strict-4x-null.txt")
    run([host,"--compare8",reference,bundle],logs/"07b-native-vst3-original-8x-tonal-guard.txt")
    run([host,"--state",bundle],logs/"08-state-presets.txt")
    controlbase=litebuild/"LiteNativeControls_artefacts/Release"
    controls=controlbase/("Lil Slam2 Lite Controls Test.exe" if win else "Lil Slam2 Lite Controls Test")
    if not controls.is_file():
        candidates=[p for p in controlbase.rglob("*") if p.is_file() and p.name in ("Lil Slam2 Lite Controls Test","Lil Slam2 Lite Controls Test.exe","LiteNativeControls","LiteNativeControls.exe")]
        if len(candidates)!=1:fail("Could not locate native controls test executable")
        controls=candidates[0]
    run([controls,logs/"Native-Lite-UI.png"],logs/"08b-controls.txt")
    validator_args=[pluginval,"--strictness-level","10","--validate-in-process"]
    if args.ci_private_candidate:validator_args+=["--skip-gui-tests"]
    run([*validator_args,"--validate",bundle],logs/"09-pluginval.txt")
    # Actual open/closed UI and sustained/idle host qualification at laptop-friendly rate.
    # Each phase is a new process to avoid contaminated memory measurements.
    rows=[]
    for block in (128,256):
        for state in ("closed","open"):
            for signal in ("idle","playing"):
                for edition,path in (("official",reference),("lite",bundle)):
                    key=f"{edition}-{state}-{signal}-{block}"
                    raw=run([host,"--bench",path,edition,state,signal,block,6],logs/(key+".txt"))
                    rows.extend([line[6:].split(",") for line in raw.splitlines() if line.startswith("BENCH,")])
    if len(rows)!=16:fail("Incomplete native performance results")
    with (logs/"NativePerformance.csv").open("w",newline="") as f:
        w=csv.writer(f);w.writerow(("edition","interface","signal","buffer","callbacks","host_cpu_percent_one_core","host_rss_MB","mean_callback_budget_percent","p99_callback_budget_percent","callback_overruns","schedule_late","ui_dispatch_p99_ms"));w.writerows(rows)
    timing_flags=[]
    for r in rows:
        # At 256 samples, require no callback overruns and >50% p99 headroom.
        # This is a test-host gate, not a guarantee on all laptops.
        if r[0]=="lite" and r[3]=="256" and (int(r[9]) or float(r[8])>50):
            timing_flags.append({"test":"short","edition":r[0],"interface":r[1],"signal":r[2],"buffer":r[3],"overruns":int(r[9]),"p99_budget_percent":float(r[8])})
            if not args.ci_private_candidate:fail("Candidate did not meet the 48 kHz / 256 sample callback target. No installer released. See NativePerformance.csv.")
    # A separate sustained open-UI native phase addresses the original short
    # benchmark's duration limitation. Qualification still requires actual hardware.
    sustained=[]
    for edition,path in (("official",reference),("lite",bundle)):
        raw=run([host,"--bench",path,edition,"open","playing",256,60],logs/(edition+"-open-playing-256-60s.txt"))
        sustained.extend([line[6:].split(",") for line in raw.splitlines() if line.startswith("BENCH,")])
    if len(sustained)!=2:fail("Incomplete 60-second native sustained results")
    with (logs/"NativeSustained60s.csv").open("w",newline="") as f:
        w=csv.writer(f);w.writerow(("edition","interface","signal","buffer","callbacks","host_cpu_percent_one_core","host_rss_MB","mean_callback_budget_percent","p99_callback_budget_percent","callback_overruns","schedule_late","ui_dispatch_p99_ms"));w.writerows(sustained)
    for row in sustained:
        if row[0]=="lite" and (int(row[9]) or float(row[8])>50):
            timing_flags.append({"test":"sustained60s","edition":row[0],"interface":row[1],"signal":row[2],"buffer":row[3],"overruns":int(row[9]),"p99_budget_percent":float(row[8])})
            if not args.ci_private_candidate:fail("Candidate failed the 60-second 48 kHz / 256 sample callback gate. No installer released.")
    report={"functional_audio_state_and_controls":"passed","pluginval_strictness":10,"pluginval_gui_skipped_for_ci":args.ci_private_candidate,"original_256_timing_gate":"unresolved" if timing_flags else "passed","timing_flags":timing_flags,"public_release_authorized":False,"physical_windows_daw_test":"not performed","scope":"private Windows CI candidate" if args.ci_private_candidate else "private platform qualification"}
    (logs/"QualificationStatus.json").write_text(json.dumps(report,indent=2)+"\n")
    if timing_flags:print("TIMING FLAGS (not a pass):",json.dumps(timing_flags),flush=True)
    stage=workspace/"Staging";stage.mkdir();dist=workspace/("PrivateCandidatePackages" if args.ci_private_candidate else "QualifiedPrivatePackages");dist.mkdir()
    if mac:package_mac(bundle,app,stage,dist)
    else:package_win(bundle,stage,dist,args)
    files=list(dist.iterdir())
    (dist/"SHA256SUMS.txt").write_text("".join(f"{hashfile(p)}  {p.name}\n" for p in sorted(files) if p.is_file()))
    shutil.copytree(logs,dist/"QualificationLogs")
    print("PRIVATE CANDIDATE PACKAGES STAGED:" if args.ci_private_candidate else "PRIVATE NATIVE QUALIFICATION COMPLETE:",dist,"\nNot installed or published. See QualificationStatus.json for any unresolved timing flags. Reference VST3 not packaged.",flush=True)
if __name__=="__main__":
    try:main()
    except (RuntimeError,subprocess.CalledProcessError,FileNotFoundError) as e:
        print("BUILD/QUALIFICATION STOPPED:",e,file=sys.stderr);sys.exit(1)
