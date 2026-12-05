#include "PluginEditor.h"

//==============================================================================
BrassiaAudioProcessorEditor::BrassiaAudioProcessorEditor (
    BrassiaAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    titleLabel.setText ("Brassia", juce::dontSendNotification);
    titleLabel.setFont (juce::Font (24.0f, juce::Font::bold));
    titleLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (titleLabel);

    subtitleLabel.setText ("Physical Modelling Brass - v0.1.0  |  Tp1 / Tp2 / Tb1 / Tb2",
                           juce::dontSendNotification);
    subtitleLabel.setFont (juce::Font (12.0f));
    subtitleLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (subtitleLabel);

    setupKnob (breathKnob,     "breath",     "Breath");
    setupKnob (brassinessKnob, "brassiness", "Brassiness");
    setupKnob (tightnessKnob,  "tightness",  "Tightness");
    setupKnob (noiseKnob,      "noise",      "Breath Noise");
    setupKnob (vibAmountKnob,  "vibAmount",  "Vibrato");
    setupKnob (vibRateKnob,    "vibRate",    "Vib Rate");
    setupKnob (masterKnob,     "master",     "Master");

    articulationLabel.setText ("Articulation", juce::dontSendNotification);
    articulationLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (articulationLabel);

    articulationBox.addItem ("Sustain", 1);
    articulationBox.addItem ("Stab", 2);
    addAndMakeVisible (articulationBox);
    articulationAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            audioProcessor.apvts, "articulation", articulationBox);

    setSize (560, 340);
}

BrassiaAudioProcessorEditor::~BrassiaAudioProcessorEditor() = default;

void BrassiaAudioProcessorEditor::setupKnob (Knob& knob,
                                                      const juce::String& paramId,
                                                      const juce::String& labelText)
{
    knob.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 16);
    addAndMakeVisible (knob.slider);

    knob.label.setText (labelText, juce::dontSendNotification);
    knob.label.setJustificationType (juce::Justification::centred);
    knob.label.setFont (juce::Font (12.0f));
    addAndMakeVisible (knob.label);

    knob.attachment =
        std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            audioProcessor.apvts, paramId, knob.slider);
}

//==============================================================================
void BrassiaAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff20242a));
    g.setColour (juce::Colour (0xffc9a227));
    g.fillRect (0, 0, getWidth(), 4);
}

void BrassiaAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (16);
    area.removeFromTop (6);
    titleLabel.setBounds (area.removeFromTop (32));
    subtitleLabel.setBounds (area.removeFromTop (20));
    area.removeFromTop (10);

    // Row 1: four knobs
    {
        auto row = area.removeFromTop (110);
        const int w = row.getWidth() / 4;
        Knob* knobs[] = { &breathKnob, &brassinessKnob, &tightnessKnob, &noiseKnob };
        for (auto* knob : knobs)
        {
            auto cell = row.removeFromLeft (w);
            knob->label.setBounds (cell.removeFromTop (16));
            knob->slider.setBounds (cell.reduced (8, 0));
        }
    }

    area.removeFromTop (8);

    // Row 2: three knobs + articulation selector
    {
        auto row = area.removeFromTop (110);
        const int w = row.getWidth() / 4;
        Knob* knobs[] = { &vibAmountKnob, &vibRateKnob, &masterKnob };
        for (auto* knob : knobs)
        {
            auto cell = row.removeFromLeft (w);
            knob->label.setBounds (cell.removeFromTop (16));
            knob->slider.setBounds (cell.reduced (8, 0));
        }

        auto cell = row;
        articulationLabel.setBounds (cell.removeFromTop (16));
        articulationBox.setBounds (cell.reduced (10, 22).withHeight (28));
    }
}
