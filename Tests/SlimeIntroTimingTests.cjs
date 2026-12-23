// Standalone JS lifecycle regression for the actual packaged intro code.
// Run with Node.js; no browser or JUCE required. The full shader is reviewed
// separately with the GLES renderer, not replaced by these test stubs.
const assert=require('node:assert/strict');
const fs=require('node:fs'),vm=require('node:vm'),path=require('node:path');
const html=fs.readFileSync(path.join(__dirname,'../Assets/lil_slam2_ui.html'),'utf8');
const start=html.indexOf('  // --- Slime Studios startup reveal');
const end=html.indexOf('  // --- Main 60fps Render Loop ---',start);
assert(start>=0&&end>start);
const script=html.slice(start,end);
function harness(mode='normal'){
  const hitCanvas={style:{pointerEvents:''}}, canvases=[];
  const canvas=()=>{
    const x={width:0,height:0,style:{display:'none'},replaceWith(v){this.replaced=v;},setAttribute(){}};
    canvases.push(x); return x;
  };
  const first=canvas();
  const renderer={draws:[],released:0,draw(t){if(mode==='drawError')throw new Error('draw');this.draws.push(t);},release(){this.released++;}};
  const sandbox={document:{getElementById:()=>first,createElement:canvas},Image:class{},OUT_W:3840,OUT_H:2160,hitCanvas,renderer,mode,console:{warn(){}}};
  vm.createContext(sandbox);
  vm.runInContext(script+'\nmakeIntroGL=()=>{if(mode==="glThrow")throw Error("WebGL");return mode==="noGL"?null:renderer;};makeIntro2D=()=>renderer;',sandbox);
  return {run:s=>vm.runInContext(s,sandbox),renderer,first,hitCanvas,canvases};
}
{
  const h=harness();
  assert.equal(h.run('INTRO_HOLD'),2.5);
  assert.equal(h.run('INTRO_FADE'),0.5);
  assert.equal(h.run('INTRO_DURATION'),3);
  h.run('loadSlimeIntro()');assert.equal(h.run('introImage.src'),'./slime_studios_intro.webp');
  h.run('introImage.onload();renderSlimeIntro(20)');
  assert.equal(h.first.width,3840);assert.equal(h.first.height,2160);
  assert.equal(h.first.style.display,'block');assert.equal(h.hitCanvas.style.pointerEvents,'none');
  assert.equal(h.first.style.opacity,'1');
  h.run('renderSlimeIntro(22.499);renderSlimeIntro(22.5)');
  assert.equal(h.renderer.draws.length,1);assert.equal(h.first.style.opacity,'1');
  h.run('renderSlimeIntro(22.75)');assert.equal(h.first.style.opacity,'0.5');
  h.run('renderSlimeIntro(22.999)');assert(Number(h.first.style.opacity)<0.003&&Number(h.first.style.opacity)>0);
  assert.equal(h.renderer.draws.length,1);assert.equal(h.first.style.display,'block');
  h.run('renderSlimeIntro(23)');
  assert.equal(h.first.style.opacity,'0');assert.equal(h.first.style.display,'none');assert.equal(h.hitCanvas.style.pointerEvents,'');
  assert.equal(h.first.width,1);assert.equal(h.first.height,1);assert.equal(h.renderer.released,1);
  h.run('renderSlimeIntro(26)');assert.equal(h.renderer.released,1);
}
for(const mode of ['glThrow','noGL']){
  const h=harness(mode);h.run('introImage.onload();renderSlimeIntro(10)');
  assert.equal(h.canvases.length,2);assert.equal(h.canvases[1].style.display,'block');
  h.run('renderSlimeIntro(13)');assert.equal(h.hitCanvas.style.pointerEvents,'');
  assert.equal(h.canvases[1].style.display,'none');assert.equal(h.renderer.released,1);
}
{
  const h=harness();h.run('introImage.onerror();renderSlimeIntro(10)');
  assert.equal(h.hitCanvas.style.pointerEvents,'');assert.equal(h.first.style.display,'none');
}
{
  const h=harness();h.run('renderSlimeIntro(10);renderSlimeIntro(12)');
  assert.equal(h.hitCanvas.style.pointerEvents,'');assert.equal(h.run('introDone'),true);
}
{
  const h=harness('drawError');h.run('introImage.onload();renderSlimeIntro(10)');
  assert.equal(h.hitCanvas.style.pointerEvents,'');assert.equal(h.first.style.display,'none');
}
console.log('PASS: exact 2.5-second hold, motionless graphic drawn once, half-second opacity fade, 4K backing, input restore, resource release, no replay, WebGL fallback, load errors and timeout.');
