#!/usr/bin/env python3
"""Calculate reproducible time-domain, frequency-domain and alias metrics.
The tests are synthetic signals and not claims of perceptual transparency."""
import csv, math, sys, wave
from pathlib import Path
import numpy as np
from scipy import signal
from scipy.io import wavfile
root=Path(__file__).resolve().parents[1]
raw=Path(sys.argv[1])
results=root/"Results"
bands=[(20,100),(100,250),(250,800),(800,2000),(2000,4000),(4000,8000),(8000,16000),(16000,20000)]
stimuli=["normal_plucks","drop_A_chugs","pinch_harmonics","multi_string_IMD","chirp","gate_steps","impulse_step","noise_IMD"]
profiles=["centered","max_bass_chug","max_bright_gain","low_gain","historic_reference","max_treble_mid","max_low_bass","rapid_automation"]
def db(x):return 10.*np.log10(np.maximum(x,1e-30))
def rms(x):return np.sqrt(np.mean(x*x))
def spectra(x,rate):
    n=min(len(x),8192 if rate<=48000 else 16384)
    f,p=signal.welch(x,rate,nperseg=n,noverlap=n//2,window="hann",detrend=False)
    return f,p
def bandenergy(f,power,lo,hi):
    return float(np.sum(power[(f>=lo)&(f<hi)])*(f[1]-f[0]))
def tone_rows():
    rows=[]
    for file in sorted(raw.glob("tone_*.f32")):
        rate,kind,prof=map(int,file.stem.split("_")[1:])
        data=np.fromfile(file,dtype="<f4").reshape(-1,4).astype(np.float64)
        if len(data)!=int(rate*1.2):raise ValueError(f"Truncated render {file}")
        ref=data[:,1]; rpow=np.mean(ref**2);rpeak=np.max(np.abs(ref));f,rp=spectra(ref,rate)
        total=bandenergy(f,rp,20,min(20000,rate/2));nwin=int(rate*.010);frames=len(ref)//nwin
        re=np.mean(ref[:frames*nwin].reshape(frames,nwin)**2,axis=1)
        for col,v in [(2,"6x"),(3,"4x")]:
            x=data[:,col];ex=x-ref;xp=np.mean(x*x);cross=np.dot(ref,x)/(np.sqrt(np.sum(ref*ref)*np.sum(x*x))+1e-30)
            _,sp=spectra(x,rate);delta=[];meaningful=[]
            totalc=bandenergy(f,sp,20,min(20000,rate/2))
            for lo,hi in bands:
                a=bandenergy(f,rp,lo,hi);b=bandenergy(f,sp,lo,hi)
                d=float(db(b)-db(a));delta.append(d)
                if max(a/(total+1e-30),b/(totalc+1e-30))>1e-4 and hi<=rate/2:meaningful.append(abs(d))
            ce=np.mean(x[:frames*nwin].reshape(frames,nwin)**2,axis=1)
            active=np.maximum(re,ce)>max(np.max(re),np.max(ce))*1e-4
            env_delta=float(np.percentile(np.abs(db(ce[active])-db(re[active])),95)) if np.any(active) else 0.
            rows.append(dict(rate=rate,stimulus=stimuli[kind],profile=profiles[prof],variant=v,
                ref_rms_dbfs=float(db(rpow)),rms_delta_db=float(db(xp)-db(rpow)),null_error_dbr=float(db(np.mean(ex**2))-db(rpow)),
                max_abs_error=float(np.max(np.abs(ex))),correlation=float(cross),ref_peak=float(rpeak),peak=float(np.max(np.abs(x))),
                envelope_p95_abs_db=env_delta,worst_meaningful_band_abs_db=max(meaningful,default=0.),
                **{f"band_{lo}_{hi}_delta_db":d for (lo,hi),d in zip(bands,delta)}))
    return rows
def alias_rows():
    rows=[]
    for file in sorted(raw.glob("alias_*.f32")):
        rate,freq,prof=map(int,file.stem.split("_")[1:])
        data=np.fromfile(file,dtype="<f4").reshape(-1,5).astype(np.float64)
        assert len(data)==2*rate
        # At integer probe frequencies, final second is coherent. Exclude +/-2 FFT
        # bins around intended harmonics; residual is an alias/spur proxy, not all alias.
        f=np.fft.rfftfreq(rate,1/rate)
        mask=(f>=20)&(f<min(20000,rate/2))
        harmonics=np.zeros_like(f,dtype=bool)
        for k in range(1,int(rate/2/freq)+1):
            ix=k*freq;harmonics[max(0,ix-2):ix+3]=True
        low=(f>=20)&(f<8000)
        info={}
        for col,label in [(1,"8x"),(2,"6x"),(3,"4x"),(4,"16x")]:
            x=data[-rate:,col]
            fft=np.fft.rfft(x*np.hanning(rate));power=np.abs(fft)**2
            h=float(np.sum(power[mask&harmonics]))
            a=float(np.sum(power[mask&~harmonics]))
            alow=float(np.sum(power[low&~harmonics]))
            total=float(np.sum(power[mask]))
            alias=float(db(a)-db(h));aliaslow=float(db(alow)-db(h))
            info[label]=(alias,aliaslow,float(db(np.mean(x*x))),h,amax(power,mask&~harmonics,f))
        for label in ["8x","6x","4x","16x"]:
            a,alow,lev,h,spur=info[label]
            rows.append(dict(rate=rate,probe_hz=freq,profile=profiles[prof],variant=label,
                nonharmonic_dbc=a,nonharmonic_20_8000_dbc=alow,delta_nonharmonic_vs8_db=a-info["8x"][0],
                output_rms_dbfs=lev,strongest_spur_hz=spur))
    return rows
def amax(p,mask,f):
    if not np.any(mask):return 0
    return float(f[np.argmax(np.where(mask,p,-1))])
def writecsv(path,rows):
    if not rows:raise RuntimeError(f"Empty results for {path}")
    with path.open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
def write24(path,samples,fs):
    i=np.rint(np.clip(samples,-1,1-1/8388608)*8388608).astype("<i4")
    b=i.view(np.uint8).reshape(-1,4)[:,:3].tobytes()
    with wave.open(str(path),"wb") as w:
        w.setnchannels(1);w.setsampwidth(3);w.setframerate(fs);w.writeframes(b)
def listening():
    fs=48000
    cases=[(0,0),(1,1),(2,2),(3,5),(1,2),(5,7),(2,4),(7,5)]
    tracks=[[],[],[],[]]
    gap=np.zeros(int(fs*.28),dtype=np.float32)
    for kind,prof in cases:
        a=np.fromfile(raw/f"tone_{fs}_{kind}_{prof}.f32",dtype="<f4").reshape(-1,4)
        for k in range(4):tracks[k].extend([a[:,k],gap])
    target=root/"Listening";target.mkdir(exist_ok=True)
    # Fixed pseudorandom blind labels. No loudness matching, normalization or other mastering.
    labels={"A":3,"B":1,"C":2}
    for label,col in labels.items():write24(target/f"Blind_{label}.wav",np.concatenate(tracks[col]),fs)
    # Input test signal included separately (not a real recorded DI).
    write24(target/"Diagnostic_Dry.wav",np.concatenate(tracks[0]),fs)
    (target/"Key.txt").write_text("Blind A = optimized 4x\nBlind B = official 8x\nBlind C = optimized 6x\n\nListen first; no mastering/normalization applied. All use the same synthetic guitar-like inputs.\n")
    (target/"Sequence.txt").write_text("The exact same 8 segments appear in each blind WAV. Each is 1.2 s with 0.28 s gap.\n"+"\n".join(f"{i+1}. {stimuli[k]} / {profiles[p]}" for i,(k,p) in enumerate(cases))+"\n")
def summarize(tone,alias):
    for label in ["6x","4x"]:
        print("\n",label)
        for cat,rows in [("all",tone),("44.1/48 guitar/relevant",[r for r in tone if r["rate"]<=48000 and r["stimulus"] in stimuli[:4]+[stimuli[5]]]),("44.1/48 extreme bright/chug",[r for r in tone if r["rate"]<=48000 and r["profile"] in [profiles[1],profiles[2],profiles[5]] and r["stimulus"] in stimuli[:4]])]:
            rr=[r for r in rows if r["variant"]==label]
            if not rr:continue
            n=len(rr);res=np.array([r["null_error_dbr"] for r in rr]);lev=np.abs([r["rms_delta_db"] for r in rr]);band=np.array([r["worst_meaningful_band_abs_db"] for r in rr]);env=np.array([r["envelope_p95_abs_db"] for r in rr])
            print(cat,"n",n,"null median/p95/worst",np.median(res),np.percentile(res,95),max(res),
                "level abs median/p95/max",np.median(lev),np.percentile(lev,95),max(lev),
                "band abs p95/max",np.percentile(band,95),max(band),"envelope p95 (across cases)/max",np.percentile(env,95),max(env))
            worst=max(rr,key=lambda r:r["worst_meaningful_band_abs_db"])
            print("worst band case",worst["rate"],worst["stimulus"],worst["profile"],worst["worst_meaningful_band_abs_db"])
        aa=[r for r in alias if r["variant"]==label]
        if aa:
            print("alias probes",len(aa),"median/max increase",np.median([r["delta_nonharmonic_vs8_db"] for r in aa]),max(r["delta_nonharmonic_vs8_db"] for r in aa))
            for r in sorted(aa,key=lambda r:r["delta_nonharmonic_vs8_db"],reverse=True)[:5]:print("  alias",r["rate"],r["probe_hz"],r["profile"],r["nonharmonic_dbc"],r["delta_nonharmonic_vs8_db"],"spur",r["strongest_spur_hz"])
if __name__=="__main__":
    tone=tone_rows();alias=alias_rows()
    writecsv(results/"Tone_Comparison.csv",tone);writecsv(results/"Alias_Probes.csv",alias)
    assert len(tone)==512 and len(alias)==192,(len(tone),len(alias))
    listening()
    summarize(tone,alias)
