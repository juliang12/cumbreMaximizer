#pragma once
// Compresor simple feed-forward con rodilla suave (sin dependencias de JUCE).

#include <algorithm>
#include <cmath>

namespace cumbre
{
class Compressor
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); updateCoefs(); }
    void reset() { envDb = 0.0f; }

    void set (float thresholdDb, float ratio, float attackMs, float releaseMs, float kneeDb, float makeupDb)
    {
        thr = thresholdDb; rat = std::max (1.0f, ratio); knee = std::max (0.0f, kneeDb); makeup = makeupDb;
        if (std::abs (attackMs - atkMs) > 1.0e-4f || std::abs (releaseMs - relMs) > 1.0e-4f) { atkMs = attackMs; relMs = releaseMs; updateCoefs(); }
    }

    /** Devuelve la ganancia (lineal) para una muestra cuyo detector es 'level' (valor absoluto). */
    float gainFor (float level)
    {
        const float inDb = 20.0f * std::log10 (std::max (level, 1.0e-6f));
        const float over = inDb - thr;
        float grDb = 0.0f;
        if (over >= knee * 0.5f)       grDb = over * (1.0f - 1.0f / rat);
        else if (over > -knee * 0.5f)  grDb = (1.0f - 1.0f / rat) * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);

        envDb += (grDb - envDb) * (grDb > envDb ? atk : rel);
        lastGr = std::max (lastGr, envDb);
        return std::pow (10.0f, (makeup - envDb) / 20.0f);
    }

    float takeMaxReductionDb() { const float g = lastGr; lastGr = 0.0f; return g; }

private:
    void updateCoefs()
    {
        atk = 1.0f - std::exp (-1.0f / std::max (1.0f, atkMs * 0.001f * (float) fs));
        rel = 1.0f - std::exp (-1.0f / std::max (1.0f, relMs * 0.001f * (float) fs));
    }

    double fs = 48000.0;
    float thr = 0.0f, rat = 2.0f, knee = 6.0f, makeup = 0.0f, atkMs = 10.0f, relMs = 100.0f;
    float atk = 0.01f, rel = 0.001f, envDb = 0.0f, lastGr = 0.0f;
};
} // namespace cumbre
