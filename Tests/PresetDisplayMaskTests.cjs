// Regression: fully opaque reconstruction across the baked-in preset lettering.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const source = fs.readFileSync(path.join(__dirname, '..', 'Assets', 'lil_slam2_ui.html'), 'utf8');
const match = source.match(/\} else if \(isPresetIn\) \{([\s\S]*?)\n        \} else if \(isLedDot\)/);
assert.ok(match, 'preset renderer block not found');
const render = new Function('u','v','r','g','b','s','OUT_W','OUT_H','x',
  'const smooth01=(a,b,x)=>{const t=Math.max(0,Math.min(1,(x-a)/(b-a)));return t*t*(3-2*t)}; let dr,dg,db;'+match[1]+'; return [dr,dg,db]');
const W=3840,H=2160;
const samples=new Uint8ClampedArray(W*H*4);
for(let x=0;x<W;x++){
  for(const [v,values] of [[.200,[19,13,22]],[.245,[12,9,16]]]){
    samples.set(values,(Math.round(v*H)*W+x)*4);
  }
}
for(let x=3020;x<=3430;x+=10){
  for(const v of [.211,.216,.223,.231,.237]){
    const u=x/W;
    const dark=render(u,v,15,12,20,samples,W,H,x);
    const bright=render(u,v,255,240,245,samples,W,H,x);
    assert.deepEqual(bright,dark,'old lettering must not influence reconstructed interior');
  }
}
// Ensure the feathered edges retain the original treatment.
assert.deepEqual(render(.773,.222,40,20,30,samples,W,H,2968),[40*.22,20*.22,30*.26]);
console.log('PASS: preset lettering fully removed; original glass-edge treatment preserved.');
