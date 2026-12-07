#pragma once
// Limitador de picos con lookahead (sin dependencias de JUCE).
//
// Algoritmo:
//  1. Para cada muestra se calcula la ganancia necesaria para no superar el techo.
//  2. Se toma el mínimo de esa ganancia en una ventana de "lookahead" (mínimo deslizante).
//  3. Release: fijo, o automático (rápido en transitorios, lento en pasajes sostenidos).
//  4. Un filtro promedio de la misma longitud convierte el escalón en una rampa (el "attack").
//  5. El audio se retrasa (ventana - 1) muestras para que la rampa llegue antes que el pico.
// Con esto el pico nunca supera el techo y el ataque no produce clics.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace cumbre
{
class LookaheadLimiter
{
public:
    /** windowSamples = largo del lookahead en muestras (la latencia será windowSamples - 1). */
    void prepareSamples (double sampleRate, int numChannels, int windowSamples)
    {
        sr = sampleRate;
        window = std::max (2, windowSamples);
        delayLen = window - 1;
        delay.assign ((size_t) std::max (1, numChannels), std::vector<float> ((size_t) delayLen, 0.0f));
        dqVal.assign ((size_t) window + 1, 1.0f);
        dqIdx.assign ((size_t) window + 1, 0);
        box.assign ((size_t) window, 1.0f);
        updateReleaseCoef();
        reset();
    }

    void prepare (double sampleRate, int numChannels, double lookaheadMs)
    {
        prepareSamples (sampleRate, numChannels, (int) std::lround (lookaheadMs * 0.001 * sampleRate));
    }

    void reset()
    {
        for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0f);
        delayPos = 0;
        dqHead = dqTail = dqCount = 0;
        std::fill (box.begin(), box.end(), 1.0f);
        boxSum = (double) window;
        boxPos = 0;
        releaseState = 1.0f;
        averageGain = 1.0f;
        sampleIndex = 0;
        minGainInBlock = 1.0f;
    }

    /** Latencia que agrega el limitador, en muestras. */
    int getLatency() const { return delayLen; }

    void setCeilingDb (float db) { ceiling = std::pow (10.0f, db / 20.0f); }
    void setCeilingGain (float g) { ceiling = g; }
    void setAutoRelease (bool shouldBeAuto) { autoRelease = shouldBeAuto; }
    void setReleaseMs (float ms)
    {
        if (std::abs (ms - releaseMs) > 1.0e-4f) { releaseMs = ms; updateReleaseCoef(); }
    }

    /** Procesa en el lugar. Si active == false sólo retrasa el audio (la latencia no cambia). */
    void process (float* const* channels, int numChannels, int numSamples, bool active)
    {
        const int nch = std::min (numChannels, (int) delay.size());

        for (int i = 0; i < numSamples; ++i)
        {
            float target = 1.0f;
            if (active)
            {
                float peak = 0.0f;
                for (int c = 0; c < nch; ++c)
                    peak = std::max (peak, std::abs (channels[c][i]));
                if (peak > ceiling)
                    target = ceiling / peak;
            }

            pushMin (target);
            const float held = dqVal[(size_t) dqHead];

            if (held < releaseState)
            {
                releaseState = held;
            }
            else
            {
                float coef = releaseCoef;
                if (autoRelease)
                {
                    // más profundo que el promedio = transitorio -> release rápido
                    const float t = std::clamp ((averageGain - releaseState) * 20.0f, 0.0f, 1.0f);
                    coef = slowCoef + (fastCoef - slowCoef) * t;
                }
                releaseState += (held - releaseState) * coef;
            }
            averageGain += (releaseState - averageGain) * averageCoef;

            boxSum += (double) releaseState - (double) box[(size_t) boxPos];
            box[(size_t) boxPos] = releaseState;
            if (++boxPos == window)
            {
                boxPos = 0;
                double s = 0.0;
                for (float v : box) s += v;
                boxSum = s;
            }
            const float gain = std::min (1.0f, (float) (boxSum / (double) window));
            minGainInBlock = std::min (minGainInBlock, gain);

            for (int c = 0; c < nch; ++c)
            {
                float& slot = delay[(size_t) c][(size_t) delayPos];
                const float delayed = slot;
                slot = channels[c][i];
                float y = delayed * gain;
                if (active) y = std::clamp (y, -ceiling, ceiling);
                channels[c][i] = y;
            }
            if (++delayPos == delayLen) delayPos = 0;
            ++sampleIndex;
        }
    }

    /** Devuelve la ganancia mínima desde la última llamada (1 = sin reducción). */
    float takeMinGain()
    {
        const float g = minGainInBlock;
        minGainInBlock = 1.0f;
        return g;
    }

private:
    static float coefFor (double ms, double rate)
    {
        const double samples = std::max (1.0, ms * 0.001 * rate);
        return (float) (1.0 - std::exp (-1.0 / samples));
    }

    void updateReleaseCoef()
    {
        releaseCoef = coefFor (releaseMs, sr);
        fastCoef = coefFor (releaseMs * 0.3, sr);
        slowCoef = coefFor (releaseMs * 3.0, sr);
        averageCoef = coefFor (800.0, sr);
    }

    void pushMin (float v)
    {
        const int cap = window + 1;
        while (dqCount > 0)
        {
            const int back = (dqTail - 1 + cap) % cap;
            if (dqVal[(size_t) back] >= v) { dqTail = back; --dqCount; }
            else break;
        }
        dqVal[(size_t) dqTail] = v;
        dqIdx[(size_t) dqTail] = sampleIndex;
        dqTail = (dqTail + 1) % cap;
        ++dqCount;
        while (dqIdx[(size_t) dqHead] <= sampleIndex - window)
        {
            dqHead = (dqHead + 1) % cap;
            --dqCount;
        }
    }

    double sr = 44100.0;
    int window = 2, delayLen = 1;
    float ceiling = 1.0f, releaseMs = 60.0f, releaseCoef = 0.001f, releaseState = 1.0f;
    float fastCoef = 0.001f, slowCoef = 0.001f, averageCoef = 0.0001f, averageGain = 1.0f;
    bool autoRelease = false;

    std::vector<std::vector<float>> delay;
    int delayPos = 0;

    std::vector<float> dqVal;
    std::vector<int64_t> dqIdx;
    int dqHead = 0, dqTail = 0, dqCount = 0;

    std::vector<float> box;
    double boxSum = 0.0;
    int boxPos = 0;

    int64_t sampleIndex = 0;
    float minGainInBlock = 1.0f;
};
} // namespace cumbre
