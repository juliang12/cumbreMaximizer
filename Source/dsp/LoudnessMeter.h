#pragma once
// Medidor de sonoridad LUFS según ITU-R BS.1770 / EBU R128 (sin dependencias de JUCE).
// Momentáneo (400 ms), corto plazo (3 s) e integrado (con compuertas -70 LUFS y -10 LU).

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace cumbre
{
class LoudnessMeter
{
public:
    static constexpr float silence = -100.0f;

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate;
        designKWeighting();
        state.assign ((size_t) numChannels, {});
        blockLen = std::max (1, (int) std::lround (fs * 0.1)); // bloques de 100 ms
        reset();
    }

    void reset()
    {
        for (auto& s : state) s = {};
        blockAcc = 0.0;
        blockCount = 0;
        blocks.fill (0.0);
        blockWrite = 0;
        blocksSeen = 0;
        histCount.fill (0);
        histPower.fill (0.0);
        momentary = shortTerm = integrated = silence;
    }

    void process (const float* const* channels, int numChannels, int numSamples)
    {
        const int nch = std::min (numChannels, (int) state.size());
        for (int i = 0; i < numSamples; ++i)
        {
            double sumSq = 0.0;
            for (int c = 0; c < nch; ++c)
            {
                const double y = filter (state[(size_t) c], (double) channels[c][i]);
                sumSq += y * y; // peso 1.0 para L y R
            }
            blockAcc += sumSq;
            if (++blockCount == blockLen)
                finishBlock();
        }
    }

    float getMomentary()  const { return momentary; }
    float getShortTerm()  const { return shortTerm; }
    float getIntegrated() const { return integrated; }

private:
    struct Biquad { double b0, b1, b2, a1, a2; };
    struct ChannelState { double x1 = 0, x2 = 0, y1 = 0, y2 = 0, z1 = 0, z2 = 0; };

    static float toLufs (double power)
    {
        if (power <= 1.0e-12) return silence;
        return (float) (-0.691 + 10.0 * std::log10 (power));
    }

    void designKWeighting()
    {
        const double pi = 3.14159265358979323846;
        { // etapa 1: shelving de agudos (+4 dB)
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K = std::tan (pi * f0 / fs);
            const double Vh = std::pow (10.0, G / 20.0);
            const double Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            shelf = { (Vh + Vb * K / Q + K * K) / a0, 2.0 * (K * K - Vh) / a0,
                      (Vh - Vb * K / Q + K * K) / a0, 2.0 * (K * K - 1.0) / a0,
                      (1.0 - K / Q + K * K) / a0 };
        }
        { // etapa 2: pasa altos (RLB)
            const double f0 = 38.13547087602444, Q = 0.5003270373238773;
            const double K = std::tan (pi * f0 / fs);
            const double a0 = 1.0 + K / Q + K * K;
            highpass = { 1.0, -2.0, 1.0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
        }
    }

    // Dos biquads en cascada (forma directa I), cada uno con su propio estado.
    double filter (ChannelState& s, double x) const
    {
        const double y = shelf.b0 * x + shelf.b1 * s.x1 + shelf.b2 * s.x2 - shelf.a1 * s.y1 - shelf.a2 * s.y2;
        s.x2 = s.x1; s.x1 = x;

        const double z = highpass.b0 * y + highpass.b1 * s.y1 + highpass.b2 * s.y2 - highpass.a1 * s.z1 - highpass.a2 * s.z2;
        s.y2 = s.y1; s.y1 = y;
        s.z2 = s.z1; s.z1 = z;
        return z;
    }

    void finishBlock()
    {
        blocks[(size_t) blockWrite] = blockAcc / (double) blockLen;
        blockWrite = (blockWrite + 1) % (int) blocks.size();
        blockAcc = 0.0;
        blockCount = 0;
        ++blocksSeen;

        const double pM = meanOfLast (4);
        momentary = toLufs (pM);
        shortTerm = toLufs (meanOfLast (30));

        if (blocksSeen >= 4 && momentary > -70.0f) // compuerta absoluta
        {
            const int bin = std::clamp ((int) ((momentary + 70.0f) * 10.0f), 0, numBins - 1);
            ++histCount[(size_t) bin];
            histPower[(size_t) bin] += pM;
            updateIntegrated();
        }
    }

    double meanOfLast (int n) const
    {
        double s = 0.0;
        const int size = (int) blocks.size();
        for (int k = 1; k <= n; ++k)
            s += blocks[(size_t) ((blockWrite - k + size) % size)];
        return s / (double) n;
    }

    void updateIntegrated()
    {
        double sum = 0.0; long long count = 0;
        for (int b = 0; b < numBins; ++b) { sum += histPower[(size_t) b]; count += histCount[(size_t) b]; }
        if (count == 0) { integrated = silence; return; }

        const float relGate = toLufs (sum / (double) count) - 10.0f; // compuerta relativa
        const int firstBin = std::clamp ((int) std::ceil ((relGate + 70.0f) * 10.0f), 0, numBins);
        sum = 0.0; count = 0;
        for (int b = firstBin; b < numBins; ++b) { sum += histPower[(size_t) b]; count += histCount[(size_t) b]; }
        integrated = count > 0 ? toLufs (sum / (double) count) : silence;
    }

    static constexpr int numBins = 850; // -70 .. +15 LUFS en pasos de 0,1

    double fs = 48000.0;
    Biquad shelf {}, highpass {};
    std::vector<ChannelState> state;

    int blockLen = 4800, blockCount = 0;
    double blockAcc = 0.0;
    std::array<double, 30> blocks {};
    int blockWrite = 0;
    long long blocksSeen = 0;

    std::array<long long, numBins> histCount {};
    std::array<double, numBins> histPower {};

    float momentary = silence, shortTerm = silence, integrated = silence;
};
} // namespace cumbre
