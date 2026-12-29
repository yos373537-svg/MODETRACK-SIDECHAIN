#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout ModeTrackProcessor::layout()
{
    APVTS::ParameterLayout l;
    auto num = [&l] (const char* id, const char* name, juce::NormalisableRange<float> r, float def,
                     std::function<juce::String (float)> text)
    {
        auto attr = juce::AudioParameterFloatAttributes()
                        .withStringFromValueFunction ([text] (float v, int) { return text (v); })
                        .withValueFromStringFunction ([] (const juce::String& s)
                        {
                            const float v = s.getFloatValue();
                            return s.containsIgnoreCase ("khz") ? v * 1000.0f : v;
                        });
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def, attr));
    };
    auto skewed = [] (float lo, float hi, float centre)
    {
        juce::NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    };
    auto percent = [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; };
    auto ms = [] (float v) { return (v < 10 ? juce::String (v, 2) : juce::String (juce::roundToInt (v))) + " ms"; };

    num ("mix",       "Mix",       { 0, 100 },               75,    percent);
    num ("attack",    "Attack",    skewed (0.1f, 100, 10),   0.1f,  ms);
    num ("release",   "Release",   skewed (5, 1000, 150),    250,   ms);
    num ("slope",     "Slope",     { 0, 100 },               50,    percent);
    num ("freq",      "Frequency", skewed (20, 2000, 200),   120,   [] (float v) { return juce::String (juce::roundToInt (v)) + " Hz"; });
    num ("threshold", "Threshold", { -60, 0 },               -24,   [] (float v) { return juce::String (v, 1) + " dB"; });

    auto choice = [&l] (const char* id, const char* name, juce::StringArray c, int def)
    { l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, c, def)); };
    choice ("ratio", "Ratio", { "1/1", "1/2", "1/4" }, 1);
    choice ("mode",  "Mode",  { "Sidechain", "MIDI", "Audio" }, 0);
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "split", 1 }, "Band Split", true));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "duckhigh", 1 }, "Duck High Band", false));
    return l;
}

ModeTrackProcessor::ModeTrackProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "ModeTrack", layout())
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pMix = get ("mix");         pAttack = get ("attack"); pRelease = get ("release");
    pSlope = get ("slope");     pFreq = get ("freq");     pThresh = get ("threshold");
    pRatio = get ("ratio");     pSplit = get ("split");   pHigh = get ("duckhigh");
    pMode = get ("mode");
}

mt::Settings ModeTrackProcessor::readSettings() const
{
    mt::Settings s;
    s.mix = pMix->load() * 0.01f;
    s.attackMs = pAttack->load();
    s.releaseMs = pRelease->load();
    s.slope = pSlope->load() * 0.01f;
    s.freq = pFreq->load();
    s.thresholdDb = pThresh->load();
    const int r = juce::roundToInt (pRatio->load());
    s.cycleBeats = r == 0 ? 4.0 : r == 1 ? 2.0 : 1.0;
    s.split = pSplit->load() > 0.5f;
    s.duckHigh = pHigh->load() > 0.5f;
    s.mode = juce::roundToInt (pMode->load());
    return s;
}

void ModeTrackProcessor::prepareToPlay (double sr, int)
{
    engine.prepare (sr, getMainBusNumOutputChannels(), readSettings());
    const juce::SpinLock::ScopedLockType sl (curveLock);
    audioCurve = curve;
}

bool ModeTrackProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    const auto main = b.getMainOutputChannelSet();
    if (main != b.getMainInputChannelSet() || (main != mono && main != stereo))
        return false;
    if (b.inputBuses.size() > 1)
    {
        const auto sc = b.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != mono && sc != stereo)
            return false;
    }
    return true;
}

void ModeTrackProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();

    {
        const juce::SpinLock::ScopedTryLockType sl (curveLock);
        if (sl.isLocked()) audioCurve = curve;
    }

    bool playing = false;
    double ppq = 0.0;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            if (auto b = pos->getBpm(); b && *b > 1.0) lastBpm = *b;
            if (auto q = pos->getPpqPosition()) { ppq = *q; playing = pos->getIsPlaying(); }
        }

    const auto settings = readSettings();
    engine.update (settings, lastBpm, playing, ppq);

    auto main = getBusBuffer (buffer, false, 0);
    const int channels = juce::jmin (2, main.getNumChannels());
    const bool hasSidechain = getBusCount (true) > 1 && getChannelCountOfBus (true, 1) > 0;
    auto side = hasSidechain ? getBusBuffer (buffer, true, 1) : juce::AudioBuffer<float>();

    auto event = midi.cbegin();
    float peakIn = 0, peakOut = 0, frame[2] = {};

    for (int i = 0; i < numSamples; ++i)
    {
        for (; event != midi.cend() && (*event).samplePosition <= i; ++event)
        {
            const auto m = *event;
            // check raw bytes: building a MidiMessage can allocate for SysEx
            if (settings.mode == mt::modeMidi && m.numBytes == 3
                && (m.data[0] & 0xf0) == 0x90 && m.data[2] > 0)
                engine.trigger();
        }

        if (settings.mode == mt::modeAudio)
        {
            float level = 0;
            for (int ch = 0; ch < side.getNumChannels(); ++ch)
                level = juce::jmax (level, std::abs (side.getSample (ch, i)));
            engine.detect (level);
        }

        for (int ch = 0; ch < channels; ++ch)
        {
            float x = main.getSample (ch, i);
            if (! std::isfinite (x)) x = 0; // keep a bad upstream sample out of the filters
            frame[ch] = x;
            peakIn = juce::jmax (peakIn, std::abs (x));
        }

        engine.process (frame, audioCurve);

        for (int ch = 0; ch < channels; ++ch)
        {
            main.setSample (ch, i, frame[ch]);
            peakOut = juce::jmax (peakOut, std::abs (frame[ch]));
        }
    }

    engine.endBlock();
    meterIn = juce::jmax (meterIn.load(), peakIn);
    meterOut = juce::jmax (meterOut.load(), peakOut);
    uiPhase = engine.currentPhase();
}

mt::Curve ModeTrackProcessor::getCurve() const
{
    const juce::SpinLock::ScopedLockType sl (curveLock);
    return curve;
}

void ModeTrackProcessor::setCurve (mt::Curve c, bool notifyHost)
{
    c.sanitise();
    {
        const juce::SpinLock::ScopedLockType sl (curveLock);
        curve = c;
    }
    if (notifyHost)
        updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

juce::String ModeTrackProcessor::curveToString (const mt::Curve& c)
{
    juce::StringArray a;
    for (int i = 0; i < c.n; ++i)
        a.add (juce::String (c.p[(size_t) i].x, 4) + "," + juce::String (c.p[(size_t) i].y, 4));
    return a.joinIntoString (" ");
}

mt::Curve ModeTrackProcessor::curveFromString (const juce::String& s)
{
    auto tokens = juce::StringArray::fromTokens (s, " ", "");
    tokens.removeEmptyStrings();
    mt::Curve c;
    if (tokens.size() < 2) return c;
    c.n = juce::jmin (tokens.size(), mt::Curve::maxPoints);
    for (int i = 0; i < c.n; ++i)
        c.p[(size_t) i] = { tokens[i].upToFirstOccurrenceOf (",", false, false).getFloatValue(),
                            tokens[i].fromFirstOccurrenceOf (",", false, false).getFloatValue() };
    c.sanitise();
    return c;
}

void ModeTrackProcessor::setParam (const char* id, float value)
{
    auto* p = apvts.getParameter (id);
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (value));
    p->endChangeGesture();
}

void ModeTrackProcessor::loadFactoryPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, mt::numFactoryPresets)) return;
    const auto& p = mt::factoryPresets[index];
    setParam ("mix", p.mix);            setParam ("attack", p.attack);
    setParam ("release", p.release);    setParam ("slope", p.slope);
    setParam ("freq", p.freq);          setParam ("threshold", p.threshold);
    setParam ("ratio", (float) p.ratio);
    setParam ("split", p.split);        setParam ("duckhigh", p.high);
    setCurve (curveFromString (p.curve));
    setPresetName (p.name);
}

juce::String ModeTrackProcessor::getPresetName() const
{
    const juce::ScopedLock sl (nameLock);
    return presetName;
}

void ModeTrackProcessor::setPresetName (const juce::String& n)
{
    const juce::ScopedLock sl (nameLock);
    presetName = n;
}

juce::File ModeTrackProcessor::userPresetFolder() const
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    dir = dir.getChildFile ("Application Support");
   #endif
    return dir.getChildFile ("ModeTrack/Sidechain/Presets");
}

juce::Array<juce::File> ModeTrackProcessor::userPresets() const
{
    auto files = userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.mtpreset");
    files.sort();
    return files;
}

void ModeTrackProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("version", 1, nullptr);
    state.setProperty ("curve", curveToString (getCurve()), nullptr);
    state.setProperty ("preset", getPresetName(), nullptr);
    state.setProperty ("uiWidth", uiWidth.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void ModeTrackProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("ModeTrack")) return;
    auto state = juce::ValueTree::fromXml (*xml);
    apvts.replaceState (state);
    setCurve (curveFromString (state.getProperty ("curve").toString()), false);
    setPresetName (state.getProperty ("preset", "Classic Pump").toString());
    uiWidth = juce::jlimit (768, 2304, (int) state.getProperty ("uiWidth", 1152));
}

bool ModeTrackProcessor::saveUserPreset (const juce::File& file)
{
    juce::MemoryBlock mb;
    const auto previous = getPresetName();
    setPresetName (file.getFileNameWithoutExtension());
    getStateInformation (mb);
    auto xml = getXmlFromBinary (mb.getData(), (int) mb.getSize());
    const bool ok = xml != nullptr && file.getParentDirectory().createDirectory().wasOk() && xml->writeTo (file);
    if (! ok) setPresetName (previous);
    return ok;
}

bool ModeTrackProcessor::loadPresetFile (const juce::File& file)
{
    if (file.getSize() > 1 << 20) return false;
    auto xml = juce::parseXML (file);
    if (xml == nullptr || ! xml->hasTagName ("ModeTrack")) return false;
    const int width = uiWidth;
    juce::MemoryBlock mb;
    copyXmlToBinary (*xml, mb);
    setStateInformation (mb.getData(), (int) mb.getSize());
    uiWidth = width; // a preset must not resize the window
    setPresetName (file.getFileNameWithoutExtension());
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
    return true;
}

void ModeTrackProcessor::stepPreset (int delta)
{
    const auto user = userPresets();
    const int total = mt::numFactoryPresets + user.size();
    const auto name = getPresetName();
    int current = 0;
    for (int i = 0; i < total; ++i)
        if (name == (i < mt::numFactoryPresets ? juce::String (mt::factoryPresets[i].name)
                                               : user[i - mt::numFactoryPresets].getFileNameWithoutExtension()))
        { current = i; break; }
    const int next = ((current + delta) % total + total) % total;
    if (next < mt::numFactoryPresets) loadFactoryPreset (next);
    else loadPresetFile (user[next - mt::numFactoryPresets]);
}

juce::AudioProcessorEditor* ModeTrackProcessor::createEditor() { return new ModeTrackEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ModeTrackProcessor(); }
