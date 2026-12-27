#!/usr/bin/env python3
"""Compile all portable Slime Studios regression tests.
No JUCE needed; this is the portable DSP and motion suite."""
import concurrent.futures, pathlib, re, subprocess, tempfile, time, os
root=pathlib.Path(__file__).resolve().parents[1]
cm=(root/'CMakeLists.txt').read_text()
tests=re.findall(r'add_test\(NAME\s+(\S+)\s+COMMAND\s+(\S+)\)',cm)
sources=dict(re.findall(r'add_executable\((\S+)\s+(Tests/[^\s)]+\.cpp)\)',cm))
with tempfile.TemporaryDirectory(prefix='lilslam2-regression-') as directory:
 def run(item):
  name,target=item; exe=pathlib.Path(directory)/target; t=time.monotonic()
  flags=['-ffp-contract=off','-fno-fast-math'] if target in ('performance_combined','performance_exact','release_defaults_tests') else []
  if target=='performance_exact': flags.append('-DLILSLAM_PERF_EXACT=1')
  cp=subprocess.run(['g++','-std=c++17','-O2',*flags,'-I'+str(root/'Source'),str(root/sources[target]),'-o',str(exe)],capture_output=True,text=True)
  if cp.returncode:return name,False,time.monotonic()-t,cp.stdout+cp.stderr
  rp=subprocess.run([str(exe)],cwd=directory,capture_output=True,text=True,timeout=240)
  return name,rp.returncode==0,time.monotonic()-t,rp.stdout+rp.stderr
 with concurrent.futures.ThreadPoolExecutor(max_workers=min(4,os.cpu_count() or 2)) as pool:
  results=list(pool.map(run,tests))
 out=[]
 for name,ok,elapsed,log in results:
  summary=f"{'PASS' if ok else 'FAIL'} {name} ({elapsed:.2f}s)";print(summary,flush=True);out.append(summary+'\n'+log)
 count=sum(x[1] for x in results)
 out.append(f'{count}/{len(results)} passed')
 (root/'PORTABLE-TEST-RESULTS.txt').write_text('\n\n'.join(out)+'\n')
 print(out[-1])
 if count!=len(results):raise SystemExit(1)
