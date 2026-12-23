#pragma once
#include "V022HistoricalEngine.h"
inline void restoreLegacyCabForRegression(death::Engine& e,double fs){
    using Biquad=death::Biquad;
    e.cabHP.set(Biquad::HP,fs,57,.78);e.cabBody.set(Biquad::Peak,fs,105,1.05,2.0);e.cabMid.set(Biquad::Peak,fs,430,.85,-4.0);e.cabAttack.set(Biquad::Peak,fs,2350,.9,3.5);e.cabLP1.set(Biquad::LP,fs,4900,.8);e.cabLP2.set(Biquad::LP,fs,5300,.8);e.cabNotch.set(Biquad::Peak,fs,3300,2.1,-1.5);e.cabRes.set(Biquad::Peak,fs,1750,1.3,1.7);e.cabEdge.set(Biquad::Peak,fs,4100,1.0,2.5);
}
