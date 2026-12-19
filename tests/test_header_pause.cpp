// Timed header effects go on while the image stands still (Header::still / runWhenStill / freeBeats /
// stillBeats), and are back on the image's own beat when it moves again; jumps on the beat.
// clang++ -std=c++17 -O1 -I src/formsBox -I ../../libs/json/include tests/test_header_pause.cpp -o /tmp/hp && /tmp/hp
#include "formsClock.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <vector>
using namespace forms;
struct Out { float repeatPx, lfoPx, gate; };
int main(){
    json perf = {{"repeatChance", 1}, {"repeatBarStart", 0.0}, {"repeatMults", {2}}, {"repeatNum", {4}},
                 {"gateChance", 1}, {"gateMults", {1}}, {"headerLfoDepth", 0.2}, {"headerLfoBeats", 12}};   // 3 bars: does not divide 2 bars
    // a run without any pause, per moving frame
    std::vector<Out> ref;
    {
        Header head; head.width = 1920; head.bars = 8; head.header = 0.5f; head.smooth = 0; head.perf = perf;
        double beat = 0; head.beatAt = [&](float, float x){ return beat + (x / head.width) * 32; };
        for(int f = 0; f < 4000; f++){ beat = f * 2 / 60.0; head.phase = (float)std::fmod(beat / 32, 1.0); head.step(f / 60.0, 1.f / 60); ref.push_back({head.repeatPx, head.lfoPx, head.gate}); }
    }
    for(bool run : {true, false}){
        Header head; head.width = 1920; head.bars = 8; head.header = 0.5f; head.smooth = 0; head.runWhenStill = run; head.perf = perf;
        double beat = 0; int moved = 0, f = 0;
        head.beatAt = [&](float, float x){ return beat + (x / head.width) * 32; };
        auto frame = [&](bool still){ if(!still) beat = moved++ * 2 / 60.0; head.still = still; head.phase = (float)std::fmod(beat / 32, 1.0); head.step(f / 60.0, 1.f / 60); f++; };
        for(int i = 0; i < 1500; i++) frame(false);
        // 21.3 s standing still at 120 BPM = 42.6 beats (not a whole number of anything)
        std::set<int> repeats, gates; float lfoLo = 1e9, lfoHi = -1e9; double lastStill = head.stillBeats;
        for(int i = 0; i < 1278; i++){
            frame(true); repeats.insert((int)std::lround(head.repeatPx)); gates.insert((int)head.gate); lfoLo = std::min(lfoLo, head.lfoPx); lfoHi = std::max(lfoHi, head.lfoPx);
            if(run){ assert(head.stillBeats > lastStill && head.stillBeats - lastStill < 0.05); lastStill = head.stillBeats; }
        }
        if(run){
            assert(std::fabs(head.freeBeats - 42.6) < 0.01);
            assert(repeats.size() == 4);          // the repeat steps through its 4 places over the still image
            assert(gates.size() == 2);            // the gate opens and closes
            assert(lfoHi - lfoLo > 300);          // the LFO swings (0.2 x 1920 = 384 px)
        }else{
            assert(head.freeBeats == 0 && head.stillBeats == 0 && repeats.size() == 1 && gates.size() == 1 && lfoHi - lfoLo < 0.01f);
        }
        // moving again: the header's effects are where a run without the pause has them, the masks' beat does not step
        double sb = head.stillBeats; int bad = 0, n = 0;
        for(int i = 0; i < 2400; i++){
            frame(false);
            assert(head.freeBeats == 0 && head.stillBeats == sb);
            const Out& r = ref[moved - 1];
            assert(std::fabs(head.lfoPx - r.lfoPx) < 1e-3f);
            if(i > 600){ n++; if(std::fabs(head.repeatPx - r.repeatPx) > 1e-3f || head.gate != r.gate) bad++; }   // within one window of the resume the repeat may still be the paused one's
        }
        assert(bad == 0 && n > 0);
        printf("runWhenStill %d: ok (%.1f beats stood still)\n", (int)run, sb);
    }
    // jumps on the beat: every landing is a whole number of steps from the header's place, inside the view,
    // changes only on the draw grid, and both away and home happen
    {
        Header head; head.rng.seed(7); head.width = 1920; head.bars = 8; head.header = 0.5f; head.smooth = 0;
        head.perf = {{"HeaderModChance", 0.6}, {"headerJumpQuant", 1}, {"headerJumpEvery", {1, 2}}, {"headerJumpGrid", 0.5}};
        double beat = 0; head.beatAt = [&](float, float x){ return beat + (x / head.width) * 32; };
        const float stepPx = 1920 / 32.0f * 0.5f;
        std::set<int> places; float last = 0; int changes = 0;
        for(int f = 0; f < 12000; f++){
            beat = f * 2 / 60.0; head.phase = (float)std::fmod(beat / 32, 1.0); head.step(f / 60.0, 1.f / 60);
            if(f < 600) { last = head.jumpPx; continue; }
            float k = head.jumpPx / stepPx;
            assert(std::fabs(k - std::round(k)) < 1e-3f);
            assert(head.headerPos >= 0 && head.headerPos <= 1919);
            assert(std::fabs(head.headerPos - (960 + head.jumpPx)) < 0.5f);
            assert(std::fabs((head.headerPos + head.repeatPx - head.lfoPx) - 960) < 0.5f);   // the transport's place stays
            if(head.jumpPx != last){ changes++; double fb = std::fmod(beat, 1.0); assert(fb < 2 / 60.0 + 1e-6); last = head.jumpPx; }
            places.insert((int)std::lround(k));
        }
        assert(changes > 20 && places.count(0) && places.size() > 8);
        printf("jumps on the beat: ok (%d jumps, %d places)\n", changes, (int)places.size());
    }
    return 0;
}
