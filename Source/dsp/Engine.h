#pragma once
// Motor de maximización (corre sobremuestreado). Sin dependencias de JUCE.
//
//   sauce/saturación -> [pre-compresor] -> clip y/o limitador (banda ancha o 3 bandas) -> limitador final
//
// La latencia es siempre la misma en todos los modos (dos etapas de lookahead), así cambiar de modo
// no desplaza el audio.

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "Compressor.h"
#include "Filters.h"
#include "Limiter.h"
#include "Saturation.h"

namespace cumbre
{
enum class Mode
{
    ClipSoft, ClipHard, ClipAnalog, ClipMultiband,
    LimTransparent, LimPunch, LimSmooth, LimMultiband,
    MaxMultiStage, MaxSmart, MaxAutoRelease, MaxLoud,
    count
};

inline const char* modeName (int m)
{
    static const char* names[] = {
        "Clipper suave", "Clipper duro", "Clipper analógico", "Clipper multibanda",
        "Limitador transparente", "Limitador punch", "Limitador suave", "Limitador multibanda",
        "Maximizador multi-etapa", "Maximizador inteligente", "Maximizador auto-release", "Maximizador agresivo" };
    return names[std::clamp (m, 0, (int) Mode::count - 1)];
}

enum class ClipType { None, Knee, Analog };

struct ModeConfig
{
    bool multiband = false;
    ClipType clip = ClipType::None;
    float clipKneeBias = 0.0f;     // se suma a la rodilla que da "Carácter"
    float clipOffsetDb = 0.0f;     // umbral del clip relativo al techo
    bool stageA = false;           // limitador intermedio (o por banda)
    float stageAOffsetDb = 0.0f;
    float stageAReleaseScale = 1.0f;
    bool stageAAuto = false;
    float finalReleaseScale = 1.0f;
    bool finalAuto = false;
    bool preComp = false;
    float extraWarmth = 0.0f;      // saturación de cinta extra
};

inline ModeConfig getModeConfig (Mode m)
{
    ModeConfig c;
    switch (m)
    {
        case Mode::ClipSoft:       c.clip = ClipType::Knee; c.clipKneeBias = -0.2f; break;
        case Mode::ClipHard:       c.clip = ClipType::Knee; c.clipKneeBias = 1.0f; break;
        case Mode::ClipAnalog:     c.clip = ClipType::Analog; break;
        case Mode::ClipMultiband:  c.multiband = true; c.clip = ClipType::Knee; break;
        case Mode::LimTransparent: break;
        case Mode::LimPunch:       c.clip = ClipType::Knee; c.clipKneeBias = 0.3f; c.clipOffsetDb = 2.0f; c.finalReleaseScale = 0.5f; break;
        case Mode::LimSmooth:      c.stageA = true; c.stageAOffsetDb = 2.0f; c.stageAReleaseScale = 4.0f; c.finalReleaseScale = 1.5f; break;
        case Mode::LimMultiband:   c.multiband = true; c.stageA = true; c.stageAOffsetDb = 0.5f; break;
        case Mode::MaxMultiStage:  c.clip = ClipType::Knee; c.clipOffsetDb = 3.0f; c.stageA = true; c.stageAOffsetDb = 1.0f;
                                   c.stageAReleaseScale = 2.5f; c.finalReleaseScale = 0.5f; break;
        case Mode::MaxSmart:       c.preComp = true; c.clip = ClipType::Knee; c.clipOffsetDb = 2.0f; c.finalAuto = true; break;
        case Mode::MaxAutoRelease: c.stageA = true; c.stageAOffsetDb = 1.5f; c.stageAAuto = true; c.finalAuto = true; break;
        case Mode::MaxLoud:        c.clip = ClipType::Analog; c.clipKneeBias = 0.2f; c.clipOffsetDb = 1.5f; c.stageA = true;
                                   c.stageAOffsetDb = 0.5f; c.stageAAuto = true; c.finalReleaseScale = 0.4f; c.extraWarmth = 0.15f; break;
        case Mode::count: default: break;
    }
    return c;
}

struct EngineSettings
{
    Mode mode = Mode::ClipSoft;
    float ceilingDb = -1.0f;
    float character = 0.5f;          // 0 = duro, 1 = suave
    float sauceAmount = 0.0f;        // 0..1
    SauceType sauceType = SauceType::Inflate;
    float lowSplitHz = 120.0f;       // crossover graves (multibanda)
    float highSplitHz = 3500.0f;
};

class MaximizerEngine
{
public:
    /** rate = frecuencia sobremuestreada; latencyBase = lookahead en muestras a la frecuencia base. */
    void prepare (double rate, int numChannels, int maxBlock, int factor, int lookaheadBaseSamples)
    {
        fs = rate;
        nch = std::clamp (numChannels, 1, 2);
        const int window = factor * lookaheadBaseSamples + 1;
        latencyOs = window - 1;
        limA.prepareSamples (fs, nch, window);
        // el limitador final corre a la frecuencia base, DESPUÉS de bajar el sobremuestreo:
        // así los filtros del sobremuestreo no pueden generar picos por encima del techo.
        limB.prepareSamples (fs / factor, nch, lookaheadBaseSamples + 1);
        for (auto& l : bandLim) l.prepareSamples (fs, nch, window);
        for (auto& b : bands) for (auto& ch : b) ch.assign ((size_t) maxBlock, 0.0f);
        preComp.prepare (fs);
        exciterHp.setHighPass (fs, 3000.0);
        dc.prepare (fs, 8.0);
        reset();
    }

    void reset()
    {
        limA.reset(); limB.reset();
        for (auto& l : bandLim) l.reset();
        xLow.reset(); xHigh.reset(); xLowAlign.reset();
        exciterHp.reset(); dc.reset(); preComp.reset();
        clipMaxRatio = 1.0f;
    }

    /** Latencia de process() en muestras sobremuestreadas. */
    int getLatencyOs() const { return latencyOs; }
    /** Latencia de processFinal() en muestras a la frecuencia base. */
    int getFinalLatency() const { return limB.getLatency(); }

    /** Etapa sobremuestreada: sauce, clip y limitador intermedio. */
    void process (float* const* ch, int numSamples, const EngineSettings& s)
    {
        if (s.mode != lastMode) { reset(); lastMode = s.mode; }
        const ModeConfig cfg = getModeConfig (s.mode);
        const float ceiling = std::pow (10.0f, s.ceilingDb / 20.0f);
        const float knee = std::clamp (0.98f - 0.68f * s.character + cfg.clipKneeBias * 0.5f, 0.25f, 1.0f);
        const float clipThr = ceiling * std::pow (10.0f, cfg.clipOffsetDb / 20.0f);
        const float releaseMs = 15.0f + 385.0f * s.character * s.character;

        // --- 1) sauce + calidez ---
        const float warmth = cfg.extraWarmth;
        const bool asymmetric = (s.sauceAmount > 0.0f && s.sauceType == SauceType::Tube);
        for (int c = 0; c < nch; ++c)
        {
            float* d = ch[c];
            for (int i = 0; i < numSamples; ++i)
            {
                float x = d[i];
                if (s.sauceType == SauceType::Exciter)
                {
                    const float h = exciterHp.process (x, c);
                    x += s.sauceAmount * 0.8f * (std::tanh (4.0f * h) * 0.5f - h * 0.25f);
                }
                else
                {
                    x = sauce (x / ceiling, s.sauceType, s.sauceAmount) * ceiling;
                }
                if (warmth > 0.0f) x = sauce (x, SauceType::Tape, warmth);
                if (asymmetric) x = dc.process (x, c);
                d[i] = x;
            }
        }

        // --- 2) pre-compresión (modo inteligente) ---
        if (cfg.preComp)
        {
            preComp.set (s.ceilingDb - 6.0f, 2.0f, 15.0f, 180.0f, 8.0f, 0.0f);
            for (int i = 0; i < numSamples; ++i)
            {
                float lvl = 0.0f;
                for (int c = 0; c < nch; ++c) lvl = std::max (lvl, std::abs (ch[c][i]));
                const float g = preComp.gainFor (lvl);
                for (int c = 0; c < nch; ++c) ch[c][i] *= g;
            }
        }

        // --- 3) clip + etapa A (banda ancha o multibanda) ---
        if (cfg.multiband)
        {
            xLow.setFrequency (fs, s.lowSplitHz);
            xHigh.setFrequency (fs, s.highSplitHz);
            xLowAlign.setFrequency (fs, s.highSplitHz);
            for (int c = 0; c < nch; ++c)
                for (int i = 0; i < numSamples; ++i)
                {
                    float lo, rest, mid, hi;
                    xLow.split (ch[c][i], c, lo, rest);
                    xHigh.split (rest, c, mid, hi);
                    bands[0][(size_t) c][(size_t) i] = xLowAlign.allpass (lo, c);
                    bands[1][(size_t) c][(size_t) i] = mid;
                    bands[2][(size_t) c][(size_t) i] = hi;
                }

            for (size_t b = 0; b < 3; ++b)
            {
                float* bp[2] = { bands[b][0].data(), bands[b][nch > 1 ? 1 : 0].data() };
                if (cfg.clip != ClipType::None)
                    applyClip (bp, numSamples, cfg.clip, clipThr, knee);
                bandLim[b].setCeilingGain (ceiling * std::pow (10.0f, cfg.stageAOffsetDb / 20.0f));
                bandLim[b].setReleaseMs (releaseMs * (b == 0 ? 2.0f : 1.0f));
                bandLim[b].process (bp, nch, numSamples, cfg.stageA);
            }
            for (int c = 0; c < nch; ++c)
                for (int i = 0; i < numSamples; ++i)
                    ch[c][i] = bands[0][(size_t) c][(size_t) i] + bands[1][(size_t) c][(size_t) i] + bands[2][(size_t) c][(size_t) i];
        }
        else
        {
            if (cfg.clip != ClipType::None)
                applyClip (ch, numSamples, cfg.clip, clipThr, knee);
            limA.setCeilingGain (ceiling * std::pow (10.0f, cfg.stageAOffsetDb / 20.0f));
            limA.setReleaseMs (releaseMs * cfg.stageAReleaseScale);
            limA.setAutoRelease (cfg.stageAAuto);
            limA.process (ch, nch, numSamples, cfg.stageA);
        }

    }

    /** Limitador final a la frecuencia base (siempre activo: garantiza el techo). */
    void processFinal (float* const* ch, int numSamples, const EngineSettings& s)
    {
        const ModeConfig cfg = getModeConfig (s.mode);
        const float releaseMs = 15.0f + 385.0f * s.character * s.character;
        limB.setCeilingDb (s.ceilingDb);
        limB.setReleaseMs (releaseMs * cfg.finalReleaseScale);
        limB.setAutoRelease (cfg.finalAuto);
        limB.process (ch, nch, numSamples, true);
    }

    /** Reducción del clipper en dB desde la última lectura. */
    float takeClipDb()
    {
        const float r = clipMaxRatio;
        clipMaxRatio = 1.0f;
        return 20.0f * std::log10 (std::max (1.0f, r));
    }

    /** Reducción total de los limitadores en dB desde la última lectura. */
    float takeLimiterDb()
    {
        float a = limA.takeMinGain();
        for (auto& l : bandLim) a = std::min (a, l.takeMinGain());
        const float b = limB.takeMinGain();
        return -20.0f * std::log10 (std::max (1.0e-6f, a * b)) + preComp.takeMaxReductionDb();
    }

private:
    void applyClip (float* const* ch, int numSamples, ClipType type, float thr, float knee)
    {
        float maxRatio = clipMaxRatio;
        for (int c = 0; c < nch; ++c)
        {
            float* d = ch[c];
            for (int i = 0; i < numSamples; ++i)
            {
                const float x = d[i];
                const float y = type == ClipType::Analog ? analogClip (x, thr, knee) : kneeClip (x, thr, knee);
                const float ax = std::abs (x), ay = std::abs (y);
                if (ay > 1.0e-6f && ax > ay) maxRatio = std::max (maxRatio, ax / ay);
                d[i] = y;
            }
        }
        clipMaxRatio = maxRatio;
    }

    double fs = 48000.0;
    int nch = 2, latencyOs = 0;
    Mode lastMode = Mode::count;

    LookaheadLimiter limA, limB;
    std::array<LookaheadLimiter, 3> bandLim;
    std::array<std::array<std::vector<float>, 2>, 3> bands;
    CrossoverLR4 xLow, xHigh, xLowAlign;
    Compressor preComp;
    Biquad exciterHp;
    DcBlocker dc;
    float clipMaxRatio = 1.0f;
};
} // namespace cumbre
