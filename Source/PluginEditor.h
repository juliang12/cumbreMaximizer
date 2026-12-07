#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"

namespace cumbre
{
namespace colours
{
const juce::Colour background { 0xff121519 };
const juce::Colour panel      { 0xff1b2027 };
const juce::Colour panelLight { 0xff252b34 };
const juce::Colour outline    { 0xff2f3743 };
const juce::Colour text       { 0xffdfe6ee };
const juce::Colour dimText    { 0xff7d8796 };
const juce::Colour accent     { 0xff35d0a0 }; // verde agua
const juce::Colour accent2    { 0xff4aa8ff }; // azul
const juce::Colour warm       { 0xfff0a33a };
const juce::Colour hot        { 0xffe5484d };
} // namespace colours

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (13.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::FontOptions (12.0f, juce::Font::bold); }
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

/** Perilla con título arriba, valor abajo y etiquetas de los extremos. */
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& title,
          const juce::String& minText, const juce::String& maxText, bool bipolar = false, bool big = false);
    void resized() override;
    void paint (juce::Graphics&) override;
    juce::Slider slider;

private:
    juce::String title, minText, maxText;
    bool big;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

/** Deslizador horizontal chico (para los crossovers). */
class MiniSlider : public juce::Component
{
public:
    MiniSlider (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& title);
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    juce::String title;
    juce::Slider slider;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

/** Medidor vertical de dos barras. */
class Meter : public juce::Component
{
public:
    enum class Kind { Level, Reduction, Loudness };
    explicit Meter (Kind k) : kind (k) {}
    void setValues (float a, float b);
    void setMarker (float v) { marker = v; }
    float getDisplayValue() const;
    void paint (juce::Graphics&) override;

private:
    float toY (float v, juce::Rectangle<float> r) const;
    Kind kind;
    float shown[2] { -100.0f, -100.0f }, hold[2] { -100.0f, -100.0f };
    int holdFrames[2] {};
    float marker = -1000.0f;
};

/** Visualizador: forma de onda, espectro, Lissajous, polar de muestras y polar de nivel. */
class Visualizer : public juce::Component
{
public:
    enum class View { Waveform, Spectrum, Lissajous, PolarSample, PolarLevel };
    explicit Visualizer (CumbreAudioProcessor& p);

    void setView (View v) { view = v; repaint(); }
    void update();  // llamado por el timer del editor
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    float thresholdAmplitude() const;
    float waveY (float amp, juce::Rectangle<float> r) const;
    void paintWaveform (juce::Graphics&, juce::Rectangle<float>);
    void paintSpectrum (juce::Graphics&, juce::Rectangle<float>);
    void paintLissajous (juce::Graphics&, juce::Rectangle<float>);
    void paintPolar (juce::Graphics&, juce::Rectangle<float>, bool level);
    void computeSpectrum();

    CumbreAudioProcessor& processor;
    View view = View::Waveform;

    std::vector<CumbreAudioProcessor::WavePoint> history;
    size_t historyPos = 0;

    static constexpr int fftOrder = 12, fftSize = 1 << fftOrder;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> specIn, specOut;     // ring buffers
    size_t specPos = 0;
    int newSpecSamples = 0;
    std::vector<float> magIn, magOut;       // dB suavizado por bin

    std::vector<std::array<float, 2>> scope;
    size_t scopePos = 0;
    std::array<float, 64> polarBins {};
    float correlation = 0.0f;

    bool draggingThreshold = false, hoverThreshold = false;
};
} // namespace cumbre

class CumbreAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CumbreAudioProcessorEditor (CumbreAudioProcessor&);
    ~CumbreAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintStatus (juce::Graphics&);
    void updatePresetLabel();
    void paintMeterPanel (juce::Graphics&);

    using APVTS = juce::AudioProcessorValueTreeState;
    CumbreAudioProcessor& processor;
    cumbre::LookAndFeel lnf;

    // cabecera
    juce::TextButton prevPreset { "<" }, nextPreset { ">" };
    juce::Label presetName;
    juce::ComboBox osBox, ditherBox;
    juce::TextButton dcButton { "DC" }, monoButton { "MONO" }, bypassButton { "BYPASS" };

    // visualizador
    cumbre::Visualizer visualizer;
    juce::ComboBox viewBox;

    // perillas
    cumbre::Knob lowEnd, tone, sauce, monoBass, bassEnhance;
    cumbre::MiniSlider lowXover, toneXover;
    juce::ComboBox sauceType;
    cumbre::Knob maximize, character, ceiling;
    juce::TextButton autoTrimButton { "AUTO TRIM" };
    juce::ComboBox modeBox;
    cumbre::Knob inKnob, outKnob, mixKnob, balance, stereoEnhance;
    juce::TextButton optimizeButton { "OPTIMIZAR" }, linkButton { "LINK" }, deltaButton { "DELTA" };

    // medidores
    cumbre::Meter inMeter { cumbre::Meter::Kind::Level }, grMeter { cumbre::Meter::Kind::Reduction },
                  peakMeter { cumbre::Meter::Kind::Level }, lufsMeter { cumbre::Meter::Kind::Loudness };
    juce::TextButton lufsModeButton { "M" };
    juce::ComboBox targetBox;
    juce::TextButton matchButton { "IGUALAR" }, resetLufsButton { "RESET" };
    int lufsMode = 1; // 0 = M, 1 = S, 2 = I

    std::vector<std::unique_ptr<APVTS::ComboBoxAttachment>> comboAttachments;
    std::vector<std::unique_ptr<APVTS::ButtonAttachment>> buttonAttachments;

    juce::Rectangle<int> meterPanel, statusBar, dynamicsBox, meterArea, centerPanel;
    std::array<float, 90> peakHistory {};
    size_t peakHistoryPos = 0;
    float dynamicsValue = 0.0f, lufsShown = -100.0f, matchDiff = 0.0f, clipShown = 0.0f, limShown = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CumbreAudioProcessorEditor)
};
