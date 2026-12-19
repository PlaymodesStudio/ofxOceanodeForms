// The scroll speed's modulator shapes (Transport, "phasorModShape" / "phasorModBeats").
// clang++ -std=c++17 -O1 -I src/formsBox -I ../../libs/json/include tests/test_speed_modulator.cpp -o /tmp/sm && /tmp/sm
#include "formsClock.h"
#include <cassert>
#include <cstdio>
using namespace forms;
int main(){
    // square, 4 beats at 120 BPM (2 s), always on, all of it: Speed 1 + 2 for a second, then 1 - 0.5 for a second
    Transport c; c.targetBpm = 120; c.speed = 1;
    c.perf = {{"phasorSpeedMod", 1}, {"phasorModChance", 1}, {"PhasorMinSpeed", -0.5}, {"PhasorMaxSpeed", 2}, {"phasorModShape", 5}, {"phasorModBeats", 4}, {"phasorModEvery", 1}};
    int hi = 0, lo = 0, n = 0;
    for(int f = 0; f < 60 * 60; f++){
        double t = f / 60.0; c.step(t, 1.f / 60);
        if(t < 20) continue;                       // the BPM ease, the chance's fade-in and the speed smoother have settled
        double ph = std::fmod((f + 1) / 60.0 * 2 / 4, 1.0);   // the modulator's own clock: beats of the tempo
        if(ph > 0.43 && ph < 0.49){ assert(std::fabs(c.speedOut - 3.0f) < 0.02f); hi++; }
        if(ph > 0.93 && ph < 0.99){ assert(std::fabs(c.speedOut - 0.5f) < 0.02f); lo++; }
        n++;
    }
    assert(hi > 50 && lo > 50);   // late in each half: the speed smoother (0.9 per frame) has caught up
    // sine: stays between Speed + min and Speed + max, and gets close to both
    Transport s; s.targetBpm = 120; s.speed = 1; s.perf = c.perf; s.perf["phasorModShape"] = 1;
    float mn = 1e9, mx = -1e9;
    for(int f = 0; f < 60 * 60; f++){ s.step(f / 60.0, 1.f / 60); if(f > 1200){ mn = std::min(mn, s.speedOut); mx = std::max(mx, s.speedOut); } }
    assert(mn > 0.5f && mn < 0.75f && mx < 3.0f && mx > 2.75f);   // inside 0.5 .. 3 (the speed smoother rounds a 2 s sine by about a tenth)
    printf("speed modulator: ok (square %d high / %d low frames; sine %.2f .. %.2f)\n", hi, lo, mn, mx);
    return 0;
}
