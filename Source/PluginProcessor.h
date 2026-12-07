#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "dsp/Engine.h"
#include "dsp/Fifo.h"
#include "dsp/FrontEnd.h"
#include "dsp/LoudnessMeter.h"

// Cadena de señal:
//   Entrada -> In -> DC -> Tono -> Low-end / Bass enhance -> Mono bass -> Mid/Side
//   -> Maximizar (drive) -> [sobremuestreo 1x..16x: Sauce -> modo (clip/limitador/maximizador)]
//   -> Out -> Auto-trim -> Mix / Delta -> Mono -> Dither -> Salida
class CumbreAudioProcessor : public juce::AudioProcessor,
                             private juce::AsyncUpdater,
                             private juce::Timer
{
public:
    CumbreAudioProcessor();
    ~CumbreAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorParameter* getBypassParameter() const override;

    // Presets de fábrica
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

    // Objetivos de sonoridad por plataforma
    static const juce::StringArray& targetNames();
    float getTargetLufs() const;

    // Optimizar (aprende el nivel de entrada) e Igualar (ajusta Maximizar hasta llegar al objetivo)
    void startOptimize();
    void startMatch();
    bool isOptimizing() const { return optimizeActive; }
    bool isMatching() const { return matchActive; }
    juce::String getStatusText() const { return statusText; }

    // --- Datos para la interfaz (escritos por el hilo de audio) ---
    struct Meters
    {
        std::atomic<float> inL { -100.0f }, inR { -100.0f };
        std::atomic<float> outL { -100.0f }, outR { -100.0f };
        std::atomic<float> clipDb { 0.0f }, limDb { 0.0f }, lowEndDb { 0.0f };
        std::atomic<float> momentary { -100.0f }, shortTerm { -100.0f }, integrated { -100.0f };
        std::atomic<float> autoTrimDb { 0.0f };
    } meters;

    struct WavePoint { float in = 0, out = 0, grDb = 0; };
    cumbre::SpscFifo<WavePoint> waveFifo { 4096 };
    cumbre::SpscFifo<std::array<float, 2>> scopeFifo { 32768 };   // salida L/R
    cumbre::SpscFifo<std::array<float, 2>> spectrumFifo { 32768 }; // entrada (mono), salida (mono)

    std::atomic<bool> resetLoudnessRequested { false };
    std::atomic<double> currentSampleRate { 48000.0 };

    static constexpr double lookaheadMs = 1.5;
    static constexpr int chunkSize = 512;
    static constexpr int numOversamplingChoices = 5;

private:
    void processChunk (juce::AudioBuffer<float>& buffer, int start, int numSamples);
    int latencyForOversampling (int index) const;
    void handleAsyncUpdate() override;
    void timerCallback() override;
    void setParam (const juce::String& id, float realValue);
    float getParam (const juce::String& id) const;
    static void storeMax (std::atomic<float>& target, float value);

    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, numOversamplingChoices> oversamplers;
    std::array<cumbre::MaximizerEngine, numOversamplingChoices> engines;
    int activeOs = -1;
    int lookaheadBase = 64;

    cumbre::FrontEnd frontEnd;
    cumbre::Dither dither;
    cumbre::LoudnessMeter loudOut, loudRawIn, loudPostOut, loudLearn;

    juce::AudioBuffer<float> dryDelay;
    int dryWritePos = 0;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inGain { 1.0f }, outGain { 1.0f }, driveGain { 1.0f };
    juce::SmoothedValue<float> mixSmoothed { 1.0f };
    float trimGainDb = 0.0f;

    int waveCounter = 0, waveInterval = 240;
    WavePoint wavePending;

    std::atomic<bool> learnResetRequested { false };
    bool optimizeActive = false, matchActive = false;
    double taskStartMs = 0.0, lastMatchStepMs = 0.0;
    int matchSteps = 0;
    juce::String statusText;

    int currentPreset = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CumbreAudioProcessor)
};
