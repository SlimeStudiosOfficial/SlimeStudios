#pragma once
#include "FreshDefaults.h"
#include "LiteSettings.h"
#include <atomic>
#include <array>
#include <string_view>
namespace slimlite {
// Identical to the official v3.8.0 layout, except the removed compressor.
// Hidden original parameters retain their original ranges/defaults and DAW
// availability; cab and preamp remain fixed in the desktop processing path.
enum Param : size_t {Input, Gain, BoostGain, Bass, Mid, Treble, Presence, Depth, Volume, Output, Threshold, Boost, Bite, Contour, Preamp, Cab, Gate, Scream, Count};
struct ParamSpec{const char* id;const char* name;float min,max,step;bool toggle;};
inline constexpr std::array<ParamSpec,Count> specs{{
 {"input","Input (dB)",-24,18,.1f,false},{"gain","Gain",0,1,.001f,false},{"boostGain","Boost Gain",0,1,.001f,false},
 {"bass","Bass (dB)",-16,16,.1f,false},{"mid","Mid (dB)",-16,16,.1f,false},{"treble","Treble (dB)",-16,16,.1f,false},
 {"presence","Presence",0,1,.001f,false},{"depth","Depth",0,1,.001f,false},{"volume","Volume",0,1,.001f,false},
 {"output","Output (dB)",-30,6,.1f,false},{"gateThreshold","Gate Threshold (dB)",-90,-20,.1f,false},
 {"boost","Boost",0,1,1,true},{"bite","Bite",0,1,1,true},{"contour","Contour",0,1,1,true},
 {"preamp","Preamp mode",0,1,1,true},{"cab","Cabinet",0,1,1,true},{"gate","Gate",0,1,1,true},{"scream","Scream",0,1,.001f,false}
}};
inline constexpr float defaultFor(Param p){return purepreset::startupValue(specs[p].id);}
using RawValues=std::array<float,Count>;
inline RawValues initialValues(){RawValues a{};for(size_t i=0;i<Count;++i)a[i]=purepreset::startupValue(specs[i].id);return a;}
inline Settings makeSettings(const RawValues& r) noexcept {
 Settings s;s.input=r[Input];s.gain=r[Gain];s.boostGain=r[BoostGain];s.bass=r[Bass];s.mid=r[Mid];s.treble=r[Treble];s.presence=r[Presence];s.depth=r[Depth];s.volume=r[Volume];s.output=r[Output];s.gateThreshold=r[Threshold];s.boost=r[Boost]>.5;s.bite=r[Bite]>.5;s.contour=r[Contour]>.5;s.preamp=false;s.cab=true;s.gate=r[Gate]>.5;s.scream=r[Scream];return s;
}
}
