#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>
#include <cstdlib>
#include <new>

static thread_local bool counting = false; // only the thread running processBlock
static std::atomic<int> allocations { 0 };
void* operator new (std::size_t n) { if (counting) { ++allocations; if (std::getenv ("MT_TRAP")) std::abort(); } if (auto* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

static int failures = 0;
#define CHECK(cond, name) do { const bool ok_ = (cond); std::printf ("%s  %s\n", ok_ ? "PASS" : "FAIL", name); if (! ok_) ++failures; } while (false)

struct Head : juce::AudioPlayHead
{
    double ppq = 0, bpm = 120;
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (playing); return i;
    }
};

constexpr double sr = 48000;

static void set (ModeTrackProcessor& p, const char* id, float v)
{
    auto* q = p.apvts.getParameter (id);
    q->setValueNotifyingHost (q->convertTo0to1 (v));
}

// Renders `seconds` of a sine; optional 30 ms sidechain burst or MIDI note at `hitAt` seconds.
static std::vector<float> render (ModeTrackProcessor& p, double seconds, float hz, int block = 256,
                                  double hitAt = -1, bool midiHit = false, float hitLevel = 0.8f,
                                  std::function<void (int)> automate = {}, double bpm = 120)
{
    Head head; head.bpm = bpm;
    p.setPlayHead (&head);
    p.enableAllBuses();
    p.setRateAndBufferSizeDetails (sr, block);
    p.prepareToPlay (sr, block);
    juce::AudioBuffer<float> b (p.getTotalNumInputChannels(), block);
    juce::MidiBuffer midi;
    const int total = (int) (seconds * sr), hit = hitAt < 0 ? -1000000 : (int) (hitAt * sr);
    std::vector<float> out;
    out.reserve ((size_t) (total + block));
    for (int pos = 0, count = 0; pos < total; pos += block, ++count)
    {
        b.clear(); midi.clear();
        for (int i = 0; i < block; ++i)
        {
            const float x = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (pos + i) / sr);
            b.setSample (0, i, x); b.setSample (1, i, x);
            if (! midiHit && pos + i >= hit && pos + i < hit + 1440 && b.getNumChannels() > 2)
                b.setSample (2, i, hitLevel);
        }
        if (midiHit && hit >= pos && hit < pos + block)
            midi.addEvent (juce::MidiMessage::noteOn (1, 36, 0.9f), hit - pos);
        if (automate) automate (count);
        head.ppq = pos / sr * bpm / 60.0;
        counting = true;
        p.processBlock (b, midi);
        counting = false;
        for (int i = 0; i < block; ++i) out.push_back (b.getSample (0, i));
    }
    p.setPlayHead (nullptr);
    return out;
}

static float peak (const std::vector<float>& v, double from, double to)
{
    float m = 0;
    for (auto i = (size_t) (from * sr); i < std::min (v.size(), (size_t) (to * sr)); ++i)
        m = std::max (m, std::abs (v[i]));
    return m;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    {
        ModeTrackProcessor p;
        set (p, "split", 0); set (p, "mix", 0);
        auto out = render (p, 1.0, 1000);
        float err = 0;
        for (size_t i = 0; i < out.size(); ++i)
            err = std::max (err, std::abs (out[i] - 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 1000 * (double) i / sr)));
        CHECK (err < 1.0e-6f, "mix 0%, split off: output equals input");

        set (p, "split", 1);
        CHECK (std::abs (peak (render (p, 1.0, 120), 0.5, 1.0) - 0.5f) < 0.01f, "mix 0%, split on: flat at the crossover");
    }
    {
        ModeTrackProcessor p;
        set (p, "split", 0); set (p, "mix", 100); set (p, "release", 5);
        auto out = render (p, 2.0, 1000);
        CHECK (peak (out, 1.000, 1.010) < 0.11f, "sync: deepest point lands on the cycle start (1/2 at 120 BPM)");
        CHECK (peak (out, 1.480, 1.520) > 0.48f, "sync: full level half a cycle later");
        set (p, "ratio", 2);
        out = render (p, 2.0, 1000);
        CHECK (peak (out, 0.500, 0.505) < 0.11f && peak (out, 0.24, 0.26) > 0.48f, "ratio 1/4: ducks every beat");
        out = render (p, 2.0, 1000, 256, -1, false, 0.8f, {}, 90);
        CHECK (peak (out, 60.0 / 90, 60.0 / 90 + 0.005) < 0.11f, "follows host tempo (90 BPM)");
    }
    {
        ModeTrackProcessor p;
        set (p, "split", 0); set (p, "mix", 100); set (p, "release", 5); set (p, "mode", 1);
        auto out = render (p, 1.5, 1000, 256, 0.3, true);
        CHECK (peak (out, 0.1, 0.29) > 0.49f, "MIDI: no ducking before the note");
        CHECK (peak (out, 0.302, 0.308) < 0.12f, "MIDI: note ducks at its sample position");
        CHECK (peak (out, 1.0, 1.4) > 0.49f, "MIDI: recovers and holds");
    }
    {
        ModeTrackProcessor p;
        set (p, "split", 0); set (p, "mix", 100); set (p, "release", 5); set (p, "mode", 2);
        CHECK (peak (render (p, 1.0, 1000, 256, 0.3), 0.302, 0.308) < 0.12f, "Audio: sidechain above threshold ducks");
        set (p, "threshold", -6);
        CHECK (peak (render (p, 1.0, 1000, 256, 0.3, false, 0.1f), 0.3, 0.4) > 0.49f, "Audio: below threshold does nothing");
    }
    {
        ModeTrackProcessor p;
        set (p, "mix", 100); set (p, "release", 5); set (p, "freq", 200);
        CHECK (peak (render (p, 2.0, 40), 0.990, 1.010) < 0.15f, "band split: 40 Hz is ducked");
        CHECK (peak (render (p, 2.0, 5000), 1.000, 1.010) > 0.48f, "band split: 5 kHz is left alone");
        set (p, "duckhigh", 1);
        CHECK (peak (render (p, 2.0, 5000), 1.000, 1.010) < 0.12f, "duck high band: 5 kHz is ducked");
    }
    {
        ModeTrackProcessor p;
        juce::Random r (1);
        const char* ids[] = { "mix", "attack", "release", "slope", "freq", "split", "duckhigh", "ratio", "mode" };
        auto out = render (p, 4.0, 100, 64, -1, false, 0.8f, [&] (int n)
        {
            if (n % 20 == 0) p.apvts.getParameter (ids[r.nextInt (9)])->setValueNotifyingHost (r.nextFloat());
        });
        float step = 0; bool finite = true;
        for (size_t i = 1; i < out.size(); ++i) { finite = finite && std::isfinite (out[i]); step = std::max (step, std::abs (out[i] - out[i - 1])); }
        CHECK (finite && peak (out, 0, 4) < 1.0f, "random automation: finite and bounded");
        std::printf ("      largest sample-to-sample step: %.4f (clean sine: %.4f)\n", step, 0.5 * juce::MathConstants<double>::twoPi * 100 / sr);
        CHECK (step < 0.04f, "random automation: no clicks");
        for (int block : { 1, 17, 4096 }) CHECK (peak (render (p, 0.2, 100, block), 0, 0.2) < 1.0f, "unusual block size");
    }
    {
        ModeTrackProcessor a, b;
        a.loadFactoryPreset (11);
        set (a, "mode", 1); a.uiWidth = 960;
        juce::MemoryBlock mb; a.getStateInformation (mb);
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        CHECK (b.getPresetName() == "808 Separation" && b.uiWidth == 960
                   && ModeTrackProcessor::curveToString (a.getCurve()) == ModeTrackProcessor::curveToString (b.getCurve()), "state: name, size and curve restored");
        bool same = true;
        for (int i = 0; i < a.getParameters().size(); ++i)
            same = same && std::abs (a.getParameters()[i]->getValue() - b.getParameters()[i]->getValue()) < 1.0e-5f;
        CHECK (same, "state: all parameters restored");
        b.setStateInformation ("garbage", 7);
        CHECK (b.getPresetName() == "808 Separation", "state: corrupt data is ignored");

        const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("mt-test.mtpreset");
        CHECK (a.saveUserPreset (f), "user preset: save");
        b.loadFactoryPreset (0); b.uiWidth = 1500;
        CHECK (b.loadPresetFile (f) && b.getPresetName() == "mt-test" && b.uiWidth == 1500, "user preset: load keeps window size");
        CHECK (f.deleteFile(), "user preset: delete");

        bool allOk = true;
        for (int i = 0; i < mt::numFactoryPresets; ++i)
        {
            a.loadFactoryPreset (i);
            const auto& q = mt::factoryPresets[i];
            auto v = [&a] (const char* id) { return a.apvts.getRawParameterValue (id)->load(); };
            allOk = allOk && std::abs (v ("mix") - q.mix) < 0.01f && std::abs (v ("release") - q.release) < 0.1f
                    && std::abs (v ("freq") - q.freq) < 0.1f && ModeTrackProcessor::curveFromString (q.curve).n >= 2;
        }
        CHECK (allOk, "all factory presets apply their values");
    }
    CHECK (allocations == 0, "no heap allocation inside processBlock");
    {
        ModeTrackProcessor p;
        render (p, 0.1, 100);
        const auto t = juce::Time::getMillisecondCounterHiRes();
        render (p, 60.0, 100, 256);
        const double pct = (juce::Time::getMillisecondCounterHiRes() - t) / 600.0;
        std::printf ("      CPU: %.2f %% of one core (stereo, 48 kHz, includes test signal)\n", pct);
    }

    if (argc > 1) // screenshots of the real editor
    {
        const juce::File dir (argv[1]);
        dir.createDirectory();
        ModeTrackProcessor p;
        render (p, 0.4, 100);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        for (int w : { 768, 1536, 2304 })
        {
            e->setSize (w, w * 2 / 3);
            p.meterIn = 0.5f; p.meterOut = 0.3f;
            juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
            auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 1.0f);
            auto f = dir.getChildFile ("ui-" + juce::String (w) + ".png");
            f.deleteFile();
            juce::FileOutputStream os (f);
            juce::PNGImageFormat().writeImageToStream (img, os);
        }
    }
    std::printf (failures ? "\n%d FAILED\n" : "\nALL PASSED\n", failures);
    return failures ? 1 : 0;
}
