#pragma once
#include "PluginProcessor.h"
#include "UI/Widgets.h"

class ModeTrackEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ModeTrackEditor (ModeTrackProcessor&);
    ~ModeTrackEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }
    void resized() override;

private:
    void timerCallback() override;
    void showPresetMenu();
    void savePreset();
    void openPreset();
    void showSettings();
    void updateDimming();

    ModeTrackProcessor& proc;
    mt::LookAndFeel look;
    float lastSlope = -1;

    // Everything lives on a 1536 x 1024 canvas that is scaled as one piece.
    juce::Component canvas;
    mt::Background background;
    mt::Knob mix, attack, release, threshold, slope, freq;
    mt::CurveView curveView;
    mt::Meters meters;
    mt::Pill presetBox, prev, next, save, open, gear, splitOn, band, modes[3], ratios[3];
    std::unique_ptr<juce::ParameterAttachment> splitAtt, bandAtt, modeAtt, ratioAtt;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tooltips { this, 600 };
};
