#pragma once
// Etapa previa a la maximización (a la frecuencia base). Sin dependencias de JUCE.
//   DC -> Tono (oscuro/brillante) -> Low-end (compresión de graves) + Bass enhance -> Mono bass -> Mid/Side

#include <algorithm>
#include <cmath>

#include "Compressor.h"
#include "Filters.h"

namespace cumbre
{
struct FrontEndSettings
{
    bool dcFilter = true;
    float tone = 0.0f;          // -1 oscuro .. +1 brillante
    float toneXoverHz = 2000.0f;
    float lowEnd = 0.0f;        // 0 normal .. 1 tight
    float lowXoverHz = 120.0f;
    float bassEnhance = 0.0f;   // 0..1
    float monoBassHz = 20.0f;   // <= 20 = apagado
    float balance = 0.0f;       // -1 mid .. +1 side
    float stereoEnhance = 0.0f; // 0..1
};

class FrontEnd
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        dc.prepare (fs, 5.0);
        lowComp.prepare (fs);
        sideHp.setHighPass (fs, 150.0);
        reset();
    }

    void reset()
    {
        dc.reset(); lowShelf.reset(); highShelf.reset(); lowSplit.reset(); monoSplit.reset(); sideHp.reset();
        lowComp.reset();
        lastTone = lastToneF = -999.0f;
    }

    /** Procesa estéreo (o mono si R == nullptr). */
    void process (float* L, float* R, int n, const FrontEndSettings& s)
    {
        const int nch = R != nullptr ? 2 : 1;
        float* ch[2] = { L, R != nullptr ? R : L };

        if (std::abs (s.tone - lastTone) > 1.0e-5f || std::abs (s.toneXoverHz - lastToneF) > 1.0e-3f)
        {
            lastTone = s.tone; lastToneF = s.toneXoverHz;
            const double g = 6.0 * (double) s.tone;
            lowShelf.setLowShelf (fs, s.toneXoverHz, -g * 0.5);
            highShelf.setHighShelf (fs, s.toneXoverHz, g * 0.5);
        }
        const bool toneOn = std::abs (s.tone) > 0.001f;
        const bool lowOn = s.lowEnd > 0.001f || s.bassEnhance > 0.001f;
        const bool monoOn = nch == 2 && s.monoBassHz > 20.5f;
        if (lowOn)  lowSplit.setFrequency (fs, s.lowXoverHz);
        if (monoOn) monoSplit.setFrequency (fs, s.monoBassHz);

        const float t = s.lowEnd;
        lowComp.set (-8.0f - 16.0f * t, 1.0f + 5.0f * t, 6.0f, 90.0f, 6.0f, 4.0f * t);

        const float midGain = 1.0f - 0.5f * std::max (0.0f, s.balance);
        const float sideGain = 1.0f + 0.5f * s.balance;
        const bool stereoOn = nch == 2 && (std::abs (s.balance) > 0.001f || s.stereoEnhance > 0.001f);

        for (int i = 0; i < n; ++i)
        {
            float x[2];
            for (int c = 0; c < nch; ++c)
            {
                float v = ch[c][i];
                if (s.dcFilter) v = dc.process (v, c);
                if (toneOn) v = highShelf.process (lowShelf.process (v, c), c);
                x[c] = v;
            }

            if (lowOn)
            {
                float lo[2], hi[2];
                float lvl = 0.0f;
                for (int c = 0; c < nch; ++c) { lowSplit.split (x[c], c, lo[c], hi[c]); lvl = std::max (lvl, std::abs (lo[c])); }
                const float g = t > 0.001f ? lowComp.gainFor (lvl) : 1.0f;
                for (int c = 0; c < nch; ++c)
                {
                    float l = lo[c] * g;
                    if (s.bassEnhance > 0.001f)
                        l = l * (1.0f + 0.35f * s.bassEnhance) + s.bassEnhance * 0.35f * std::tanh (3.0f * l);
                    x[c] = l + hi[c];
                }
            }

            if (monoOn)
            {
                float lo[2], hi[2];
                for (int c = 0; c < 2; ++c) monoSplit.split (x[c], c, lo[c], hi[c]);
                const float m = 0.5f * (lo[0] + lo[1]);
                x[0] = m + hi[0];
                x[1] = m + hi[1];
            }

            if (stereoOn)
            {
                const float mid = 0.5f * (x[0] + x[1]) * midGain;
                float side = 0.5f * (x[0] - x[1]) * sideGain;
                side += s.stereoEnhance * sideHp.process (side, 0);
                x[0] = mid + side;
                x[1] = mid - side;
            }

            for (int c = 0; c < nch; ++c) ch[c][i] = x[c];
        }
    }

    float takeLowEndReductionDb() { return lowComp.takeMaxReductionDb(); }

private:
    double fs = 48000.0;
    DcBlocker dc;
    Biquad lowShelf, highShelf, sideHp;
    CrossoverLR4 lowSplit, monoSplit;
    Compressor lowComp;
    float lastTone = -999.0f, lastToneF = -999.0f;
};

/** Dither TPDF a N bits (8..24). */
class Dither
{
public:
    float process (float x, int bits)
    {
        const float lsb = 1.0f / (float) (1 << (bits - 1));
        const float noise = (rnd() - rnd()) * lsb;
        return std::round ((x + noise) / lsb) * lsb;
    }

private:
    float rnd()
    {
        state = state * 1664525u + 1013904223u;
        return (float) (state >> 8) / 16777216.0f;
    }
    unsigned state = 22222u;
};
} // namespace cumbre
