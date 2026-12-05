#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
class BrassiaAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit BrassiaAudioProcessorEditor (BrassiaAudioProcessor&);
    ~BrassiaAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label  label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void setupKnob (Knob& knob, const juce::String& paramId, const juce::String& labelText);

    BrassiaAudioProcessor& audioProcessor;

    juce::Label titleLabel;
    juce::Label subtitleLabel;

    Knob breathKnob, brassinessKnob, tightnessKnob, noiseKnob;
    Knob vibAmountKnob, vibRateKnob, masterKnob;

    juce::Label articulationLabel;
    juce::ComboBox articulationBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> articulationAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrassiaAudioProcessorEditor)
};
