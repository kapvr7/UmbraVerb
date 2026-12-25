#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace umbra {
constexpr float pi = 3.14159265f;

struct Line {
    std::vector<float> b; int w = 0;
    void init(int n) { b.assign((size_t)n, 0.f); w = 0; }
    void push(float x) { b[(size_t)w] = x; if (++w == (int)b.size()) w = 0; }
    float at(int d) const { int i = w - d; if (i < 0) i += (int)b.size(); return b[(size_t)i]; }
    // Hermite interpolation keeps highs intact while delays are modulated
    float read(float d) const {
        int i = (int)d; float f = d - i;
        float a = at(i - 1), x = at(i), y = at(i + 1), z = at(i + 2);
        float c1 = .5f * (y - a), c2 = a - 2.5f * x + 2.f * y - .5f * z, c3 = .5f * (z - a) + 1.5f * (x - y);
        return ((c3 * f + c2) * f + c1) * f + x;
    }
    float allpass(float in, int d, float g) { float z = at(d), v = in + g * z; push(v); return z - g * v; }
};
struct LP {
    float z = 0;
    float run(float x, float a) { z += a * (x - z); return z; }
};

struct Params {
    int mode = 3, colour = 0;
    float mix = .35f, predelay = 20, decay = 2.5f, size = .5f, diffusion = .8f, modRate = .7f, modDepth = .4f,
          bassMult = 1.2f, bassFreq = 400, damping = 6000, loCut = 20, hiCut = 16000, width = 1;
};

class Reverb {
public:
    void prepare(double rate) {
        sr = (float)rate;
        for (auto& l : fdn) l.init((int)(sr * .5f));
        for (auto& c : diff) for (auto& l : c) l.init((int)(sr * .05f));
        for (auto& l : pre) l.init((int)(sr * .6f));
        for (int i = 0; i < 8; ++i) { phase[i] = i / 8.f; damp[i] = {}; bass[i] = {}; }
        for (int c = 0; c < 2; ++c) lo[c] = hi[c] = {};
        first = true;
    }

    void process(float* L, float* R, int n, const Params& p) {
        static const float base[8] = {29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 73.3f};
        static const float ap[2][4] = {{4.77f, 3.59f, 12.73f, 9.31f}, {5.1f, 3.9f, 11.9f, 8.7f}};
        // Room, Chamber, Plate, Hall, Ambient
        static const float scale[5] = {.45f, .65f, .55f, 1.2f, 1.8f};
        static const float apScale[5] = {.6f, .9f, 1.f, 1.3f, 1.8f};
        static const float modScale[5] = {.5f, .8f, .7f, 1.f, 1.8f};
        const int m = std::clamp(p.mode, 0, 4);
        const float colourCut = p.colour == 1 ? 9000.f : p.colour == 2 ? 5000.f : 22000.f;
        const float colourMod = p.colour == 0 ? 1.f : 1.5f;
        const float aDamp = coef(std::min(p.damping, colourCut)), aBass = coef(p.bassFreq),
                    aLo = coef(p.loCut), aHi = coef(std::min(p.hiCut, colourCut));
        const float tScale = scale[m] * (.4f + 1.2f * p.size), tPre = 1.f + p.predelay * .001f * sr;
        const float smooth = 1.f - std::exp(-1.f / (.15f * sr));
        if (first) { curScale = tScale; curPre = tPre; first = false; }
        const float depth = p.modDepth * modScale[m] * colourMod * .0008f * sr;
        const float g = p.diffusion * .75f;
        const float dry = std::cos(p.mix * pi * .5f), wet = std::sin(p.mix * pi * .5f);

        for (int s = 0; s < n; ++s) {
            curScale += smooth * (tScale - curScale);
            curPre += smooth * (tPre - curPre);
            const float in[2] = {L[s], R[s]};
            float d[2];
            for (int c = 0; c < 2; ++c) {
                pre[c].push(in[c]);
                d[c] = pre[c].read(std::max(2.f, curPre));
                for (int k = 0; k < 4; ++k)
                    d[c] = diff[c][k].allpass(d[c], std::max(1, (int)(ap[c][k] * apScale[m] * .001f * sr)), g);
            }
            float v[8], sum = 0, outL = 0, outR = 0;
            for (int i = 0; i < 8; ++i) {
                phase[i] += p.modRate * (1.f + .13f * i) / sr;
                phase[i] -= std::floor(phase[i]);
                const float len = base[i] * curScale * .001f * sr;
                const float x = fdn[i].read(std::max(3.f, len + depth * std::sin(2 * pi * phase[i])));
                outL += (i & 1 ? -x : x);
                outR += (i & 2 ? -x : x);
                // per-line decay: T60 = decay, with a separate multiplier for lows
                const float e = -3.f * len / (sr * p.decay);
                const float gm = std::pow(10.f, e), gl = std::pow(10.f, e / p.bassMult);
                const float low = bass[i].run(x, aBass);
                v[i] = damp[i].run(low * gl + (x - low) * gm, aDamp);
                sum += v[i];
            }
            for (int i = 0; i < 8; ++i) fdn[i].push(v[i] - .25f * sum + .5f * d[i & 1]);

            float w[2] = {outL * .4f, outR * .4f};
            for (int c = 0; c < 2; ++c) {
                w[c] -= lo[c].run(w[c], aLo);
                w[c] = hi[c].run(w[c], aHi);
            }
            const float mid = .5f * (w[0] + w[1]), side = .5f * (w[0] - w[1]) * p.width;
            L[s] = in[0] * dry + (mid + side) * wet;
            R[s] = in[1] * dry + (mid - side) * wet;
        }
    }

private:
    float coef(float f) const { return 1.f - std::exp(-2 * pi * std::min(f, .45f * sr) / sr); }
    Line fdn[8], diff[2][4], pre[2];
    LP damp[8], bass[8], lo[2], hi[2];
    float phase[8] = {}, sr = 48000, curScale = 1, curPre = 1;
    bool first = true;
};
}
