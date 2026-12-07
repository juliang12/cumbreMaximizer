#pragma once
// Clippers y saturaciones (sin dependencias de JUCE). Se usan sobremuestreados.

#include <algorithm>
#include <cmath>

namespace cumbre
{
/** Clip con rodilla: lineal hasta knee*umbral y luego curva tanh que nunca pasa el umbral.
    knee = 1 -> clip duro; knee = 0.3 -> muy suave. */
inline float kneeClip (float x, float threshold, float knee)
{
    const float u = std::abs (x) / threshold;
    if (u <= knee) return x;
    if (knee >= 0.999f) return std::copysign (threshold, x);
    const float shaped = knee + (1.0f - knee) * std::tanh ((u - knee) / (1.0f - knee));
    return std::copysign (shaped * threshold, x);
}

/** Clip "analógico": asimétrico (el semiciclo positivo es más suave -> armónicos pares). */
inline float analogClip (float x, float threshold, float knee)
{
    return x >= 0.0f ? kneeClip (x, threshold, knee * 0.6f)
                     : kneeClip (x, threshold * 0.97f, std::min (0.95f, knee * 1.3f + 0.1f));
}

enum class SauceType { Inflate = 0, Tube = 1, Tape = 2, Exciter = 3 };

/** Saturación de color. amount 0..1. El "Excitador" se aplica aparte sobre la banda de agudos. */
inline float sauce (float x, SauceType type, float amount)
{
    if (amount <= 0.0f) return x;
    switch (type)
    {
        case SauceType::Inflate:
        {
            // levanta los niveles medios (más densidad) sin tocar el pico: curva polinómica
            const float a = std::min (std::abs (x), 1.0f);
            const float shaped = a + amount * 0.6f * a * (1.0f - a) * (1.0f + 0.5f * (1.0f - a));
            return std::copysign (shaped, x) + (std::abs (x) > 1.0f ? x - std::copysign (1.0f, x) : 0.0f);
        }
        case SauceType::Tube:
        {
            const float k = 1.0f + 4.0f * amount, b = 0.25f * amount;
            const float norm = k * (1.0f - std::tanh (k * b) * std::tanh (k * b));
            const float y = (std::tanh (k * (x + b)) - std::tanh (k * b)) / norm;
            return x + amount * (y - x);
        }
        case SauceType::Tape:
        {
            const float k = 1.0f + 3.0f * amount;
            const float y = std::tanh (k * x) / k;
            return x + amount * (y * (1.0f + 0.5f * amount) - x);
        }
        case SauceType::Exciter:
        default:
            return x;
    }
}
} // namespace cumbre
