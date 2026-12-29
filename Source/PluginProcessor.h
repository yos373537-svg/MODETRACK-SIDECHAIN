#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "DSP/Engine.h"
#include "Presets.h"

class ModeTrackProcessor : public juce::AudioProcessor
{
public:
    ModeTrackProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "ModeTrack Sidechain"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Curve (any non-audio thread)
    mt::Curve getCurve() const;
    void setCurve (mt::Curve, bool notifyHost = true);
    static juce::String curveToString (const mt::Curve&);
    static mt::Curve curveFromString (const juce::String&);

    // Presets (message thread)
    void loadFactoryPreset (int index);
    bool saveUserPreset (const juce::File&);
    bool loadPresetFile (const juce::File&);
    void stepPreset (int delta);
    juce::File userPresetFolder() const;
    juce::Array<juce::File> userPresets() const;
    juce::String getPresetName() const;
    void setPresetName (const juce::String&);

    juce::AudioProcessorValueTreeState apvts;

    // Audio -> UI
    std::atomic<float> meterIn { 0 }, meterOut { 0 }, uiPhase { -1 };
    std::atomic<int> uiWidth { 1152 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    mt::Settings readSettings() const;
    void setParam (const char* id, float value);

    mt::Engine engine;
    mt::Curve curve, audioCurve;           // shared copy and audio-thread copy
    mutable juce::SpinLock curveLock;      // audio thread only ever try-locks
    juce::String presetName { "Classic Pump" };
    mutable juce::CriticalSection nameLock;
    double lastBpm = 120.0;

    std::atomic<float>* pMix, *pAttack, *pRelease, *pSlope, *pFreq, *pThresh,
                      *pRatio, *pSplit, *pHigh, *pMode;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModeTrackProcessor)
};
