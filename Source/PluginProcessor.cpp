#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
float toDb (float gain) { return juce::Decibels::gainToDecibels (gain, -100.0f); }

struct Target { const char* name; float lufs; };
// Valores de referencia habituales (las plataformas pueden cambiarlos).
const Target targets[] = {
    { "Spotify", -14.0f }, { "Apple Music", -16.0f }, { "Amazon Music", -14.0f },
    { "YouTube", -14.0f }, { "Deezer", -15.0f },      { "Tidal", -14.0f },
    { "SoundCloud", -14.0f }, { "Bandcamp", -14.0f }, { "CD / Club", -9.0f } };

struct Preset { const char* name; std::vector<std::pair<juce::String, float>> values; };

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list {
        { "Por defecto", {} },
        { "Streaming transparente", { { "mode", 4 }, { "threshold", -4 }, { "character", 60 } } },
        { "Rock / Metal moderno", { { "mode", 8 }, { "threshold", -8 }, { "character", 35 }, { "lowEnd", 40 }, { "lowXover", 110 },
                                    { "tone", 15 }, { "sauce", 20 }, { "sauceType", 2 }, { "monoBass", 120 }, { "stereoEnhance", 20 } } },
        { "Pop brillante", { { "mode", 9 }, { "threshold", -6 }, { "character", 55 }, { "tone", 30 }, { "toneXover", 3000 },
                             { "sauce", 15 }, { "sauceType", 3 }, { "stereoEnhance", 25 } } },
        { "Hip-hop / Trap graves", { { "mode", 2 }, { "threshold", -7 }, { "character", 40 }, { "lowEnd", 50 }, { "lowXover", 90 },
                                     { "bassEnhance", 40 }, { "monoBass", 150 } } },
        { "EDM fuerte", { { "mode", 11 }, { "threshold", -10 }, { "character", 30 }, { "sauce", 30 }, { "sauceType", 0 },
                          { "monoBass", 140 }, { "stereoEnhance", 30 } } },
        { "Acústico suave", { { "mode", 6 }, { "threshold", -3 }, { "character", 80 }, { "sauce", 10 }, { "sauceType", 1 }, { "tone", -10 } } },
        { "Clipper de batería", { { "mode", 1 }, { "threshold", -5 }, { "character", 10 } } },
        { "Multibanda equilibrado", { { "mode", 7 }, { "threshold", -6 }, { "character", 50 }, { "lowXover", 150 } } },
    };
    return list;
}
} // namespace

//==============================================================================
CumbreAudioProcessor::CumbreAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Entrada", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Salida", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
    startTimerHz (10);
}

CumbreAudioProcessor::~CumbreAudioProcessor()
{
    stopTimer();
    cancelPendingUpdate();
}

juce::AudioProcessorValueTreeState::ParameterLayout CumbreAudioProcessor::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto db = [] (int decimals)
    {
        return AudioParameterFloatAttributes().withLabel ("dB")
            .withStringFromValueFunction ([decimals] (float v, int) { return String (v, decimals) + " dB"; });
    };
    auto pct = AudioParameterFloatAttributes().withLabel ("%")
        .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; });
    auto hz = AudioParameterFloatAttributes().withLabel ("Hz")
        .withStringFromValueFunction ([] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (roundToInt (v)) + " Hz"; });
    auto monoHz = AudioParameterFloatAttributes().withLabel ("Hz")
        .withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? String ("Off") : String (roundToInt (v)) + " Hz"; });
    auto bipolar = [] (const char* left, const char* right)
    {
        return AudioParameterFloatAttributes().withStringFromValueFunction ([left, right] (float v, int)
        {
            if (std::abs (v) < 0.5f) return String ("0");
            return String (roundToInt (std::abs (v))) + " " + (v < 0 ? left : right);
        });
    };

    auto addF = [&layout] (const char* id, const char* name, NormalisableRange<float> r, float def, AudioParameterFloatAttributes a)
    { layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, a)); };
    auto addB = [&layout] (const char* id, const char* name, bool def)
    { layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto addC = [&layout] (const char* id, const char* name, StringArray choices, int def)
    { layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, choices, def)); };

    StringArray modes;
    for (int m = 0; m < (int) cumbre::Mode::count; ++m) modes.add (String::fromUTF8 (cumbre::modeName (m)));

    // Maximizador
    addC ("mode", "Modo", modes, 0);
    addF ("threshold", "Maximizar", { -30.0f, 0.0f, 0.1f }, 0.0f, db (1));
    addF ("ceiling", "Techo", { -12.0f, 0.0f, 0.1f }, -1.0f, db (1));
    addF ("character", "Caracter", { 0.0f, 100.0f, 1.0f }, 50.0f, AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
          { return v < 33 ? String ("Duro ") + String (roundToInt (v)) : v > 66 ? String ("Suave ") + String (roundToInt (v)) : String ("Medio ") + String (roundToInt (v)); }));
    addB ("autoTrim", "Auto Trim", false);

    // Entrada / salida
    addF ("inGain", "In", { -32.0f, 32.0f, 0.1f }, 0.0f, db (1));
    addF ("outGain", "Out", { -32.0f, 32.0f, 0.1f }, 0.0f, db (1));
    addB ("linkOut", "Link Out", false);
    addF ("mix", "Mix", { 0.0f, 100.0f, 1.0f }, 100.0f, pct);
    addB ("delta", "Delta", false);

    // Graves / tono / sauce
    addF ("lowEnd", "Low-End", { 0.0f, 100.0f, 1.0f }, 0.0f, pct);
    addF ("lowXover", "Low-End Xover", { 40.0f, 400.0f, 1.0f, 0.5f }, 120.0f, hz);
    addF ("tone", "Tono", { -100.0f, 100.0f, 1.0f }, 0.0f, bipolar ("oscuro", "brillante"));
    addF ("toneXover", "Tono Xover", { 500.0f, 8000.0f, 1.0f, 0.4f }, 2000.0f, hz);
    addF ("sauce", "Sauce", { 0.0f, 100.0f, 1.0f }, 0.0f, pct);
    addC ("sauceType", "Tipo de Sauce", { "Inflar", "Tubo", "Cinta", "Excitador" }, 0);
    addF ("monoBass", "Mono Bass", { 20.0f, 300.0f, 1.0f, 0.6f }, 20.0f, monoHz);
    addF ("bassEnhance", "Bass Enhance", { 0.0f, 100.0f, 1.0f }, 0.0f, pct);

    // Estéreo
    addF ("balance", "Balance M/S", { -100.0f, 100.0f, 1.0f }, 0.0f, bipolar ("mid", "side"));
    addF ("stereoEnhance", "Stereo Enhance", { 0.0f, 100.0f, 1.0f }, 0.0f, pct);

    // Globales
    addC ("oversampling", "Oversampling", { "1x", "2x", "4x", "8x", "16x" }, 1);
    addB ("dcFilter", "DC Filter", false);
    addC ("dither", "Dither", { "Off", "8 bits", "12 bits", "16 bits", "20 bits", "24 bits" }, 0);
    addB ("monoOut", "Salida Mono", false);
    addB ("bypass", "Bypass", false);

    StringArray tnames;
    for (auto& t : targets) tnames.add (t.name);
    addC ("target", "Objetivo", tnames, 0);

    return layout;
}

const juce::StringArray& CumbreAudioProcessor::targetNames()
{
    static juce::StringArray names = []
    {
        juce::StringArray s;
        for (auto& t : targets) s.add (juce::String (t.name) + "  " + juce::String (t.lufs, 0) + " LUFS");
        return s;
    }();
    return names;
}

float CumbreAudioProcessor::getTargetLufs() const
{
    const int i = juce::jlimit (0, (int) std::size (targets) - 1, (int) getParam ("target"));
    return targets[i].lufs;
}

juce::AudioProcessorParameter* CumbreAudioProcessor::getBypassParameter() const
{
    return apvts.getParameter ("bypass");
}

float CumbreAudioProcessor::getParam (const juce::String& id) const
{
    return apvts.getRawParameterValue (id)->load();
}

void CumbreAudioProcessor::setParam (const juce::String& id, float realValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
        p->endChangeGesture();
    }
}

//==============================================================================
int CumbreAudioProcessor::getNumPrograms() { return (int) presets().size(); }

const juce::String CumbreAudioProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, (int) presets().size()) ? juce::String::fromUTF8 (presets()[(size_t) index].name) : juce::String();
}

void CumbreAudioProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size()))
        return;
    currentPreset = index;

    // primero todo a sus valores por defecto (salvo objetivo y opciones globales)
    static const juce::StringArray keep { "target", "oversampling", "dither", "dcFilter", "bypass", "monoOut", "ceiling" };
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! keep.contains (rp->getParameterID()))
            {
                rp->beginChangeGesture();
                rp->setValueNotifyingHost (rp->getDefaultValue());
                rp->endChangeGesture();
            }

    for (auto& [id, value] : presets()[(size_t) index].values)
        setParam (id, value);
}

//==============================================================================
bool CumbreAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

int CumbreAudioProcessor::latencyForOversampling (int index) const
{
    const auto& os = oversamplers[(size_t) index];
    return (os != nullptr ? (int) std::lround (os->getLatencyInSamples()) : 0) + 2 * lookaheadBase;  // etapa OS + limitador final
}

void CumbreAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    const int numCh = juce::jlimit (1, 2, getTotalNumOutputChannels());
    lookaheadBase = juce::jmax (1, (int) std::lround (sampleRate * lookaheadMs * 0.001));

    int maxLatency = 0;
    for (int i = 0; i < numOversamplingChoices; ++i)
    {
        oversamplers[(size_t) i] = std::make_unique<juce::dsp::Oversampling<float>> (
            (size_t) numCh, (size_t) i, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
        oversamplers[(size_t) i]->initProcessing ((size_t) chunkSize);
        const int factor = 1 << i;
        engines[(size_t) i].prepare (sampleRate * factor, numCh, chunkSize * factor, factor, lookaheadBase);
        maxLatency = juce::jmax (maxLatency, latencyForOversampling (i));
    }

    frontEnd.prepare (sampleRate);
    for (auto* m : { &loudOut, &loudRawIn, &loudPostOut, &loudLearn })
        m->prepare (sampleRate, numCh);

    dryDelay.setSize (numCh, maxLatency + chunkSize + 1);
    dryDelay.clear();
    dryWritePos = 0;

    for (auto* s : { &inGain, &outGain, &driveGain })
        s->reset (sampleRate, 0.05);
    inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (getParam ("inGain")));
    outGain.setCurrentAndTargetValue (1.0f);
    driveGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (-getParam ("threshold")));
    mixSmoothed.reset (sampleRate, 0.05);
    mixSmoothed.setCurrentAndTargetValue (getParam ("mix") * 0.01f);
    trimGainDb = 0.0f;

    waveInterval = juce::jmax (1, (int) (sampleRate / 200.0));
    activeOs = juce::jlimit (0, numOversamplingChoices - 1, (int) getParam ("oversampling"));
    setLatencySamples (latencyForOversampling (activeOs));
}

void CumbreAudioProcessor::handleAsyncUpdate()
{
    if (activeOs >= 0)
        setLatencySamples (latencyForOversampling (activeOs));
}

void CumbreAudioProcessor::storeMax (std::atomic<float>& target, float value)
{
    float prev = target.load();
    while (value > prev && ! target.compare_exchange_weak (prev, value)) {}
}

//==============================================================================
void CumbreAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, numSamples);

    if (resetLoudnessRequested.exchange (false)) loudOut.reset();
    if (learnResetRequested.exchange (false)) loudLearn.reset();

    const int os = juce::jlimit (0, numOversamplingChoices - 1, (int) getParam ("oversampling"));
    if (os != activeOs)
    {
        activeOs = os;
        oversamplers[(size_t) os]->reset();
        engines[(size_t) os].reset();
        triggerAsyncUpdate();
    }

    for (int start = 0; start < numSamples; start += chunkSize)
        processChunk (buffer, start, juce::jmin (chunkSize, numSamples - start));

    meters.momentary = loudOut.getMomentary();
    meters.shortTerm = loudOut.getShortTerm();
    meters.integrated = loudOut.getIntegrated();
    meters.autoTrimDb = trimGainDb;
}

void CumbreAudioProcessor::processChunk (juce::AudioBuffer<float>& buffer, int start, int n)
{
    const int numCh = juce::jmin (buffer.getNumChannels(), getTotalNumOutputChannels(), 2);
    if (numCh == 0 || n <= 0) return;

    float* ch[2] = { buffer.getWritePointer (0, start), buffer.getWritePointer (numCh > 1 ? 1 : 0, start) };
    const float* cch[2] = { ch[0], ch[1] };

    // --- medición de la entrada cruda (para Optimizar y Auto-trim) ---
    loudRawIn.process (cch, numCh, n);
    loudLearn.process (cch, numCh, n);

    // --- línea de retardo de la señal seca (para Mix, Delta y Bypass) ---
    const int latency = latencyForOversampling (activeOs);
    const int dlen = dryDelay.getNumSamples();
    float dry[2][chunkSize];
    for (int c = 0; c < numCh; ++c)
    {
        float* d = dryDelay.getWritePointer (c);
        for (int i = 0; i < n; ++i)
        {
            const int w = (dryWritePos + i) % dlen;
            d[w] = ch[c][i];
            dry[c][i] = d[(w - latency + dlen) % dlen];
        }
    }
    dryWritePos = (dryWritePos + n) % dlen;

    if (getParam ("bypass") > 0.5f)
    {
        for (int c = 0; c < numCh; ++c)
            std::copy (dry[c], dry[c] + n, ch[c]);
        storeMax (meters.inL, toDb (buffer.getMagnitude (0, start, n)));
        storeMax (meters.inR, toDb (buffer.getMagnitude (numCh - 1, start, n)));
        storeMax (meters.outL, toDb (buffer.getMagnitude (0, start, n)));
        storeMax (meters.outR, toDb (buffer.getMagnitude (numCh - 1, start, n)));
        loudOut.process (cch, numCh, n);
        return;
    }

    // --- In ---
    const float inDb = getParam ("inGain");
    inGain.setTargetValue (juce::Decibels::decibelsToGain (inDb));
    float inPeak = 0.0f;
    float gainsIn[chunkSize];
    for (int i = 0; i < n; ++i)
    {
        gainsIn[i] = inGain.getNextValue();
        for (int c = 0; c < numCh; ++c)
        {
            ch[c][i] *= gainsIn[i];
            dry[c][i] *= gainsIn[i];
            inPeak = juce::jmax (inPeak, std::abs (ch[c][i]));
        }
    }
    storeMax (meters.inL, toDb (buffer.getMagnitude (0, start, n)));
    storeMax (meters.inR, toDb (buffer.getMagnitude (numCh - 1, start, n)));

    // --- etapa previa ---
    cumbre::FrontEndSettings fs;
    fs.dcFilter = getParam ("dcFilter") > 0.5f;
    fs.tone = getParam ("tone") * 0.01f;
    fs.toneXoverHz = getParam ("toneXover");
    fs.lowEnd = getParam ("lowEnd") * 0.01f;
    fs.lowXoverHz = getParam ("lowXover");
    fs.bassEnhance = getParam ("bassEnhance") * 0.01f;
    fs.monoBassHz = getParam ("monoBass");
    fs.balance = getParam ("balance") * 0.01f;
    fs.stereoEnhance = getParam ("stereoEnhance") * 0.01f;
    frontEnd.process (ch[0], numCh > 1 ? ch[1] : nullptr, n, fs);

    // --- Maximizar (drive hacia el techo) ---
    driveGain.setTargetValue (juce::Decibels::decibelsToGain (-getParam ("threshold")));
    for (int i = 0; i < n; ++i)
    {
        const float g = driveGain.getNextValue();
        for (int c = 0; c < numCh; ++c) ch[c][i] *= g;
    }

    // --- motor sobremuestreado ---
    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numCh, (size_t) start, (size_t) n);
    auto& osr = *oversamplers[(size_t) activeOs];
    auto up = osr.processSamplesUp (block);
    float* upCh[2] = { up.getChannelPointer (0), up.getChannelPointer (numCh > 1 ? 1 : 0) };

    cumbre::EngineSettings es;
    es.mode = (cumbre::Mode) juce::jlimit (0, (int) cumbre::Mode::count - 1, (int) getParam ("mode"));
    es.ceilingDb = getParam ("ceiling");
    es.character = getParam ("character") * 0.01f;
    es.sauceAmount = getParam ("sauce") * 0.01f;
    es.sauceType = (cumbre::SauceType) juce::jlimit (0, 3, (int) getParam ("sauceType"));
    es.lowSplitHz = getParam ("lowXover");
    auto& engine = engines[(size_t) activeOs];
    engine.process (upCh, (int) up.getNumSamples(), es);
    osr.processSamplesDown (block);
    engine.processFinal (ch, n, es);

    const float clipDb = engine.takeClipDb();
    const float limDb = engine.takeLimiterDb();
    storeMax (meters.clipDb, clipDb);
    storeMax (meters.limDb, limDb);
    storeMax (meters.lowEndDb, frontEnd.takeLowEndReductionDb());

    // --- Out (+ link) ---
    float outDb = getParam ("outGain");
    if (getParam ("linkOut") > 0.5f) outDb -= inDb;
    outGain.setTargetValue (juce::Decibels::decibelsToGain (outDb));
    for (int i = 0; i < n; ++i)
    {
        const float g = outGain.getNextValue();
        for (int c = 0; c < numCh; ++c) ch[c][i] *= g;
    }

    // --- Auto-trim: iguala la sonoridad de salida con la de entrada (para comparar sin engañarse) ---
    loudPostOut.process (cch, numCh, n);
    const bool autoTrim = getParam ("autoTrim") > 0.5f;
    {
        float targetTrim = 0.0f;
        const float a = loudRawIn.getShortTerm(), b = loudPostOut.getShortTerm();
        if (autoTrim && a > -70.0f && b > -70.0f)
            targetTrim = juce::jlimit (-32.0f, 12.0f, a - b + trimGainDb);
        const float coef = 1.0f - std::exp (-(float) n / (float) (currentSampleRate.load() * 0.5));
        const float prevTrim = trimGainDb;
        trimGainDb += ((autoTrim ? targetTrim : 0.0f) - trimGainDb) * coef;
        if (std::abs (trimGainDb) > 0.001f || std::abs (prevTrim) > 0.001f)
        {
            const float g0 = juce::Decibels::decibelsToGain (prevTrim), g1 = juce::Decibels::decibelsToGain (trimGainDb);
            for (int i = 0; i < n; ++i)
            {
                const float g = g0 + (g1 - g0) * (float) i / (float) n;
                for (int c = 0; c < numCh; ++c) ch[c][i] *= g;
            }
        }
    }

    // --- Mix / Delta ---
    mixSmoothed.setTargetValue (getParam ("mix") * 0.01f);
    const bool delta = getParam ("delta") > 0.5f;
    for (int i = 0; i < n; ++i)
    {
        const float m = mixSmoothed.getNextValue();
        for (int c = 0; c < numCh; ++c)
        {
            const float wet = ch[c][i];
            ch[c][i] = delta ? (wet - dry[c][i]) * m : wet * m + dry[c][i] * (1.0f - m);
        }
    }

    // --- Mono / Dither ---
    if (numCh == 2 && getParam ("monoOut") > 0.5f)
        for (int i = 0; i < n; ++i)
            ch[0][i] = ch[1][i] = 0.5f * (ch[0][i] + ch[1][i]);

    static const int ditherBits[] = { 0, 8, 12, 16, 20, 24 };
    const int bits = ditherBits[juce::jlimit (0, 5, (int) getParam ("dither"))];
    if (bits > 0)
        for (int c = 0; c < numCh; ++c)
            for (int i = 0; i < n; ++i)
                ch[c][i] = dither.process (ch[c][i], bits);

    // --- medidores de salida y datos para los visualizadores ---
    storeMax (meters.outL, toDb (buffer.getMagnitude (0, start, n)));
    storeMax (meters.outR, toDb (buffer.getMagnitude (numCh - 1, start, n)));
    loudOut.process (cch, numCh, n);

    const float chunkGr = clipDb + limDb;
    for (int i = 0; i < n; ++i)
    {
        const float l = ch[0][i], r = ch[numCh - 1][i];
        scopeFifo.push ({ l, r });
        const float dIn = 0.5f * (dry[0][i] + dry[numCh - 1][i]);
        spectrumFifo.push ({ dIn, 0.5f * (l + r) });

        wavePending.in = juce::jmax (wavePending.in, juce::jmax (std::abs (dry[0][i]), std::abs (dry[numCh - 1][i])));
        wavePending.out = juce::jmax (wavePending.out, juce::jmax (std::abs (l), std::abs (r)));
        wavePending.grDb = juce::jmax (wavePending.grDb, chunkGr);
        if (++waveCounter >= waveInterval)
        {
            waveFifo.push (wavePending);
            wavePending = {};
            waveCounter = 0;
        }
    }
    juce::ignoreUnused (inPeak);
}

//==============================================================================
void CumbreAudioProcessor::startOptimize()
{
    matchActive = false;
    learnResetRequested = true;
    optimizeActive = true;
    taskStartMs = juce::Time::getMillisecondCounterHiRes();
    statusText = juce::String::fromUTF8 ("Optimizar: escuchando la entrada (5 s)... dale play a la parte más fuerte.");
}

void CumbreAudioProcessor::startMatch()
{
    optimizeActive = false;
    matchActive = true;
    matchSteps = 0;
    taskStartMs = lastMatchStepMs = juce::Time::getMillisecondCounterHiRes();
    statusText = juce::String::fromUTF8 ("Igualar: ajustando Maximizar hacia el objetivo...");
}

void CumbreAudioProcessor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();

    if (optimizeActive && now - taskStartMs > 5000.0)
    {
        optimizeActive = false;
        const float measured = loudLearn.getIntegrated();
        if (measured <= -70.0f)
        {
            statusText = juce::String::fromUTF8 ("Optimizar: no llegó audio. Dale play y probá de nuevo.");
        }
        else
        {
            // deja la mezcla entrando a -18 LUFS: buen nivel para que Maximizar empuje desde ahí
            const float newIn = juce::jlimit (-32.0f, 32.0f, -18.0f - measured);
            setParam ("inGain", newIn);
            statusText = juce::String::fromUTF8 ("Optimizar: entrada medida ") + juce::String (measured, 1)
                         + " LUFS -> In = " + juce::String (newIn, 1) + " dB";
        }
    }

    if (matchActive && now - lastMatchStepMs > 3500.0)
    {
        lastMatchStepMs = now;
        const float current = meters.shortTerm.load();
        const float target = getTargetLufs();
        if (current <= -70.0f)
        {
            statusText = juce::String::fromUTF8 ("Igualar: esperando audio... dale play.");
            if (now - taskStartMs > 30000.0) { matchActive = false; statusText = "Igualar: cancelado (sin audio)."; }
            return;
        }
        const float diff = target - current;
        const float thr = getParam ("threshold");
        if (std::abs (diff) < 0.3f || ++matchSteps > 10 || (diff > 0 && thr <= -29.9f) || (diff < 0 && thr >= -0.05f))
        {
            matchActive = false;
            statusText = juce::String::fromUTF8 ("Igualar: listo. Actual ") + juce::String (current, 1) + " LUFS (objetivo "
                         + juce::String (target, 1) + ")";
            return;
        }
        setParam ("threshold", juce::jlimit (-30.0f, 0.0f, thr - juce::jlimit (-4.0f, 4.0f, diff * 0.9f)));
        statusText = juce::String::fromUTF8 ("Igualar: paso ") + juce::String (matchSteps) + " - actual "
                     + juce::String (current, 1) + " LUFS, objetivo " + juce::String (target, 1);
    }
}

//==============================================================================
void CumbreAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void CumbreAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentPreset = tree.getProperty ("preset", 0);
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* CumbreAudioProcessor::createEditor()
{
    return new CumbreAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CumbreAudioProcessor();
}
