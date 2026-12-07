#pragma once
// Filtros básicos (sin dependencias de JUCE): biquads RBJ, crossover Linkwitz-Riley de 4º orden
// y filtro de DC.

#include <cmath>

namespace cumbre
{
constexpr double kPi = 3.14159265358979323846;

/** Biquad en forma directa II transpuesta, con estado para hasta 2 canales. */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double s1[2] {}, s2[2] {};

    void reset() { s1[0] = s1[1] = s2[0] = s2[1] = 0.0; }

    float process (float xIn, int ch)
    {
        const double x = xIn;
        const double y = b0 * x + s1[ch];
        s1[ch] = b1 * x - a1 * y + s2[ch];
        s2[ch] = b2 * x - a2 * y;
        return (float) y;
    }

    void set (double nb0, double nb1, double nb2, double a0, double na1, double na2)
    {
        b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0;
    }

    void setLowPass (double fs, double f, double q = 0.7071067811865476)
    {
        const double w = 2.0 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }

    void setHighPass (double fs, double f, double q = 0.7071067811865476)
    {
        const double w = 2.0 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }

    void setLowShelf (double fs, double f, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * kPi * f / fs;
        const double c = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt (2.0), sq = 2.0 * std::sqrt (A) * al;
        set (A * ((A + 1) - (A - 1) * c + sq), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sq),
             (A + 1) + (A - 1) * c + sq, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sq);
    }

    void setHighShelf (double fs, double f, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * kPi * f / fs;
        const double c = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt (2.0), sq = 2.0 * std::sqrt (A) * al;
        set (A * ((A + 1) + (A - 1) * c + sq), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sq),
             (A + 1) - (A - 1) * c + sq, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sq);
    }
};

/** Crossover Linkwitz-Riley 24 dB/oct: graves + agudos suman plano (sólo cambia la fase). */
struct CrossoverLR4
{
    Biquad lp1, lp2, hp1, hp2;
    double freq = -1.0;

    void setFrequency (double fs, double f)
    {
        if (std::abs (f - freq) < 1.0e-3) return;
        freq = f;
        lp1.setLowPass (fs, f); lp2.setLowPass (fs, f);
        hp1.setHighPass (fs, f); hp2.setHighPass (fs, f);
    }

    void reset() { lp1.reset(); lp2.reset(); hp1.reset(); hp2.reset(); freq = -1.0; }

    void split (float x, int ch, float& low, float& high)
    {
        low = lp2.process (lp1.process (x, ch), ch);
        high = hp2.process (hp1.process (x, ch), ch);
    }

    /** Pasa la señal por el mismo cambio de fase que produce el crossover (para alinear bandas). */
    float allpass (float x, int ch)
    {
        float l, h;
        split (x, ch, l, h);
        return l + h;
    }
};

/** Filtro de DC (pasa altos de 1er orden). */
struct DcBlocker
{
    double r = 0.9995, x1[2] {}, y1[2] {};
    void prepare (double fs, double cutoff = 5.0) { r = std::exp (-2.0 * kPi * cutoff / fs); reset(); }
    void reset() { x1[0] = x1[1] = y1[0] = y1[1] = 0.0; }
    float process (float x, int ch)
    {
        const double y = (double) x - x1[ch] + r * y1[ch];
        x1[ch] = x; y1[ch] = y;
        return (float) y;
    }
};
} // namespace cumbre
