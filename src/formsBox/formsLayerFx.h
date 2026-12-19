//
//  formsLayerFx.h
//  ofxOceanodeForms — ESPECTRES 2027
//
//  Effects on each layer's buffer before the composite and before the sound reads it (so what is
//  heard follows what is seen):
//    H blur   a Gaussian blur along x (sigma in px)
//    V blur   a Gaussian blur along y (sigma in px)
//    Trail    a tail behind what moves: the images scroll right to left, so each thing leaves a
//             trail to its right, fading exponentially (like a reverb's decay): a pixel shows the
//             brightest of what passed through it, times decay^distance. Length in px (Forms Box
//             gives it in beats, per layer); level: how bright the tail starts.
//    Antitrail the trail's mirror: the same tail to the LEFT of each thing, ahead of it. The header
//             meets it first, so a sound fades in before it arrives (a reverse reverb, a swell).
//    Echo     repeats behind what moves, one every `echoPx` (Forms Box gives the time in beats,
//             per layer, so the repeats fall on the beat grid): repeat k is the image k delays
//             to the left, at mix * feedback^(k-1), each one on whole pixels from k itself (no
//             drift). Low-pass / high-pass: a smooth vertical fade of the repeats (the top rows
//             are the high pitches), applied once more on every repeat, as a filter in a delay's
//             feedback loop. One pass.
//    Mask     a Perlin noise mask over the layer, moving with the image.
//  Order: H blur, V blur, mask, echo, trail, antitrail. The echo repeats what the mask left (a masked-out
//  note has no repeats; the repeats are not masked again); the trail comes last, behind
//  everything, the echo's repeats included.
//  Nothing is read from outside the image: blurs repeat the edge pixel, the trail and the echo
//  start at the left edge. The buffers hold premultiplied colour and alpha: every channel is treated alike.
//  The trail is exact and cheap: log2(length) passes of "max(self, decay^s * neighbour at -s)"
//  for s = 1, 2, 4, ... give max over every distance k of decay^k * pixel(x - k).
//

#pragma once

#include "ofMain.h"
#include <cmath>
#include <string>

namespace forms {

struct LayerFxSettings {
    float hBlur = 0, vBlur = 0;     // sigma, px
    float trailPx = 0;              // px until the tail is down to 1/1000
    float trailLevel = 0.8f;        // 0..1
    float antiPx = 0;               // the antitrail: the same tail to the LEFT of things (ahead of them), px until it is down to 1/1000
    float antiLevel = 0.8f;         // 0..1
    // the tails' low-pass (1: open) and high-pass (0: open), 0..1 of the height as the echo's: the
    // filtered pitches get a shorter, fainter tail
    float trailLow = 1, trailHigh = 0, antiLow = 1, antiHigh = 0;
    float echoPx = 0;               // px between repeats (0: off)
    float echoFeedback = 0.5f;      // each repeat's level over the one before, 0..0.95
    float echoMix = 0.5f;           // the first repeat's level, 0..1
    float echoLow = 1, echoHigh = 0; // low-pass (1: open) and high-pass (0: open), 0..1 of the height
    bool echoOn() const { return echoPx >= 1 && echoMix > 0; }
    float maskAmount=0, maskWidth=4, maskHeight=.25f, maskContrast=1, maskThreshold=0, maskBlur=0, maskSpeed=0;
    int maskSeed=1; bool maskInvert=false;
    // Musical coordinates: anchor beat at headerX, pixels per beat of this layer.
    float maskBeat=0, maskHeaderX=0, maskPixelsPerBeat=1, maskPhase=0;
    bool any() const { return hBlur > 0.05f || vBlur > 0.05f || trailPx >= 1 || antiPx >= 1 || echoOn() || maskAmount > 0; }
};

// The shaders (also read by tests/test_layer_fx.cpp)
inline const char* layerFxVert(){ return R"(
#version 410
uniform mat4 modelViewProjectionMatrix;
layout(location = 0) in vec4 position;
void main(){ gl_Position = modelViewProjectionMatrix * position; }
)"; }

// Separable Gaussian, linear-sampling pairs (about sigma*2.5 taps). Only taps inside the image
// count, and the weights are renormalized over them: nothing comes from outside, and what is near
// an edge keeps its brightness (it doesn't fade into a border that isn't there).
inline const char* layerFxBlurFrag(){ return R"(
#version 410
uniform sampler2D tex;
uniform vec2 size;
uniform vec2 dir;      // (1,0) or (0,1)
uniform float sigma;
out vec4 out_color;
void main(){
    vec2 p = gl_FragCoord.xy;
    float len = dot(size, dir);          // the image's extent along the blur
    float pos = dot(p, dir);             // this pixel's centre along it
    int r = int(ceil(sigma * 2.5));
    vec4 sum = texture(tex, p / size);
    float wsum = 1.0;
    float k = -0.5 / (sigma * sigma);
    for(int i = 1; i <= r; i += 2){
        float w1 = exp(k * float(i * i));
        float w2 = (i + 1 <= r) ? exp(k * float((i + 1) * (i + 1))) : 0.0;
        float w = w1 + w2;
        float o = (float(i) * w1 + float(i + 1) * w2) / w;
        // a pair whose farther pixel is outside: its inside pixel alone, at its own weight
        for(int sgn = -1; sgn <= 1; sgn += 2){
            float far = pos + float(sgn) * float(i + 1), near = pos + float(sgn) * float(i);
            if(far >= 0.0 && far <= len){ sum += texture(tex, (p + dir * o * float(sgn)) / size) * w; wsum += w; }
            else if(near >= 0.0 && near <= len){ sum += texture(tex, (p + dir * float(i) * float(sgn)) / size) * w1; wsum += w1; }
        }
    }
    out_color = sum / wsum;
}
)"; }

// One trail pass: max(self, decay * the pixel `stepPx` to the left)
inline const char* layerFxTrailFrag(){ return R"(
#version 410
uniform sampler2D tex;
uniform float stepPx;
uniform float decay;   // decay per px, to the power stepPx
uniform vec3 filt;     // low-pass, high-pass (0..1 of the height, from the bottom, as the echo's), on (0: no filter)
uniform float height;
out vec4 out_color;
// the tail's filter, 0..1 for this row: where it is below 1 the tail is that much shorter (and
// fainter, in the mix), so the filtered pitches die away sooner, like a reverb's damping
float rowGain(){
    if(filt.z < 0.5) return 1.0;
    const float w = 0.35;
    float v = 1.0 - gl_FragCoord.y / height;      // 0 at the bottom, 1 at the top
    float lo = mix(-w, 1.0, filt.x), hi = mix(0.0, 1.0 + w, filt.y);
    return (1.0 - smoothstep(lo, lo + w, v)) * smoothstep(hi - w, hi, v);
}
void main(){
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec4 c = texelFetch(tex, p, 0);
    int x = p.x - int(stepPx);   // a negative step reads from the right (the antitrail)
    float g = rowGain();
    float d = g >= 1.0 ? decay : g < 0.002 ? 0.0 : pow(decay, 1.0 / g);
    if(x >= 0 && x < textureSize(tex, 0).x) c = max(c, d * texelFetch(tex, ivec2(x, p.y), 0));
    out_color = c;
}
)"; }

// The trail's end: the original, with the tail at its level
inline const char* layerFxMixFrag(){ return R"(
#version 410
uniform sampler2D tex;     // the trail (max over distances, the pixel itself included)
uniform sampler2D orig;
uniform float level;
uniform vec3 filt;     // as the trail pass: low-pass, high-pass, on
uniform float height;
out vec4 out_color;
void main(){
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec4 o = texelFetch(orig, p, 0);
    float g = 1.0;
    if(filt.z > 0.5){
        const float w = 0.35;
        float v = 1.0 - gl_FragCoord.y / height;
        float lo = mix(-w, 1.0, filt.x), hi = mix(0.0, 1.0 + w, filt.y);
        g = (1.0 - smoothstep(lo, lo + w, v)) * smoothstep(hi - w, hi, v);
    }
    out_color = max(o, level * g * texelFetch(tex, p, 0));
}
)"; }

// The echo: the original, with its repeats to the right. Repeat k reads the pixel round(k * delay)
// to the left, at level * feedback^(k-1) * filter^k. The filter is a smooth fade over a third of
// the height (row 0 is the top: the highest pitch); fully open at low = 1, high = 0.
inline const char* layerFxEchoFrag(){ return R"(
#version 410
uniform sampler2D tex;
uniform float height;
uniform float delayPx;
uniform float feedback;
uniform float level;
uniform vec2 filt;     // low-pass, high-pass (0..1 of the height, from the bottom)
out vec4 out_color;
void main(){
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec4 o = texelFetch(tex, p, 0);
    const float w = 0.35;
    float v = 1.0 - gl_FragCoord.y / height;      // 0 at the bottom, 1 at the top
    float lo = mix(-w, 1.0, filt.x), hi = mix(0.0, 1.0 + w, filt.y);
    float g = (1.0 - smoothstep(lo, lo + w, v)) * smoothstep(hi - w, hi, v);
    float a = level * g;
    vec4 e = vec4(0.0);
    for(int k = 1; k <= 128; k++){
        int x = p.x - int(floor(float(k) * delayPx + 0.5));
        if(x < 0 || a < 0.0002) break;
        e = max(e, a * texelFetch(tex, ivec2(x, p.y), 0));
        a *= feedback * g;
    }
    out_color = max(o, e);
}
)"; }

inline const char* layerFxMaskFrag(){ return R"(
#version 410
uniform sampler2D tex;
uniform vec2 size;
uniform vec4 geom; // beat at header, header x, pixels per beat, evolution phase
uniform vec4 mask; // amount, width in beats, height fraction, contrast
uniform float threshold;
uniform bool invert;
uniform uint seed;
uniform bool maskOnly;
out vec4 out_color;
uint hash(uvec3 p){
    uint h=p.x*374761393u+p.y*668265263u+p.z*2246822519u+seed*3266489917u;
    h=(h^(h>>13u))*1274126177u; return h^(h>>16u);
}
float grad(ivec3 p,vec3 d){
    uint h=hash(uvec3(p))&15u;
    float u=h<8u?d.x:d.y;
    float v=h<4u?d.y:(h==12u||h==14u?d.x:d.z);
    return ((h&1u)==0u?u:-u)+((h&2u)==0u?v:-v);
}
float perlin(vec3 p){
    ivec3 i=ivec3(floor(p));vec3 f=fract(p),u=f*f*f*(f*(f*6.0-15.0)+10.0);
    float a=mix(grad(i,f),grad(i+ivec3(1,0,0),f-vec3(1,0,0)),u.x);
    float b=mix(grad(i+ivec3(0,1,0),f-vec3(0,1,0)),grad(i+ivec3(1,1,0),f-vec3(1,1,0)),u.x);
    float c=mix(grad(i+ivec3(0,0,1),f-vec3(0,0,1)),grad(i+ivec3(1,0,1),f-vec3(1,0,1)),u.x);
    float d=mix(grad(i+ivec3(0,1,1),f-vec3(0,1,1)),grad(i+ivec3(1,1,1),f-vec3(1,1,1)),u.x);
    return mix(mix(a,b,u.y),mix(c,d,u.y),u.z);
}
void main(){
    vec2 p=gl_FragCoord.xy;
    float beat=geom.x+(p.x-geom.y)/max(.0001,geom.z);
    vec3 q=vec3(beat/max(.0001,mask.y),(p.y/size.y)/max(.0001,mask.z),geom.w)+vec3(17.31,43.73,9.19);
    float v=pow(clamp(.5+.5*perlin(q),0.0,1.0),max(.01,mask.w));
    if(invert)v=1.0-v;
    if(threshold>0.0)v=step(threshold,v);
    // Premultiplied colour and alpha must be attenuated together.
    out_color=maskOnly?vec4(v):texelFetch(tex,ivec2(p),0)*mix(1.0,v,clamp(mask.x,0.0,1.0));
}
)"; }

inline const char* layerFxMaskApplyFrag(){ return R"(
#version 410
uniform sampler2D tex;
uniform sampler2D maskTex;
uniform float amount;
out vec4 out_color;
void main(){
    ivec2 p=ivec2(gl_FragCoord.xy);
    float v=texelFetch(maskTex,p,0).r;
    out_color=texelFetch(tex,p,0)*mix(1.0,v,clamp(amount,0.0,1.0));
}
)"; }

class LayerFx {
public:
    GLint internalFormat = GL_RGBA16; // 16 bits per channel, as the layer buffers. Export opts into floating-point blur/trail intermediates.
    bool ok = false, tried = false;

    // Processes `f` in place
    void process(ofFbo& f, const LayerFxSettings& s){
        if(!s.any() || !f.isAllocated()) return;
        setup();
        if(!ok) return;
        int w = (int)f.getWidth(), h = (int)f.getHeight();
        alloc(a, w, h); alloc(b, w, h);
        ofFbo* cur = &f;
        auto other = [&](ofFbo* c){ return c == &a ? &b : &a; };
        ofPushStyle();
        ofEnableBlendMode(OF_BLENDMODE_DISABLED);
        auto pass = [&](ofShader& sh, ofFbo& dst, const std::function<void()>& uniforms){
            dst.begin();
            ofClear(0, 0, 0, 0);
            sh.begin();
            uniforms();
            ofSetColor(255);
            ofDrawRectangle(0, 0, w, h);
            sh.end();
            dst.end();
        };
        if(s.hBlur > 0.05f){
            ofFbo* dst = other(cur);
            pass(blur, *dst, [&]{ blur.setUniformTexture("tex", cur->getTexture(), 0); blur.setUniform2f("size", w, h); blur.setUniform2f("dir", 1, 0); blur.setUniform1f("sigma", s.hBlur); });
            cur = dst;
        }
        if(s.vBlur > 0.05f){
            ofFbo* dst = cur == &f ? &a : other(cur);
            pass(blur, *dst, [&]{ blur.setUniformTexture("tex", cur->getTexture(), 0); blur.setUniform2f("size", w, h); blur.setUniform2f("dir", 0, 1); blur.setUniform1f("sigma", s.vBlur); });
            cur = dst;
        }
        // the order: blurs, then the mask, then the echo (it repeats what the mask left), the trail last
        // (over everything, the echo's repeats too)
        if(s.maskAmount > 0){
            ofFbo* dst=other(cur);
            bool soften=s.maskBlur>.05f;
            if(soften){alloc(maskA,w,h);alloc(maskB,w,h);}
            pass(noiseMask,soften?maskA:*dst,[&]{
                noiseMask.setUniformTexture("tex",cur->getTexture(),0);
                noiseMask.setUniform2f("size",w,h);
                noiseMask.setUniform4f("geom",s.maskBeat,s.maskHeaderX,s.maskPixelsPerBeat,s.maskPhase);
                noiseMask.setUniform4f("mask",s.maskAmount,s.maskWidth,s.maskHeight,s.maskContrast);
                noiseMask.setUniform1f("threshold",s.maskThreshold);
                noiseMask.setUniform1i("maskOnly",soften);
                noiseMask.setUniform1i("invert",s.maskInvert);
                glUniform1ui(glGetUniformLocation(noiseMask.getProgram(),"seed"),(GLuint)s.maskSeed);
            });
            if(soften){
                // Blur the thresholded mask itself, then attenuate the untouched
                // layer. Blurring the already-masked image would smear its notes.
                pass(blur,maskB,[&]{blur.setUniformTexture("tex",maskA.getTexture(),0);blur.setUniform2f("size",w,h);blur.setUniform2f("dir",1,0);blur.setUniform1f("sigma",s.maskBlur);});
                pass(blur,maskA,[&]{blur.setUniformTexture("tex",maskB.getTexture(),0);blur.setUniform2f("size",w,h);blur.setUniform2f("dir",0,1);blur.setUniform1f("sigma",s.maskBlur);});
                pass(maskApply,*dst,[&]{maskApply.setUniformTexture("tex",cur->getTexture(),0);maskApply.setUniformTexture("maskTex",maskA.getTexture(),1);maskApply.setUniform1f("amount",s.maskAmount);});
            }
            cur=dst;
        }
        if(s.echoOn()){
            ofFbo* dst = other(cur);
            pass(echo, *dst, [&]{ echo.setUniformTexture("tex", cur->getTexture(), 0); echo.setUniform1f("height", h); echo.setUniform1f("delayPx", s.echoPx);
                echo.setUniform1f("feedback", ofClamp(s.echoFeedback, 0, 0.95f)); echo.setUniform1f("level", ofClamp(s.echoMix, 0, 1));
                echo.setUniform2f("filt", ofClamp(s.echoLow, 0, 1), ofClamp(s.echoHigh, 0, 1)); });
            cur = dst;
        }
        // a tail of `px` at `level`, to the right of things (dir +1: the trail) or to their left (-1: the antitrail)
        auto tail = [&](float px, float level, float dir, float low, float high){
            low = ofClamp(low, 0, 1); high = ofClamp(high, 0, 1);
            const float filtOn = (low < 1 || high > 0) ? 1.0f : 0.0f;
            // keep the input for the mix, then the doubling passes
            alloc(c, w, h);
            ofFbo* orig = cur;
            if(cur != &f){ copy(*cur, c, w, h); orig = &c; }
            float perPx = std::exp(-6.9078f / px);   // 1/1000 at trailPx
            int steps = (int)std::ceil(std::log2(std::max(2.0f, px * 1.5f)));
            ofFbo* src = cur;
            for(int i = 0; i < steps; i++){
                float st = (float)(1 << i);
                ofFbo* dst = (src == &a) ? &b : &a;
                pass(trail, *dst, [&]{ trail.setUniformTexture("tex", src->getTexture(), 0); trail.setUniform1f("stepPx", dir * st); trail.setUniform1f("decay", std::pow(perPx, st));
                    trail.setUniform3f("filt", low, high, filtOn); trail.setUniform1f("height", h); });
                src = dst;
            }
            ofFbo* dst = (src == &a) ? &b : &a;
            pass(mix, *dst, [&]{ mix.setUniformTexture("tex", src->getTexture(), 0); mix.setUniformTexture("orig", orig->getTexture(), 1); mix.setUniform1f("level", ofClamp(level, 0, 1));
                mix.setUniform3f("filt", low, high, filtOn); mix.setUniform1f("height", h); });
            cur = dst;
        };
        if(s.trailPx >= 1) tail(s.trailPx, s.trailLevel, 1, s.trailLow, s.trailHigh);
        if(s.antiPx >= 1) tail(s.antiPx, s.antiLevel, -1, s.antiLow, s.antiHigh);
        if(cur != &f) copy(*cur, f, w, h);
        ofPopStyle();
    }

private:
    ofShader blur, trail, mix, echo, plain, noiseMask, maskApply;
    ofFbo a, b, c, maskA, maskB;
    void alloc(ofFbo& x, int w, int h){
        if(x.isAllocated() && (int)x.getWidth() == w && (int)x.getHeight() == h && x.getTexture().getTextureData().glInternalFormat == internalFormat) return;
        ofFboSettings st; st.width = w; st.height = h; st.internalformat = internalFormat;
        x.allocate(st);
    }
    void copy(ofFbo& src, ofFbo& dst, int w, int h){
        dst.begin();
        ofClear(0, 0, 0, 0);
        plain.begin();
        plain.setUniformTexture("tex", src.getTexture(), 0);
        ofSetColor(255);
        ofDrawRectangle(0, 0, w, h);
        plain.end();
        dst.end();
    }
    void setup(){
        if(tried) return;
        tried = true;
        auto make = [](ofShader& sh, const char* frag){
            bool r = sh.setupShaderFromSource(GL_VERTEX_SHADER, layerFxVert()) && sh.setupShaderFromSource(GL_FRAGMENT_SHADER, frag);
            if(r){ sh.bindDefaults(); r = sh.linkProgram(); }
            return r;
        };
        static const char* plainFrag = R"(
#version 410
uniform sampler2D tex;
out vec4 out_color;
void main(){ out_color = texelFetch(tex, ivec2(gl_FragCoord.xy), 0); }
)";
        ok = make(blur, layerFxBlurFrag()) && make(trail, layerFxTrailFrag()) && make(mix, layerFxMixFrag()) && make(echo, layerFxEchoFrag()) && make(plain, plainFrag) && make(noiseMask,layerFxMaskFrag()) && make(maskApply,layerFxMaskApplyFrag());
        if(!ok) ofLogError("Forms Box") << "layer effects shaders failed";
    }
};

} // namespace forms
