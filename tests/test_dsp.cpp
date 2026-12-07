// Pruebas del DSP (sin JUCE). Compilar:  g++ -std=c++17 -O2 -ISource tests/test_dsp.cpp -o test_dsp
#include "dsp/Engine.h"
#include "dsp/FrontEnd.h"
#include "dsp/LoudnessMeter.h"
#include <cstdio>
#include <vector>

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf ("FALLA: "); } else std::printf ("ok:    "); std::printf (__VA_ARGS__); std::printf ("\n"); } while (0)

static float db (float g) { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }

static void makeTestSignal (std::vector<float>& L, std::vector<float>& R, double fs, float gain)
{
    unsigned rng = 1;
    for (size_t i = 0; i < L.size(); ++i)
    {
        rng = rng * 1664525u + 1013904223u;
        const float noise = ((rng >> 9) / 8388608.0f - 0.5f) * 0.4f;
        const float burst = (i / 4000) % 3 == 0 ? 3.5f : 0.3f;
        L[i] = gain * (burst * (float) std::sin (2 * cumbre::kPi * 55 * i / fs) + noise);
        R[i] = gain * (burst * (float) std::sin (2 * cumbre::kPi * 170 * i / fs) - noise);
    }
}

int main()
{
    const double pi = cumbre::kPi;

    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        // --- Limitador ---
        cumbre::LookaheadLimiter lim;
        lim.prepare (fs, 2, 3.0);
        lim.setCeilingDb (-1.0f);
        lim.setReleaseMs (50.0f);
        const float ceil = std::pow (10.0f, -1.0f / 20.0f);
        const int n = (int) fs * 2;
        std::vector<float> L (n), R (n);
        for (bool autoRel : { false, true })
        {
            makeTestSignal (L, R, fs, 1.0f);
            lim.reset();
            lim.setAutoRelease (autoRel);
            float* ch[2] = { L.data(), R.data() };
            for (int off = 0; off < n; off += 512)
            {
                float* p[2] = { ch[0] + off, ch[1] + off };
                lim.process (p, 2, std::min (512, n - off), true);
            }
            float peak = 0;
            for (int i = 0; i < n; ++i) peak = std::max ({ peak, std::abs (L[i]), std::abs (R[i]) });
            CHECK (peak <= ceil + 1e-6f, "fs=%g limitador (auto=%d): pico %.3f dB (techo -1)", fs, (int) autoRel, db (peak));
        }

        // --- Los 12 modos del motor: nunca superan el techo ---
        for (int factor : { 1, 4 })
        {
            float worst = -100.0f;
            for (int m = 0; m < (int) cumbre::Mode::count; ++m)
            {
                cumbre::MaximizerEngine eng;
                const int k = (int) std::lround (fs * 0.0015);
                eng.prepare (fs * factor, 2, 512, factor, k);
                cumbre::EngineSettings s;
                s.mode = (cumbre::Mode) m;
                s.ceilingDb = -1.0f;
                s.sauceAmount = 0.5f;
                s.sauceType = (cumbre::SauceType) (m % 4);
                makeTestSignal (L, R, fs * factor, 2.0f);
                for (int off = 0; off < n; off += 512)
                {
                    float* p[2] = { L.data() + off, R.data() + off };
                    eng.process (p, std::min (512, n - off), s);
                }
                // bajado de frecuencia simple (diezmado) y limitador final a la frecuencia base
                const int nb = n / factor;
                std::vector<float> dl (nb), dr (nb);
                for (int i = 0; i < nb; ++i) { dl[i] = L[i * factor]; dr[i] = R[i * factor]; }
                for (int off = 0; off < nb; off += 512)
                {
                    float* p[2] = { dl.data() + off, dr.data() + off };
                    eng.processFinal (p, std::min (512, nb - off), s);
                }
                float peak = 0;
                for (int i = 0; i < nb; ++i) peak = std::max ({ peak, std::abs (dl[i]), std::abs (dr[i]) });
                worst = std::max (worst, db (peak));
                if (db (peak) > -1.0f + 1e-4f) CHECK (false, "modo %s pasó el techo: %.3f dB", cumbre::modeName (m), db (peak));
                if (! std::isfinite (peak)) CHECK (false, "modo %s produjo NaN", cumbre::modeName (m));
            }
            CHECK (worst <= -1.0f + 1e-4f, "fs=%g x%d: los 12 modos respetan el techo (peor %.3f dB)", fs, factor, worst);
        }

        // --- Latencia del motor constante entre modos ---
        {
            const int factor = 2, k = (int) std::lround (fs * 0.0015);
            int found[2] = { -1, -1 };
            for (int which = 0; which < 2; ++which)
            {
                cumbre::MaximizerEngine eng;
                eng.prepare (fs * factor, 1, 4096, factor, k);
                cumbre::EngineSettings s;
                s.mode = which == 0 ? cumbre::Mode::LimTransparent : cumbre::Mode::MaxMultiStage;
                std::vector<float> x (4096, 0.0f);
                x[10] = 0.1f;
                float* p[2] = { x.data(), x.data() };
                eng.process (p, 4096, s);
                eng.processFinal (p, 4096, s);
                for (int i = 0; i < 4096; ++i) if (std::abs (x[i]) > 0.05f) { found[which] = i - 10; break; }
            }
            CHECK (found[0] == found[1] && found[0] == factor * k + k, "fs=%g latencia del motor igual en todos los modos (%d muestras)", fs, found[0]);
        }

        // --- Front end: con todo en cero es transparente (salvo DC) ---
        {
            cumbre::FrontEnd fe;
            fe.prepare (fs);
            cumbre::FrontEndSettings s;
            s.dcFilter = false;
            std::vector<float> a (4096), b (4096);
            for (int i = 0; i < 4096; ++i) { a[i] = (float) std::sin (i * 0.05); b[i] = (float) std::cos (i * 0.03); }
            auto a0 = a, b0 = b;
            fe.process (a.data(), b.data(), 4096, s);
            float err = 0;
            for (int i = 0; i < 4096; ++i) err = std::max ({ err, std::abs (a[i] - a0[i]), std::abs (b[i] - b0[i]) });
            CHECK (err < 1e-6f, "fs=%g front end neutro = transparente", fs);

            // mono bass: graves en contrafase deben desaparecer
            s.monoBassHz = 200.0f;
            cumbre::FrontEnd fe2; fe2.prepare (fs);
            const int len = (int) fs;
            std::vector<float> l (len), r (len);
            for (int i = 0; i < len; ++i) { l[i] = (float) std::sin (2 * pi * 40 * i / fs); r[i] = -l[i]; }
            fe2.process (l.data(), r.data(), len, s);
            float tail = 0;
            for (int i = len / 2; i < len; ++i) tail = std::max (tail, std::abs (l[i]));
            CHECK (tail < 0.05f, "fs=%g mono bass deja en mono los 40 Hz (resto %.3f)", fs, tail);
        }

        // --- LUFS: seno 1 kHz estéreo a -23 dBFS = -23 LUFS (EBU Tech 3341, caso 1) ---
        cumbre::LoudnessMeter m;
        m.prepare (fs, 2);
        const int len = (int) fs * 20;
        std::vector<float> s (len);
        const float a = std::pow (10.0f, -23.0f / 20.0f);
        for (int i = 0; i < len; ++i) s[i] = a * (float) std::sin (2 * pi * 1000 * i / fs);
        const float* sp[2] = { s.data(), s.data() };
        m.process (sp, 2, len);
        CHECK (std::abs (m.getIntegrated() + 23.0f) < 0.1f, "fs=%g LUFS integrado %.2f (esperado -23)", fs, m.getIntegrated());
        CHECK (std::abs (m.getShortTerm() + 23.0f) < 0.1f, "fs=%g LUFS corto plazo %.2f (esperado -23)", fs, m.getShortTerm());
    }

    // --- Dither ---
    cumbre::Dither d;
    const float q = d.process (0.3f, 16);
    CHECK (std::abs (q - 0.3f) < 2.0f / 32768.0f, "dither 16 bits cuantiza con error < 2 LSB");

    std::printf (failures == 0 ? "\nTODO OK\n" : "\n%d FALLAS\n", failures);
    return failures == 0 ? 0 : 1;
}
