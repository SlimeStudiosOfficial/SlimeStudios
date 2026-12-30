#pragma once
namespace audit8tail {
struct Settings {
    double input=0, gain=.68, boostGain=.45, bass=0, mid=0, treble=0, presence=.55, depth=.45, volume=.5, output=-6, gateThreshold=-60;
    double scream=0;
    bool boost=false,bite=false,contour=false,preamp=true,cab=true,gate=true;
};
}
