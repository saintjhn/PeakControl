#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class PeakControl_VST3AudioProcessorEditor : public juce::AudioProcessorEditor,
                                            private juce::Timer
{
public:
    explicit PeakControl_VST3AudioProcessorEditor (PeakControl_VST3AudioProcessor&);
    ~PeakControl_VST3AudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintTransferCurve (juce::Graphics&) const;

    const std::atomic<float>& inputGain;
    const std::atomic<float>& ceiling;
    const std::atomic<float>& mode;

    float shownGain = 0.0f;
    float shownCeiling = 0.0f;
    bool shownHardMode = false;

    juce::Rectangle<int> graph;
    juce::Slider threshold, post;
    juce::ComboBox modeSelector, oversamplingSelector;
    juce::Label thresholdLabel, postLabel, modeLabel, oversamplingLabel;

    juce::AudioProcessorValueTreeState::SliderAttachment thresholdAttachment;
    juce::AudioProcessorValueTreeState::SliderAttachment postAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> oversamplingAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PeakControl_VST3AudioProcessorEditor)
};
