#include "PluginEditor.h"

namespace
{
const auto background = juce::Colour (0xff14181d);
const auto panel = juce::Colour (0xff1c2229);
const auto outline = juce::Colour (0xff394550);
const auto foreground = juce::Colour (0xffe6edf1);
const auto muted = juce::Colour (0xffaab8c2);
const auto accent = juce::Colour (0xff70dfc0);

constexpr float minimumDb = -48.0f;
constexpr float maximumDb = 6.0f;

float transferDb (float inputDb, float inputGainDb, float ceilingDb, bool hardMode)
{
    const auto xIn = inputDb + inputGainDb;
    if (hardMode)
        return juce::jmin (xIn, ceilingDb);

    // A rounded knee illustrates soft clipping in dB. The DSP uses tanh.
    constexpr float halfKneeDb = 3.0f;
    const auto start = ceilingDb - halfKneeDb;
    const auto end = ceilingDb + halfKneeDb;
    if (xIn <= start)
        return xIn;
    if (xIn >= end)
        return ceilingDb;

    const auto distance = xIn - start;
    return xIn - distance * distance / (4.0f * halfKneeDb);
}
}

PeakControl_VST3AudioProcessorEditor::PeakControl_VST3AudioProcessorEditor (
    PeakControl_VST3AudioProcessor& processor)
    : AudioProcessorEditor (&processor),
      inputGain (*processor.apvts.getRawParameterValue ("inputGain")),
      ceiling (*processor.apvts.getRawParameterValue ("ceiling")),
      mode (*processor.apvts.getRawParameterValue ("mode")),
      thresholdAttachment (processor.apvts, "inputGain", threshold),
      postAttachment (processor.apvts, "outputGain", post)
{
    const auto addLabel = [this] (juce::Label& label, const juce::String& text)
    {
        label.setText (text, juce::dontSendNotification);
        label.setColour (juce::Label::textColourId, muted);
        label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (label);
    };

    const auto addKnob = [this] (juce::Slider& knob, const juce::String& title)
    {
        knob.setTitle (title);
        knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 92, 24);
        knob.setColour (juce::Slider::rotarySliderFillColourId, accent);
        knob.setColour (juce::Slider::rotarySliderOutlineColourId, outline);
        knob.setColour (juce::Slider::thumbColourId, accent);
        knob.setColour (juce::Slider::textBoxTextColourId, foreground);
        knob.setColour (juce::Slider::textBoxBackgroundColourId, panel);
        knob.setColour (juce::Slider::textBoxOutlineColourId, outline);
        addAndMakeVisible (knob);
    };

    const auto addSelector = [this] (juce::ComboBox& selector, const juce::String& title,
                                     const juce::String& parameterID,
                                     juce::AudioProcessorValueTreeState& state)
    {
        selector.setTitle (title);
        selector.setJustificationType (juce::Justification::centred);
        selector.setColour (juce::ComboBox::backgroundColourId, panel);
        selector.setColour (juce::ComboBox::textColourId, foreground);
        selector.setColour (juce::ComboBox::outlineColourId, outline);
        selector.setColour (juce::ComboBox::arrowColourId, accent);
        const auto& parameter = static_cast<const juce::AudioParameterChoice&> (*state.getParameter (parameterID));
        selector.addItemList (parameter.choices, 1);
        addAndMakeVisible (selector);
    };

    addLabel (thresholdLabel, "THRES");
    addLabel (postLabel, "POST");
    addLabel (modeLabel, "MODE");
    addLabel (oversamplingLabel, "OVERSAMPLING");
    addKnob (threshold, "Threshold input gain");
    addKnob (post, "Post output gain");
    addSelector (modeSelector, "Clip mode", "mode", processor.apvts);
    addSelector (oversamplingSelector, "Oversampling", "oversampling", processor.apvts);

    modeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "mode", modeSelector);
    oversamplingAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "oversampling", oversamplingSelector);

    timerCallback();
    setSize (640, 396);
    startTimerHz (24);
}

PeakControl_VST3AudioProcessorEditor::~PeakControl_VST3AudioProcessorEditor()
{
    stopTimer();
}

void PeakControl_VST3AudioProcessorEditor::timerCallback()
{
    const auto gainDb = inputGain.load (std::memory_order_relaxed);
    const auto ceilingDb = ceiling.load (std::memory_order_relaxed);
    const auto hardMode = mode.load (std::memory_order_relaxed) > 0.5f;

    if (gainDb == shownGain && ceilingDb == shownCeiling && hardMode == shownHardMode)
        return;

    shownGain = gainDb;
    shownCeiling = ceilingDb;
    shownHardMode = hardMode;
    repaint (graph);
}

void PeakControl_VST3AudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (foreground);
    g.setFont (juce::FontOptions (25.0f, juce::Font::bold));
    g.drawText ("PeakControl", 24, 14, getWidth() - 48, 34, juce::Justification::centredLeft);
    paintTransferCurve (g);
}

void PeakControl_VST3AudioProcessorEditor::paintTransferCurve (juce::Graphics& g) const
{
    const auto card = graph.toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (card, 8.0f);

    auto plot = card.reduced (16.0f);
    g.setColour (muted);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("Clip output (dB, schematic)", plot.removeFromTop (18.0f), juce::Justification::centredLeft);
    g.drawText ("Input (dB)", plot.removeFromBottom (18.0f), juce::Justification::centredRight);
    plot.removeFromBottom (16.0f);
    plot.removeFromLeft (30.0f);
    plot.removeFromRight (6.0f);

    const auto xFor = [&] (float db) { return juce::jmap (db, minimumDb, maximumDb, plot.getX(), plot.getRight()); };
    const auto yFor = [&] (float db) { return juce::jmap (db, minimumDb, maximumDb, plot.getBottom(), plot.getY()); };

    for (const auto db : { -48, -36, -24, -12, 0 })
    {
        const auto x = xFor (static_cast<float> (db));
        const auto y = yFor (static_cast<float> (db));
        g.setColour (outline);
        g.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());
        g.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());
        g.setColour (muted);
        g.drawText (juce::String (db), x - 16.0f, plot.getBottom() + 2.0f, 32.0f, 14.0f,
                    juce::Justification::centred);
        g.drawText (juce::String (db), plot.getX() - 34.0f, y - 7.0f, 29.0f, 14.0f,
                    juce::Justification::centredRight);
    }

    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (plot.getSmallestIntegerContainer());
    g.setColour (muted.withAlpha (0.45f));
    const auto ceilingY = yFor (shownCeiling);
    g.drawHorizontalLine (juce::roundToInt (ceilingY), plot.getX(), plot.getRight());

    juce::Path curve;
    const auto width = juce::roundToInt (plot.getWidth());
    for (int pixel = 0; pixel <= width; ++pixel)
    {
        const auto db = juce::jmap (static_cast<float> (pixel) / static_cast<float> (width),
                                    minimumDb, maximumDb);
        const auto y = yFor (transferDb (db, shownGain, shownCeiling, shownHardMode));
        if (pixel == 0)
            curve.startNewSubPath (xFor (db), y);
        else
            curve.lineTo (xFor (db), y);
    }

    g.setColour (accent);
    g.strokePath (curve, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved));
}

void PeakControl_VST3AudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (24, 16);
    area.removeFromTop (38);
    graph = area.removeFromTop (206);
    area.removeFromTop (12);

    const auto columnWidth = area.getWidth() / 4;
    auto thresholdColumn = area.removeFromLeft (columnWidth).reduced (10, 0);
    auto postColumn = area.removeFromLeft (columnWidth).reduced (10, 0);
    auto modeColumn = area.removeFromLeft (columnWidth).reduced (10, 0);
    auto oversamplingColumn = area.reduced (10, 0);

    thresholdLabel.setBounds (thresholdColumn.removeFromTop (20));
    postLabel.setBounds (postColumn.removeFromTop (20));
    modeLabel.setBounds (modeColumn.removeFromTop (20));
    oversamplingLabel.setBounds (oversamplingColumn.removeFromTop (20));

    threshold.setBounds (thresholdColumn);
    post.setBounds (postColumn);
    modeSelector.setBounds (modeColumn.withSizeKeepingCentre (modeColumn.getWidth(), 30));
    oversamplingSelector.setBounds (oversamplingColumn.withSizeKeepingCentre (oversamplingColumn.getWidth(), 30));
}
