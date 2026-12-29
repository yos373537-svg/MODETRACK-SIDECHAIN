#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Curve.h"

namespace mt {

enum Mode { modeSync = 0, modeMidi = 1, modeAudio = 2 };

struct Settings
{
    float mix = 0.75f, attackMs = 0.1f, releaseMs = 250.0f, slope = 0.5f,
          freq = 120.0f, thresholdDb = -24.0f;
    double cycleBeats = 2.0;
    bool split = true, duckHigh = false;
    int mode = modeSync;
};

class Engine
{
public:
    void prepare (double sampleRate, int numChannels, const Settings& s)
    {
        sr = sampleRate;
        channels = juce::jlimit (1, 2, numChannels);
        xover.prepare ({ sr, 512u, (juce::uint32) channels });
        for (auto* v : { &mix, &slope, &splitAmt, &highAmt })
            v->reset (sr, 0.02);
        freq.reset (sr, 0.05);
        mix.setCurrentAndTargetValue (s.mix);
        slope.setCurrentAndTargetValue (s.slope);
        splitAmt.setCurrentAndTargetValue (s.split ? 1.0f : 0.0f);
        highAmt.setCurrentAndTargetValue (s.duckHigh ? 1.0f : 0.0f);
        freq.setCurrentAndTargetValue (clampFreq (s.freq));
        xover.setCutoffFrequency (freq.getCurrentValue());
        detectorDecay = (float) std::exp (-1.0 / (0.010 * sr));
        reset();
    }

    void reset()
    {
        xover.reset();
        gain = 1.0f;
        detector = 0.0f;
        armed = true;
        holdoff = 0;
        oneShot = -1.0;
        freeBeats = 0.0;
        counter = 0;
    }

    // Call once per block, before the per-sample calls.
    void update (const Settings& s, double bpm, bool playing, double ppq) noexcept
    {
        set = s;
        beatsPerSample = bpm / 60.0 / sr;
        mix.setTargetValue (s.mix);
        slope.setTargetValue (s.slope);
        splitAmt.setTargetValue (s.split ? 1.0f : 0.0f);
        highAmt.setTargetValue (s.duckHigh ? 1.0f : 0.0f);
        freq.setTargetValue (clampFreq (s.freq));
        attackCoef = coef (s.attackMs);
        releaseCoef = coef (s.releaseMs);
        threshold = juce::Decibels::decibelsToGain (s.thresholdDb);
        if (playing) freeBeats = ppq; // locked to the host; free-runs when stopped
    }

    void trigger() noexcept { oneShot = 0.0; }

    // Audio mode: feed the sidechain peak of the current sample.
    void detect (float level) noexcept
    {
        detector = std::max (level, detector * detectorDecay);
        if (holdoff > 0) --holdoff;
        if (armed && holdoff == 0 && detector >= threshold)
        {
            trigger();
            armed = false;
            holdoff = (int) (0.05 * sr);
        }
        else if (detector < threshold * 0.7f)
            armed = true;
    }

    // Processes one frame in place and returns the applied (smoothed) gain.
    float process (float* frame, const Curve& curve) noexcept
    {
        const float sl = slope.getNextValue();
        const float anchor = curve.anchor();
        float target = 1.0f;
        float position = -1.0f;

        if (set.mode == modeSync)
        {
            double ph = freeBeats / set.cycleBeats + anchor;
            ph -= std::floor (ph);
            position = (float) ph;
            target = curve.valueAt (position, sl);
        }
        else if (oneShot >= 0.0)
        {
            position = (float) std::min (1.0, anchor + oneShot / set.cycleBeats);
            target = curve.valueAt (position, sl);
            if (position < 1.0f) oneShot += beatsPerSample;
        }
        freeBeats += beatsPerSample;
        phase = position;

        const float wanted = 1.0f - mix.getNextValue() * (1.0f - target);
        const float c = wanted < gain ? attackCoef : releaseCoef;
        gain = wanted + c * (gain - wanted);

        const float f = freq.getNextValue();
        if (freq.isSmoothing() && (++counter & 15) == 0) xover.setCutoffFrequency (f);
        else if (! freq.isSmoothing() && xover.getCutoffFrequency() != f) xover.setCutoffFrequency (f);

        const float split = splitAmt.getNextValue();
        const float high = highAmt.getNextValue();

        for (int ch = 0; ch < channels; ++ch)
        {
            const float in = frame[ch];
            float lo = 0, hi = 0;
            xover.processSample (ch, in, lo, hi); // always running, so switching is clean
            const float banded = lo * (gain + (1.0f - gain) * high)
                               + hi * (1.0f + (gain - 1.0f) * high);
            const float full = in * gain;
            frame[ch] = full + (banded - full) * split;
        }
        return gain;
    }

    void endBlock() noexcept { xover.snapToZero(); }
    float currentPhase() const noexcept { return phase; }

private:
    float clampFreq (float f) const noexcept { return juce::jlimit (20.0f, (float) (sr * 0.45), f); }
    float coef (float ms) const noexcept
    {
        // the given time reaches about 99 % of the move; the 2.5 ms floor avoids clicks
        const double tau = std::max (2.5f, ms) * 0.001 / 5.0;
        return (float) std::exp (-1.0 / (tau * sr));
    }

    juce::dsp::LinkwitzRileyFilter<float> xover;
    juce::SmoothedValue<float> mix, slope, splitAmt, highAmt;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> freq;
    Settings set;
    double sr = 44100, beatsPerSample = 0, freeBeats = 0, oneShot = -1;
    float gain = 1, detector = 0, detectorDecay = 0, threshold = 0.06f,
          attackCoef = 0, releaseCoef = 0, phase = -1;
    int channels = 2, holdoff = 0, counter = 0;
    bool armed = true;
};

} // namespace mt
