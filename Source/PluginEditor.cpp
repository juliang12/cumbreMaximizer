#include "PluginEditor.h"

using namespace cumbre;

namespace
{
juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }
constexpr float meterFloorDb = -48.0f;
}

//==============================================================================
// LookAndFeel
//==============================================================================
LookAndFeel::LookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, colours::panelLight);
    setColour (juce::ComboBox::outlineColourId, colours::outline);
    setColour (juce::ComboBox::textColourId, colours::text);
    setColour (juce::ComboBox::arrowColourId, colours::accent);
    setColour (juce::PopupMenu::backgroundColourId, colours::panel);
    setColour (juce::PopupMenu::textColourId, colours::text);
    setColour (juce::PopupMenu::headerTextColourId, colours::accent);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::accent.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, colours::text);
    setColour (juce::TextButton::buttonColourId, colours::panelLight);
    setColour (juce::TextButton::buttonOnColourId, colours::accent.withAlpha (0.25f));
    setColour (juce::TextButton::textColourOffId, colours::dimText);
    setColour (juce::TextButton::textColourOnId, colours::accent);
    setColour (juce::Label::textColourId, colours::text);
    setColour (juce::Slider::textBoxTextColourId, colours::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::TextEditor::backgroundColourId, colours::panelLight);
    setColour (juce::TextEditor::highlightColourId, colours::accent.withAlpha (0.3f));
    setColour (juce::CaretComponent::caretColourId, colours::accent);
}

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::FontOptions (11.5f));
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return l;
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float startAngle, float endAngle, juce::Slider& s)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    bounds = bounds.withSizeKeepingCentre (size, size);
    const auto c = bounds.getCentre();
    const float radius = size * 0.5f;
    const bool big = s.getProperties()["big"];
    const bool bipolar = s.getProperties()["bipolar"];
    const float track = big ? 6.0f : 3.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float arcR = radius - track;

    juce::Path bg;
    bg.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (colours::outline);
    g.strokePath (bg, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    juce::Path val;
    val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (s.isEnabled() ? colours::accent : colours::dimText);
    g.strokePath (val, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (big)
    {
        g.setColour (colours::accent.withAlpha (0.10f));
        g.fillEllipse (bounds.reduced (track * 0.5f));
    }

    const float inner = arcR - track * (big ? 2.2f : 1.8f);
    auto knobArea = juce::Rectangle<float> (inner * 2.0f, inner * 2.0f).withCentre (c);
    juce::ColourGradient grad (colours::panelLight.brighter (0.25f), knobArea.getX(), knobArea.getY(),
                               colours::panel.darker (0.3f), knobArea.getRight(), knobArea.getBottom(), false);
    g.setGradientFill (grad);
    g.fillEllipse (knobArea);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.drawEllipse (knobArea, 1.0f);

    juce::Path p;
    const float pw = big ? 4.0f : 2.5f;
    p.addRoundedRectangle (-pw * 0.5f, -inner + 3.0f, pw, inner * 0.42f, pw * 0.5f);
    g.setColour (colours::text);
    g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c));
}

void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                    juce::Slider::SliderStyle, juce::Slider&)
{
    const float cy = (float) y + (float) h * 0.5f;
    g.setColour (colours::outline);
    g.fillRoundedRectangle ((float) x, cy - 2.0f, (float) w, 4.0f, 2.0f);
    g.setColour (colours::accent);
    g.fillRoundedRectangle ((float) x, cy - 2.0f, pos - (float) x, 4.0f, 2.0f);
    g.setColour (colours::text);
    g.fillEllipse (pos - 6.0f, cy - 6.0f, 12.0f, 12.0f);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    g.setColour (on ? colours::accent.withAlpha (0.22f) : colours::panelLight.brighter (highlighted ? 0.08f : 0.0f).darker (down ? 0.2f : 0.0f));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (on ? colours::accent : colours::outline);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool down)
{
    drawButtonBackground (g, b, {}, highlighted, down);
    g.setColour (b.getToggleState() ? colours::accent : colours::dimText);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (colours::outline);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
    arrow.lineTo (ax, ay + 2.0f);
    arrow.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (colours::accent);
    g.strokePath (arrow, juce::PathStrokeType (1.5f));
}

//==============================================================================
// Knob / MiniSlider
//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& t,
            const juce::String& minT, const juce::String& maxT, bool bipolar, bool isBig)
    : title (t), minText (minT), maxText (maxT), big (isBig), attachment (state, paramId, slider)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 18);
    slider.getProperties().set ("bipolar", bipolar);
    slider.getProperties().set ("big", isBig);
    auto* p = state.getParameter (paramId);
    slider.setDoubleClickReturnValue (true, (double) state.getParameterRange (paramId).convertFrom0to1 (p->getDefaultValue()));
    slider.setMouseDragSensitivity (big ? 400 : 250);
    slider.setPopupMenuEnabled (false);
    addAndMakeVisible (slider);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (big ? 22 : 16);
    r.removeFromBottom (12);
    slider.setBounds (r);
}

void Knob::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    g.setColour (colours::text.withAlpha (0.85f));
    g.setFont (juce::FontOptions (big ? 15.0f : 11.5f, juce::Font::bold));
    g.drawText (title, r.removeFromTop (big ? 20 : 15), juce::Justification::centred);
    auto labels = r.removeFromBottom (12).reduced (juce::jmax (0, getWidth() / 2 - 45), 0);
    g.setColour (colours::dimText);
    g.setFont (juce::FontOptions (10.0f));
    g.drawText (minText, labels, juce::Justification::centredLeft);
    g.drawText (maxText, labels, juce::Justification::centredRight);
}

MiniSlider::MiniSlider (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& t)
    : title (t), attachment (state, paramId, slider)
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 16);
    slider.setDoubleClickReturnValue (true, (double) state.getParameterRange (paramId)
                                                .convertFrom0to1 (state.getParameter (paramId)->getDefaultValue()));
    addAndMakeVisible (slider);
}

void MiniSlider::resized() { slider.setBounds (getLocalBounds().withTrimmedTop (12)); }

void MiniSlider::paint (juce::Graphics& g)
{
    g.setColour (colours::accent.withAlpha (0.8f));
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText (title, getLocalBounds().removeFromTop (12), juce::Justification::centredLeft);
}

//==============================================================================
// Meter
//==============================================================================
void Meter::setValues (float a, float b)
{
    const float in[2] { a, b };
    for (int i = 0; i < 2; ++i)
    {
        if (kind == Kind::Reduction)
        {
            shown[i] = juce::jmax (in[i], shown[i] - 0.5f);
            if (in[i] >= hold[i]) { hold[i] = in[i]; holdFrames[i] = 45; }
            else if (--holdFrames[i] <= 0) hold[i] = juce::jmax (0.0f, hold[i] - 0.5f);
        }
        else if (kind == Kind::Loudness)
        {
            shown[i] = in[i];
            hold[i] = in[i];
        }
        else
        {
            shown[i] = juce::jmax (in[i], shown[i] - 1.2f);
            if (in[i] >= hold[i]) { hold[i] = in[i]; holdFrames[i] = 45; }
            else if (--holdFrames[i] <= 0) hold[i] = juce::jmax (-100.0f, hold[i] - 1.0f);
        }
    }
    repaint();
}

float Meter::getDisplayValue() const { return juce::jmax (hold[0], hold[1]); }

float Meter::toY (float v, juce::Rectangle<float> r) const
{
    const float norm = juce::jlimit (0.0f, 1.0f, v / meterFloorDb);
    return r.getY() + norm * r.getHeight();
}

void Meter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const float gap = 4.0f, bw = (r.getWidth() - gap) * 0.5f;
    for (int i = 0; i < 2; ++i)
    {
        auto bar = juce::Rectangle<float> (r.getX() + (float) i * (bw + gap), r.getY(), bw, r.getHeight());
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (bar, 2.0f);

        if (kind == Kind::Reduction)
        {
            const float bottom = toY (-shown[i], bar);
            g.setColour (colours::hot.withAlpha (0.85f));
            g.fillRect (bar.withBottom (bottom));
            g.setColour (colours::hot.brighter (0.4f));
            g.fillRect (bar.getX(), toY (-hold[i], bar) - 1.0f, bar.getWidth(), 2.0f);
        }
        else
        {
            const float top = toY (shown[i], bar);
            const auto col = kind == Kind::Loudness ? colours::accent2 : colours::accent;
            juce::ColourGradient grad (colours::hot, bar.getX(), bar.getY(), col, bar.getX(), bar.getY() + bar.getHeight() * 0.35f, false);
            g.setGradientFill (grad);
            g.fillRect (bar.withTop (top));
            if (kind == Kind::Level)
            {
                g.setColour (hold[i] > -0.1f ? colours::hot : colours::text);
                g.fillRect (bar.getX(), toY (hold[i], bar) - 1.0f, bar.getWidth(), 2.0f);
            }
        }
    }

    if (marker > -100.0f)
    {
        const float y = toY (marker, r);
        g.setColour (colours::warm);
        g.fillRect (r.getX() - 3.0f, y - 1.0f, r.getWidth() + 6.0f, 2.0f);
    }
}

//==============================================================================
// Visualizer
//==============================================================================
Visualizer::Visualizer (CumbreAudioProcessor& p) : processor (p)
{
    history.resize (800);
    specIn.assign ((size_t) fftSize, 0.0f);
    specOut.assign ((size_t) fftSize, 0.0f);
    magIn.assign ((size_t) fftSize / 2, -120.0f);
    magOut.assign ((size_t) fftSize / 2, -120.0f);
    scope.assign (2048, { 0.0f, 0.0f });
    setMouseCursor (juce::MouseCursor::NormalCursor);
}

void Visualizer::update()
{
    CumbreAudioProcessor::WavePoint wp;
    while (processor.waveFifo.pop (wp))
    {
        history[historyPos] = wp;
        historyPos = (historyPos + 1) % history.size();
    }

    std::array<float, 2> s;
    while (processor.spectrumFifo.pop (s))
    {
        specIn[specPos] = s[0];
        specOut[specPos] = s[1];
        specPos = (specPos + 1) % specIn.size();
        ++newSpecSamples;
    }
    if (newSpecSamples >= fftSize / 4)
    {
        newSpecSamples = 0;
        if (view == View::Spectrum) computeSpectrum();
    }

    double sLR = 0, sLL = 0, sRR = 0;
    while (processor.scopeFifo.pop (s))
    {
        scope[scopePos] = s;
        scopePos = (scopePos + 1) % scope.size();
    }
    for (auto& bin : polarBins) bin *= 0.88f;
    for (auto& v : scope)
    {
        sLR += v[0] * v[1]; sLL += v[0] * v[0]; sRR += v[1] * v[1];
        float m = 0.5f * (v[0] + v[1]), sd = 0.5f * (v[0] - v[1]);
        if (m < 0) { m = -m; sd = -sd; }
        const float e = m * m + sd * sd;
        if (e > 1.0e-9f)
        {
            const float ang = std::atan2 (m, sd); // 0..pi
            const int b = juce::jlimit (0, (int) polarBins.size() - 1, (int) (ang / juce::MathConstants<float>::pi * (float) polarBins.size()));
            polarBins[(size_t) b] += e * 0.02f;
        }
    }
    const double den = std::sqrt (sLL * sRR);
    correlation = den > 1.0e-9 ? (float) (sLR / den) : 0.0f;
    repaint();
}

void Visualizer::computeSpectrum()
{
    std::vector<float> buf ((size_t) fftSize * 2);
    for (int which = 0; which < 2; ++which)
    {
        auto& src = which == 0 ? specIn : specOut;
        auto& mag = which == 0 ? magIn : magOut;
        for (int i = 0; i < fftSize; ++i)
            buf[(size_t) i] = src[(specPos + (size_t) i) % src.size()];
        std::fill (buf.begin() + fftSize, buf.end(), 0.0f);
        window.multiplyWithWindowingTable (buf.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (buf.data());
        for (size_t k = 0; k < mag.size(); ++k)
        {
            const float db = juce::Decibels::gainToDecibels (buf[k] * 4.0f / (float) fftSize, -120.0f);
            mag[k] = juce::jmax (db, mag[k] - 2.0f);
        }
    }
}

float Visualizer::thresholdAmplitude() const
{
    const float ceil = juce::Decibels::decibelsToGain (processor.apvts.getRawParameterValue ("ceiling")->load());
    return ceil * juce::Decibels::decibelsToGain (processor.apvts.getRawParameterValue ("threshold")->load());
}

float Visualizer::waveY (float amp, juce::Rectangle<float> r) const
{
    return r.getBottom() - juce::jlimit (0.0f, 1.15f, amp) / 1.15f * r.getHeight();
}

void Visualizer::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (colours::panel.darker (0.35f));
    g.fillRoundedRectangle (r, 6.0f);
    auto inner = r.reduced (2.0f);

    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (inner.toNearestInt());
    switch (view)
    {
        case View::Waveform:    paintWaveform (g, inner); break;
        case View::Spectrum:    paintSpectrum (g, inner); break;
        case View::Lissajous:   paintLissajous (g, inner); break;
        case View::PolarSample: paintPolar (g, inner, false); break;
        case View::PolarLevel:  paintPolar (g, inner, true); break;
    }
}

void Visualizer::paintWaveform (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float thr = thresholdAmplitude();
    const float thrY = waveY (thr, r);
    const int cols = (int) r.getWidth();
    const size_t n = history.size();

    // reducción de ganancia como franja desde arriba
    for (int x = 0; x < cols; ++x)
    {
        const size_t idx = (historyPos + n - (size_t) cols + (size_t) x) % n;
        const auto& p = history[idx];
        const float px = r.getX() + (float) x;
        const float inY = waveY (p.in, r);
        if (p.in > thr)
        {
            g.setColour (colours::hot.withAlpha (0.55f));
            g.drawVerticalLine ((int) px, inY, thrY);
            g.setColour (colours::panelLight.brighter (0.35f));
            g.drawVerticalLine ((int) px, thrY, r.getBottom());
        }
        else
        {
            g.setColour (colours::panelLight.brighter (0.35f));
            g.drawVerticalLine ((int) px, inY, r.getBottom());
        }
        if (p.grDb > 0.05f)
        {
            g.setColour (colours::hot.withAlpha (0.35f));
            g.drawVerticalLine ((int) px, r.getY(), r.getY() + juce::jmin (r.getHeight() * 0.25f, p.grDb * 4.0f));
        }
    }

    // envolvente de salida
    juce::Path out;
    for (int x = 0; x < cols; ++x)
    {
        const size_t idx = (historyPos + n - (size_t) cols + (size_t) x) % n;
        const float y = waveY (history[idx].out, r);
        if (x == 0) out.startNewSubPath (r.getX(), y); else out.lineTo (r.getX() + (float) x, y);
    }
    g.setColour (colours::accent.withAlpha (0.9f));
    g.strokePath (out, juce::PathStrokeType (1.2f));

    // línea de umbral
    g.setColour (hoverThreshold || draggingThreshold ? colours::warm : colours::text);
    g.fillRect (r.getX(), thrY - 1.0f, r.getWidth(), 2.0f);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (utf8 ("UMBRAL  ") + juce::String (processor.apvts.getRawParameterValue ("threshold")->load(), 1) + " dB",
                juce::Rectangle<float> (r.getX() + 10.0f, thrY - 18.0f, 200.0f, 16.0f), juce::Justification::centredLeft);
    g.setColour (colours::dimText);
    g.setFont (juce::FontOptions (10.0f));
    g.drawText (utf8 ("arrastrá la línea para cambiar el umbral"), juce::Rectangle<float> (r.getRight() - 260.0f, r.getY() + 6.0f, 250.0f, 14.0f),
                juce::Justification::centredRight);
}

void Visualizer::paintSpectrum (juce::Graphics& g, juce::Rectangle<float> r)
{
    const double fs = processor.currentSampleRate.load();
    auto xFor = [&] (double f) { return r.getX() + (float) (std::log10 (f / 20.0) / std::log10 (1000.0)) * r.getWidth(); };
    auto yFor = [&] (float db) { return r.getY() + juce::jlimit (0.0f, 1.0f, -db / 90.0f) * r.getHeight(); };

    g.setFont (juce::FontOptions (10.0f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        g.setColour (colours::outline.withAlpha (0.6f));
        g.drawVerticalLine ((int) xFor (f), r.getY(), r.getBottom());
        g.setColour (colours::dimText);
        g.drawText (f >= 1000 ? juce::String (f / 1000.0, 0) + "k" : juce::String ((int) f), (int) xFor (f) + 3, (int) r.getBottom() - 14, 30, 12,
                    juce::Justification::left);
    }
    for (float db : { -18.0f, -36.0f, -54.0f, -72.0f })
    {
        g.setColour (colours::outline.withAlpha (0.4f));
        g.drawHorizontalLine ((int) yFor (db), r.getX(), r.getRight());
    }

    for (int which = 0; which < 2; ++which)
    {
        const auto& mag = which == 0 ? magIn : magOut;
        juce::Path p;
        bool started = false;
        for (size_t k = 1; k < mag.size(); ++k)
        {
            const double f = (double) k * fs / fftSize;
            if (f < 20.0 || f > 20000.0) continue;
            const float x = xFor (f), y = yFor (mag[k]);
            if (! started) { p.startNewSubPath (x, y); started = true; } else p.lineTo (x, y);
        }
        if (! started) continue;
        if (which == 0)
        {
            juce::Path fill (p);
            fill.lineTo (r.getRight(), r.getBottom());
            fill.lineTo (r.getX(), r.getBottom());
            fill.closeSubPath();
            g.setColour (colours::panelLight.brighter (0.2f).withAlpha (0.6f));
            g.fillPath (fill);
        }
        else
        {
            g.setColour (colours::accent);
            g.strokePath (p, juce::PathStrokeType (1.5f));
        }
    }
    g.setColour (colours::dimText);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("gris = entrada   |   verde = salida", r.reduced (10, 6), juce::Justification::topRight);
}

void Visualizer::paintLissajous (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto c = r.getCentre();
    const float rad = r.getHeight() * 0.45f;
    g.setColour (colours::outline);
    g.drawLine (c.x - rad, c.y - rad, c.x + rad, c.y + rad, 1.0f);
    g.drawLine (c.x - rad, c.y + rad, c.x + rad, c.y - rad, 1.0f);
    g.drawVerticalLine ((int) c.x, c.y - rad, c.y + rad);
    g.setColour (colours::accent.withAlpha (0.45f));
    for (auto& v : scope)
    {
        const float x = (v[1] - v[0]) * 0.7071f, y = (v[0] + v[1]) * 0.7071f;
        g.fillRect (c.x + x * rad, c.y - y * rad, 1.5f, 1.5f);
    }
    g.setColour (colours::dimText);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (utf8 ("Correlación ") + juce::String (correlation, 2), r.reduced (10, 6), juce::Justification::topRight);
    g.drawText ("L", juce::Rectangle<float> (c.x - rad - 14, c.y - rad - 14, 14, 14), juce::Justification::centred);
    g.drawText ("R", juce::Rectangle<float> (c.x + rad, c.y - rad - 14, 14, 14), juce::Justification::centred);
}

void Visualizer::paintPolar (juce::Graphics& g, juce::Rectangle<float> r, bool level)
{
    const juce::Point<float> c (r.getCentreX(), r.getBottom() - 14.0f);
    const float rad = juce::jmin (r.getWidth() * 0.45f, r.getHeight() - 24.0f);
    const float pi = juce::MathConstants<float>::pi;

    g.setColour (colours::outline);
    for (float k : { 0.33f, 0.66f, 1.0f })
    {
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, rad * k, rad * k, 0.0f, -pi * 0.5f, pi * 0.5f, true);
        g.strokePath (arc, juce::PathStrokeType (1.0f));
    }
    for (float a : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
    {
        const float ang = a * pi;
        g.drawLine (c.x, c.y, c.x + std::cos (ang) * rad, c.y - std::sin (ang) * rad, 1.0f);
    }

    if (level)
    {
        float maxBin = 1.0e-6f;
        for (auto b : polarBins) maxBin = juce::jmax (maxBin, b);
        const float binW = pi / (float) polarBins.size();
        for (size_t i = 0; i < polarBins.size(); ++i)
        {
            const float len = std::sqrt (polarBins[i] / maxBin) * rad;
            const float a0 = (float) i * binW, a1 = a0 + binW;
            juce::Path wedge;
            wedge.startNewSubPath (c);
            wedge.lineTo (c.x + std::cos (a0) * len, c.y - std::sin (a0) * len);
            wedge.lineTo (c.x + std::cos (a1) * len, c.y - std::sin (a1) * len);
            wedge.closeSubPath();
            g.setColour (colours::accent.withAlpha (0.7f));
            g.fillPath (wedge);
        }
    }
    else
    {
        g.setColour (colours::accent.withAlpha (0.5f));
        for (auto& v : scope)
        {
            float m = 0.5f * (v[0] + v[1]), sd = 0.5f * (v[0] - v[1]);
            if (m < 0) { m = -m; sd = -sd; }
            const float mag = std::sqrt (m * m + sd * sd);
            if (mag < 1.0e-5f) continue;
            const float ang = std::atan2 (m, sd);
            const float len = juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (mag) / 48.0f) * rad;
            g.fillRect (c.x + std::cos (ang) * len, c.y - std::sin (ang) * len, 1.6f, 1.6f);
        }
    }
    g.setColour (colours::dimText);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("L", juce::Rectangle<float> (c.x - rad * 0.72f - 16.0f, c.y - rad * 0.72f - 8.0f, 14, 14), juce::Justification::centred);
    g.drawText ("R", juce::Rectangle<float> (c.x + rad * 0.72f + 2.0f, c.y - rad * 0.72f - 8.0f, 14, 14), juce::Justification::centred);
    g.drawText (utf8 ("Correlación ") + juce::String (correlation, 2), r.reduced (10, 6), juce::Justification::topRight);
}

void Visualizer::mouseMove (const juce::MouseEvent& e)
{
    const bool near = view == View::Waveform && std::abs ((float) e.y - waveY (thresholdAmplitude(), getLocalBounds().toFloat().reduced (2.0f))) < 8.0f;
    if (near != hoverThreshold)
    {
        hoverThreshold = near;
        setMouseCursor (near ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void Visualizer::mouseDown (const juce::MouseEvent& e)
{
    if (hoverThreshold)
    {
        draggingThreshold = true;
        if (auto* p = processor.apvts.getParameter ("threshold")) p->beginChangeGesture();
        mouseDrag (e);
    }
}

void Visualizer::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingThreshold) return;
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const float amp = juce::jlimit (0.001f, 1.15f, (r.getBottom() - (float) e.y) / r.getHeight() * 1.15f);
    const float ceil = juce::Decibels::decibelsToGain (processor.apvts.getRawParameterValue ("ceiling")->load());
    const float thrDb = juce::jlimit (-30.0f, 0.0f, juce::Decibels::gainToDecibels (amp / ceil));
    if (auto* p = processor.apvts.getParameter ("threshold"))
        p->setValueNotifyingHost (p->convertTo0to1 (thrDb));
}

void Visualizer::mouseUp (const juce::MouseEvent&)
{
    if (draggingThreshold)
        if (auto* p = processor.apvts.getParameter ("threshold")) p->endChangeGesture();
    draggingThreshold = false;
}

//==============================================================================
// Editor
//==============================================================================
CumbreAudioProcessorEditor::CumbreAudioProcessorEditor (CumbreAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), visualizer (p),
      lowEnd (p.apvts, "lowEnd", "LOW-END", "normal", "tight"),
      tone (p.apvts, "tone", "TONO", "oscuro", "brillante", true),
      sauce (p.apvts, "sauce", "SAUCE", "min", "max"),
      monoBass (p.apvts, "monoBass", "MONO BASS", "20Hz", "300Hz"),
      bassEnhance (p.apvts, "bassEnhance", "BASS ENHANCE", "0%", "100%"),
      lowXover (p.apvts, "lowXover", "XOVER"),
      toneXover (p.apvts, "toneXover", "XOVER"),
      maximize (p.apvts, "threshold", "MAXIMIZAR", "", "", false, true),
      character (p.apvts, "character", utf8 ("CARÁCTER"), "duro", "suave"),
      ceiling (p.apvts, "ceiling", "TECHO", "-12", "0"),
      inKnob (p.apvts, "inGain", "IN", "-32dB", "32dB", true),
      outKnob (p.apvts, "outGain", "OUT", "-32dB", "32dB", true),
      mixKnob (p.apvts, "mix", "MIX", "0%", "100%"),
      balance (p.apvts, "balance", "BALANCE", "mid", "side", true),
      stereoEnhance (p.apvts, "stereoEnhance", "STEREO ENHANCE", "0%", "100%")
{
    setLookAndFeel (&lnf);

    // el "MAXIMIZAR" gira al revés: más a la derecha = más fuerte
    maximize.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    maximize.slider.setRange (-30.0, 0.0);
    maximize.slider.setSkewFactor (1.0);

    for (auto* c : std::initializer_list<juce::Component*> {
             &prevPreset, &nextPreset, &presetName, &osBox, &ditherBox, &dcButton, &monoButton, &bypassButton,
             &visualizer, &viewBox, &lowEnd, &tone, &sauce, &monoBass, &bassEnhance, &lowXover, &toneXover, &sauceType,
             &maximize, &character, &ceiling, &autoTrimButton, &modeBox, &inKnob, &outKnob, &mixKnob, &balance,
             &stereoEnhance, &optimizeButton, &linkButton, &deltaButton, &inMeter, &grMeter, &peakMeter, &lufsMeter,
             &lufsModeButton, &targetBox, &matchButton, &resetLufsButton })
        addAndMakeVisible (c);

    // --- combos ---
    auto attachCombo = [this] (juce::ComboBox& box, const juce::String& id)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (processor.apvts.getParameter (id)))
            box.addItemList (choice->choices, 1);
        comboAttachments.push_back (std::make_unique<APVTS::ComboBoxAttachment> (processor.apvts, id, box));
    };
    attachCombo (osBox, "oversampling");
    attachCombo (ditherBox, "dither");
    attachCombo (sauceType, "sauceType");

    // modos agrupados por categoría (los IDs siguen el orden del parámetro)
    {
        const char* groups[] = { "CLIPPERS", "LIMITADORES", "MAXIMIZADORES" };
        for (int m = 0; m < (int) cumbre::Mode::count; ++m)
        {
            if (m % 4 == 0) modeBox.addSectionHeading (groups[m / 4]);
            modeBox.addItem (utf8 (cumbre::modeName (m)), m + 1);
        }
        comboAttachments.push_back (std::make_unique<APVTS::ComboBoxAttachment> (processor.apvts, "mode", modeBox));
        modeBox.setJustificationType (juce::Justification::centred);
    }

    targetBox.addItemList (CumbreAudioProcessor::targetNames(), 1);
    comboAttachments.push_back (std::make_unique<APVTS::ComboBoxAttachment> (processor.apvts, "target", targetBox));

    viewBox.addItemList ({ "Forma de onda", "Espectro", "Lissajous", "Polar muestras", "Polar nivel" }, 1);
    viewBox.setSelectedId (1, juce::dontSendNotification);
    viewBox.onChange = [this] { visualizer.setView ((cumbre::Visualizer::View) (viewBox.getSelectedId() - 1)); };

    // --- botones conmutables ligados a parámetros ---
    auto attachButton = [this] (juce::Button& b, const juce::String& id)
    {
        b.setClickingTogglesState (true);
        buttonAttachments.push_back (std::make_unique<APVTS::ButtonAttachment> (processor.apvts, id, b));
    };
    attachButton (dcButton, "dcFilter");
    attachButton (monoButton, "monoOut");
    attachButton (bypassButton, "bypass");
    attachButton (autoTrimButton, "autoTrim");
    attachButton (linkButton, "linkOut");
    attachButton (deltaButton, "delta");

    optimizeButton.onClick = [this] { processor.startOptimize(); };
    matchButton.onClick = [this] { processor.startMatch(); };
    resetLufsButton.onClick = [this] { processor.resetLoudnessRequested = true; };
    lufsModeButton.onClick = [this]
    {
        lufsMode = (lufsMode + 1) % 3;
        lufsModeButton.setButtonText (lufsMode == 0 ? "M" : lufsMode == 1 ? "S" : "I");
    };
    lufsModeButton.setButtonText ("S");
    lufsModeButton.setTooltip (utf8 ("LUFS: M = momentáneo, S = corto plazo, I = integrado"));

    // --- presets ---
    presetName.setJustificationType (juce::Justification::centred);
    presetName.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    presetName.setColour (juce::Label::backgroundColourId, colours::panelLight);
    auto stepPreset = [this] (int delta)
    {
        const int n = processor.getNumPrograms();
        processor.setCurrentProgram ((processor.getCurrentProgram() + delta + n) % n);
        updatePresetLabel();
    };
    prevPreset.onClick = [stepPreset] { stepPreset (-1); };
    nextPreset.onClick = [stepPreset] { stepPreset (1); };
    updatePresetLabel();

    setSize (1180, 720);
    startTimerHz (30);
}

CumbreAudioProcessorEditor::~CumbreAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void CumbreAudioProcessorEditor::updatePresetLabel()
{
    presetName.setText (processor.getProgramName (processor.getCurrentProgram()), juce::dontSendNotification);
}

void CumbreAudioProcessorEditor::timerCallback()
{
    auto& m = processor.meters;
    inMeter.setValues (m.inL.exchange (-100.0f), m.inR.exchange (-100.0f));
    const float outL = m.outL.exchange (-100.0f), outR = m.outR.exchange (-100.0f);
    peakMeter.setValues (outL, outR);
    const float clip = m.clipDb.exchange (0.0f), lim = m.limDb.exchange (0.0f);
    m.lowEndDb.exchange (0.0f);
    grMeter.setValues (clip + lim, clip + lim);
    clipShown = juce::jmax (clip, clipShown - 0.3f);
    limShown = juce::jmax (lim, limShown - 0.3f);

    lufsShown = lufsMode == 0 ? m.momentary.load() : lufsMode == 1 ? m.shortTerm.load() : m.integrated.load();
    lufsMeter.setValues (lufsShown, lufsShown);
    const float target = processor.getTargetLufs();
    lufsMeter.setMarker (target);
    matchDiff = lufsShown > -70.0f ? target - lufsShown : 0.0f;

    // dinámica = pico de los últimos 3 s menos la sonoridad de corto plazo (PLR)
    peakHistory[peakHistoryPos] = juce::jmax (outL, outR);
    peakHistoryPos = (peakHistoryPos + 1) % peakHistory.size();
    float peak3 = -100.0f;
    for (auto v : peakHistory) peak3 = juce::jmax (peak3, v);
    const float st = m.shortTerm.load();
    dynamicsValue = st > -70.0f ? juce::jmax (0.0f, peak3 - st) : 0.0f;

    matchButton.setToggleState (processor.isMatching(), juce::dontSendNotification);
    optimizeButton.setToggleState (processor.isOptimizing(), juce::dontSendNotification);
    if (presetName.getText() != processor.getProgramName (processor.getCurrentProgram()))
        updatePresetLabel();

    visualizer.update();
    repaint (meterPanel);
    repaint (statusBar);
    repaint (dynamicsBox);
}

void CumbreAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);

    // cabecera
    auto header = getLocalBounds().removeFromTop (52);
    g.setColour (colours::panel);
    g.fillRect (header);
    g.setColour (colours::outline);
    g.drawHorizontalLine (52, 0.0f, (float) getWidth());
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("CUMBRE", 18, 0, 110, 52, juce::Justification::centredLeft);
    g.setColour (colours::accent);
    g.setFont (juce::FontOptions (22.0f));
    g.drawText ("MAXIMIZER", 118, 0, 140, 52, juce::Justification::centredLeft);

    g.setColour (colours::dimText);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText ("PRESET", presetName.getBounds().translated (0, -14).withHeight (12), juce::Justification::centred);
    g.drawText ("OVERSAMPLING", osBox.getBounds().translated (0, -14).withHeight (12), juce::Justification::centred);
    g.drawText ("DITHER", ditherBox.getBounds().translated (0, -14).withHeight (12), juce::Justification::centred);

    // paneles
    g.setColour (colours::panel);
    g.fillRoundedRectangle (centerPanel.toFloat(), 8.0f);
    g.fillRoundedRectangle (meterPanel.toFloat(), 8.0f);

    paintStatus (g);
    paintMeterPanel (g);
}

void CumbreAudioProcessorEditor::paintOverChildren (juce::Graphics& g)
{
    // dinámica (encima del visualizador)
    {
        auto d = dynamicsBox.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (d, 5.0f);
        g.setColour (colours::outline);
        g.drawRoundedRectangle (d, 5.0f, 1.0f);
        const juce::String label = dynamicsValue <= 0.01f ? juce::String ("-") : dynamicsValue < 5 ? juce::String ("Aplastado")
                                 : dynamicsValue < 8 ? juce::String ("Comprimido") : dynamicsValue < 11 ? juce::String ("Equilibrado")
                                 : utf8 ("Dinámico");
        g.setColour (colours::dimText);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (utf8 ("DINÁMICA"), d.removeFromTop (16.0f), juce::Justification::centred);
        g.setColour (colours::text);
        g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        g.drawText (juce::String (dynamicsValue, 1), d.removeFromTop (20.0f), juce::Justification::centred);
        g.setColour (dynamicsValue < 5 && dynamicsValue > 0 ? colours::hot : colours::accent);
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (label, d, juce::Justification::centred);
    }
}

void CumbreAudioProcessorEditor::paintStatus (juce::Graphics& g)
{

    // barra de estado
    {
        g.setColour (colours::panel);
        g.fillRoundedRectangle (statusBar.toFloat(), 5.0f);
        auto s = processor.getStatusText();
        if (s.isEmpty())
            s = utf8 ("Clip -") + juce::String (clipShown, 1) + utf8 (" dB   ·   Limitador -") + juce::String (limShown, 1)
                + utf8 (" dB   ·   Auto-trim ") + juce::String (processor.meters.autoTrimDb.load(), 1) + " dB   ·   Latencia "
                + juce::String (processor.getLatencySamples()) + " muestras";
        g.setColour (colours::dimText);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (s, statusBar.reduced (12, 0), juce::Justification::centredLeft);
    }
}

void CumbreAudioProcessorEditor::paintMeterPanel (juce::Graphics& g)
{
    auto r = meterPanel.reduced (12, 10);

    // valores numéricos arriba
    auto top = r.removeFromTop (40);
    top.removeFromLeft (24);
    const int colW = top.getWidth() / 4;
    const char* names[] = { "IN", "GR", "PEAK", "LUFS" };
    const float values[] = { inMeter.getDisplayValue(), -grMeter.getDisplayValue(), peakMeter.getDisplayValue(), lufsShown };
    for (int i = 0; i < 4; ++i)
    {
        auto cell = top.removeFromLeft (colW);
        g.setColour (colours::dimText);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (names[i], cell.removeFromTop (16), juce::Justification::centred);
        auto box = cell.reduced (6, 1).toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (box, 3.0f);
        g.setColour (i == 1 && values[i] < -0.05f ? colours::hot : colours::text);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        const float v = values[i];
        g.drawText (v <= -99.0f ? juce::String ("-inf") : juce::String (v, 1), box, juce::Justification::centred);
    }

    // escala común
    g.setFont (juce::FontOptions (10.0f));
    for (float db : { 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -30.0f, -36.0f, -42.0f, -48.0f })
    {
        const float y = (float) meterArea.getY() + db / meterFloorDb * (float) meterArea.getHeight();
        g.setColour (colours::dimText);
        g.drawText (juce::String ((int) db), meterArea.getX() - 30, (int) y - 6, 24, 12, juce::Justification::centredRight);
        g.setColour (colours::outline.withAlpha (0.5f));
        g.drawHorizontalLine ((int) y, (float) meterArea.getX() - 4.0f, (float) meterArea.getX());
    }

    // objetivo
    g.setColour (colours::dimText);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("OBJETIVO", targetBox.getBounds().translated (0, -16).withHeight (14), juce::Justification::centred);
    auto diffArea = matchButton.getBounds().translated (0, matchButton.getHeight() + 4).withHeight (20);
    g.setColour (std::abs (matchDiff) < 0.5f ? colours::accent : colours::warm);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (lufsShown <= -70.0f ? juce::String ("--") : (matchDiff > 0 ? "+" : "") + juce::String (matchDiff, 1) + " LU",
                diffArea, juce::Justification::centred);

    auto info = diffArea.translated (0, 24).withHeight (48).toFloat();
    g.setColour (colours::dimText);
    g.setFont (juce::FontOptions (11.0f));
    const float integ = processor.meters.integrated.load();
    g.drawText ("Integrado: " + (integ <= -70.0f ? juce::String ("--") : juce::String (integ, 1) + " LUFS"),
                info.removeFromTop (16), juce::Justification::centred);
    g.drawText (utf8 ("Diferencia = objetivo - medido (") + lufsModeButton.getButtonText() + ")", info.removeFromTop (16), juce::Justification::centred);
}

void CumbreAudioProcessorEditor::resized()
{
    // cabecera
    {
        auto h = getLocalBounds().removeFromTop (52).reduced (12, 0);
        h.removeFromLeft (270);
        auto bypass = h.removeFromRight (76).withSizeKeepingCentre (76, 26);
        bypassButton.setBounds (bypass);
        h.removeFromRight (8);
        monoButton.setBounds (h.removeFromRight (60).withSizeKeepingCentre (60, 26));
        h.removeFromRight (8);
        dcButton.setBounds (h.removeFromRight (44).withSizeKeepingCentre (44, 26));
        h.removeFromRight (10);
        ditherBox.setBounds (h.removeFromRight (90).withSizeKeepingCentre (90, 24).translated (0, 6));
        h.removeFromRight (10);
        osBox.setBounds (h.removeFromRight (80).withSizeKeepingCentre (80, 24).translated (0, 6));
        h.removeFromRight (20);
        auto preset = h.withSizeKeepingCentre (juce::jmin (300, h.getWidth()), 24).translated (0, 6);
        prevPreset.setBounds (preset.removeFromLeft (26));
        nextPreset.setBounds (preset.removeFromRight (26));
        presetName.setBounds (preset.reduced (3, 0));
    }

    meterPanel = { 872, 62, 296, 646 };
    centerPanel = { 12, 344, 850, 326 };
    statusBar = { 12, 680, 850, 28 };

    visualizer.setBounds (12, 62, 850, 272);
    viewBox.setBounds (22, 302, 140, 24);
    dynamicsBox = { 772, 270, 80, 56 };

    // columna izquierda: graves / tono / sauce
    const int y1 = 354, kh = 106, kw = 100;
    lowEnd.setBounds (22, y1, kw, kh);
    tone.setBounds (126, y1, kw, kh);
    sauce.setBounds (230, y1, kw, kh);
    lowXover.setBounds (24, y1 + kh + 2, kw - 4, 28);
    toneXover.setBounds (128, y1 + kh + 2, kw - 4, 28);
    sauceType.setBounds (236, y1 + kh + 8, kw - 12, 22);
    monoBass.setBounds (56, y1 + 150, kw, kh);
    bassEnhance.setBounds (190, y1 + 150, kw, kh);

    // centro: maximizar
    maximize.setBounds (352, 350, 176, 186);
    character.setBounds (336, 540, 74, 92);
    ceiling.setBounds (470, 540, 74, 92);
    autoTrimButton.setBounds (410, 580, 60, 22);
    modeBox.setBounds (350, 636, 180, 26);

    // derecha: in / out / mix / estéreo
    inKnob.setBounds (548, y1, kw, kh);
    outKnob.setBounds (652, y1, kw, kh);
    mixKnob.setBounds (756, y1, kw, kh);
    optimizeButton.setBounds (556, y1 + kh + 6, kw - 16, 22);
    linkButton.setBounds (660, y1 + kh + 6, kw - 16, 22);
    deltaButton.setBounds (764, y1 + kh + 6, kw - 16, 22);
    balance.setBounds (600, y1 + 150, kw, kh);
    stereoEnhance.setBounds (724, y1 + 150, kw + 10, kh);

    // panel de medidores
    auto mp = meterPanel.reduced (12, 10);
    mp.removeFromTop (48);
    auto meters = mp.removeFromTop (372);
    meters.removeFromLeft (24);
    meterArea = meters.withTrimmedLeft (0);
    const int colW = meters.getWidth() / 4;
    for (auto* m : std::initializer_list<juce::Component*> { &inMeter, &grMeter, &peakMeter, &lufsMeter })
        m->setBounds (meters.removeFromLeft (colW).reduced (12, 0));
    lufsModeButton.setBounds (lufsMeter.getX() - 2, lufsMeter.getBottom() + 6, lufsMeter.getWidth() + 4, 20);

    mp.removeFromTop (48);
    targetBox.setBounds (mp.removeFromTop (26).reduced (20, 0));
    mp.removeFromTop (8);
    auto row = mp.removeFromTop (28).reduced (20, 0);
    resetLufsButton.setBounds (row.removeFromRight (70));
    row.removeFromRight (8);
    matchButton.setBounds (row);
}
