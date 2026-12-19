// A scene layer's own sound (LayerDef::sound, LayerSoundValues, layerEqGain).
// clang++ -std=c++17 -O1 -I src/formsBox -I ../../libs/json/include tests/test_layer_sound.cpp -o /tmp/ls && /tmp/ls
#include "formsCore.h"
#include "formsSoundModel.h"
#include <iostream>
using namespace forms;
int main(){
    int bad = 0; auto ok = [&](bool c, const char* m){ if(!c){ bad++; std::cout << "FAIL " << m << "\n"; } };
    LayerDef l; json j = l; ok(!j.contains("sound"), "no sound: not written");
    LayerSoundValues v; ok(!v.any() && v.toJson().empty(), "defaults write nothing");
    v.reverbSend = 0.4f; v.eqLow = -12; v.highCut = 96; v.detune = 0;
    l.sound = v.toJson(); j = l; ok(j["sound"].size() == 4, "four values written");
    LayerDef back = json::parse(j.dump()).get<LayerDef>();
    ok(LayerSoundValues::from(back.sound) == v, "round trip through text");
    ok(LayerSoundValues::from(json{{"reverbSend", 99}, {"pan", -5}}).reverbSend == 1 && LayerSoundValues::from(json{{"pan", -5}}).pan == -1, "clamped");
    ok(LayerSoundValues::from(json{{"reverb", 2}}).reverbSend == -1 && !LayerSoundValues::from(json{{"reverb", 2}}).any(), "the first version's reverb factor is not read as an amount: the layer follows its scene");
    { LayerSoundValues z; z.reverbSend = 0; ok(z.any() && z.toJson().contains("reverbSend") && LayerSoundValues::from(z.toJson()).reverbSend == 0, "a dry layer (0) is its own setting, written"); }
    // defaults change nothing: gains identical with and without a default scene layer
    SoundSettings s; std::vector<float> pitch; for(int i = 0; i < 512; i++) pitch.push_back(24 + i * 0.2f);
    std::vector<float> gl0, gr0, gl1, gr1;
    partialGains(pitch, 1, s, gl0, gr0);
    SoundSettings s1 = s; s1.layers[1] = LayerSoundValues().applyTo(s.layers[1]); partialGains(pitch, 1, s1, gl1, gr1);
    ok(gl0 == gl1 && gr0 == gr1, "default scene layer: the gains are bit-identical");
    // on top of the engine's
    SoundLayer e; e.reverb = 0.5f; e.pan = 0.4f; e.spread = 0.5f;
    LayerSoundValues t; t.reverbSend = 0.3f; t.pan = 0.8f; t.spread = 0.5f;
    SoundLayer m = t.applyTo(e); ok(m.reverb == 0.5f && m.reverbSend == 0.3f && m.pan == 0.8f && m.spread == 0.5f, "the layer's own reverb amount, pan and spread replace the engine's (its reverb trim stays)");
    { SoundLayer k = LayerSoundValues().applyTo(e); ok(k.pan == 0.4f && k.spread == 0.5f, "pan / spread not set: the engine's per-layer values"); }
    { LayerSoundValues c; c.pan = 0; c.spread = 0; ok(c.any() && c.toJson().size() == 2 && LayerSoundValues::from(c.toJson()) == c, "a centred pan and a mono spread are own values, written"); }
    ok(LayerSoundValues().applyTo(e).reverbSend < 0, "no amount set: the layer follows its scene");
    // EQ
    SoundLayer q; q.eqLow = -12; ok(std::fabs(layerEqGain(30, q) - 0.2512f) < 1e-3 && layerEqGain(70, q) == 1, "low shelf: -12 dB at the bottom, nothing above");
    q = SoundLayer(); q.eqHigh = 6; ok(std::fabs(layerEqGain(110, q) - 1.9953f) < 1e-3 && layerEqGain(60, q) == 1, "high shelf");
    q = SoundLayer(); q.eqMid = 6; q.eqMidPitch = 72; ok(std::fabs(layerEqGain(72, q) - 1.9953f) < 1e-3 && std::fabs(20 * std::log10(layerEqGain(78, q)) - 3) < 0.05 && layerEqGain(120, q) < 1.001f, "bell: +6 at the centre, half its dB half an octave away");
    q = SoundLayer(); q.lowCut = 60; q.highCut = 96; ok(layerEqGain(50, q) == 0 && layerEqGain(60, q) == 1 && layerEqGain(96, q) == 1 && layerEqGain(103, q) == 0 && layerEqGain(57, q) > 0.4f && layerEqGain(57, q) < 0.6f, "cuts");
    s1 = s; s1.layers[1].lowCut = 60; partialGains(pitch, 1, s1, gl1, gr1);
    ok(gl1[0] == 0 && gr1[0] == 0 && gl1[400] == gl0[400], "a low cut silences the low partials only");
    // the partial settings are the layer's own values; not set (-1): the engine's
    {
        LayerSoundValues w; w.loudness = 0; w.spreadLow = 64; w.spreadHigh = 124; w.duckDepth = 0; w.attack = 0.004f; w.detune = 0; w.lag = 0.2f;
        ok(LayerSoundValues::from(json::parse(w.toJson().dump())) == w && w.toJson().size() == 7, "own partial values round trip (a 0 is a value, written)");
        ok(!LayerSoundValues::from(json{{"detuneX", 3}, {"lagX", 2}}).any(), "the first version's factors are not read");
        SoundSettings a = s; a.loudnessBlend = 1; std::vector<float> l0, r0, l2, r2;
        partialGains(pitch, 0, a, l0, r0);
        SoundSettings b = a; b.layers[0] = w.applyTo(a.layers[0]); partialGains(pitch, 0, b, l2, r2);
        SoundSettings same = a; same.loudnessBlend = 0; same.spreadLow = 64; same.spreadHigh = 124; std::vector<float> lf, rf; partialGains(pitch, 0, same, lf, rf);
        ok(l2 == lf && r2 == rf && l2 != l0, "the layer's own loudness and stereo range = an engine set to those values");
        b.loudnessBlend = 0.3f; b.spreadLow = 10; std::vector<float> l3, r3; partialGains(pitch, 0, b, l3, r3);
        ok(l3 == l2 && r3 == r2, "independent: moving the engine's values does not touch a layer that has its own");
    }
    std::cout << (bad ? "FAILED" : "layer sound: all passed") << "\n"; return bad;
}
