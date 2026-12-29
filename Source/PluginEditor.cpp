#include "PluginEditor.h"

ModeTrackEditor::ModeTrackEditor (ModeTrackProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      mix       (p.apvts, "mix",       { 82, 264, 300, 300 },  { 162, 588, 138, 52 }, 36),
      attack    (p.apvts, "attack",    { 416, 718, 120, 110 }, { 400, 814, 152, 44 }, 29),
      release   (p.apvts, "release",   { 642, 718, 120, 110 }, { 626, 814, 152, 44 }, 29),
      threshold (p.apvts, "threshold", { 868, 718, 120, 110 }, { 850, 814, 156, 44 }, 29),
      slope     (p.apvts, "slope",     { 1234, 504, 120, 110 },{ 1245, 601, 102, 44 }, 29),
      freq      (p.apvts, "freq",      { 1372, 504, 120, 110 },{ 1376, 601, 106, 44 }, 29),
      curveView (p)
{
    setLookAndFeel (&look);
    canvas.setBounds (0, 0, 1536, 1024);
    addAndMakeVisible (canvas);
    background.setBounds (canvas.getBounds());
    canvas.addAndMakeVisible (background);
    for (auto* k : { &mix, &attack, &release, &threshold, &slope, &freq })
        canvas.addAndMakeVisible (k);

    curveView.setBounds (434, 240, 780, 404);
    canvas.addAndMakeVisible (curveView);
    meters.setBounds (1408, 686, 78, 174);
    canvas.addAndMakeVisible (meters);

    auto add = [this] (mt::Pill& b, juce::Rectangle<int> r, mt::Pill::Icon icon, const juce::String& label,
                       const juce::String& tip, std::function<void()> click)
    {
        b.setBounds (r);
        b.icon = icon;
        b.setButtonText (label);
        b.setTitle (label.isNotEmpty() ? label : tip);
        b.setTooltip (tip);
        b.onClick = std::move (click);
        canvas.addAndMakeVisible (b);
    };

    add (presetBox, { 730, 129, 268, 62 }, mt::Pill::dropdown, proc.getPresetName(), "Choose a preset", [this] { showPresetMenu(); });
    add (prev, { 1008, 129, 54, 62 },  mt::Pill::left,   {}, "Previous preset", [this] { proc.stepPreset (-1); });
    add (next, { 1060, 129, 54, 62 },  mt::Pill::right,  {}, "Next preset",     [this] { proc.stepPreset (1); });
    add (save, { 1127, 129, 66, 62 },  mt::Pill::disk,   {}, "Save preset",     [this] { savePreset(); });
    add (open, { 1204, 129, 66, 62 },  mt::Pill::folder, {}, "Open preset file",[this] { openPreset(); });
    add (gear, { 1281, 129, 66, 62 },  mt::Pill::cog,    {}, "Settings",        [this] { showSettings(); });

    add (splitOn, { 104, 750, 100, 62 }, mt::Pill::none, "ON", "Duck one band only, split at FREQ", [] {});
    add (band, { 214, 750, 96, 62 }, mt::Pill::lowBand, {}, "Which band is ducked: low or high", [] {});

    const char* modeNames[] = { "Sidechain", "MIDI", "Audio" };
    const char* modeTips[] = { "Curve follows the DAW tempo", "Each MIDI note fires the curve",
                               "The sidechain input fires the curve above THRESHOLD" };
    const char* ratioNames[] = { "1/1", "1/2", "1/4" };
    for (int i = 0; i < 3; ++i)
    {
        add (modes[i], { 1260, 274 + 55 * i, 200, 52 }, mt::Pill::none, modeNames[i], modeTips[i],
             [this, i] { modeAtt->setValueAsCompleteGesture ((float) i); });
        add (ratios[i], { 1086 + 90 * i, 747, 86, 62 }, mt::Pill::none, ratioNames[i], "Length of one curve cycle",
             [this, i] { ratioAtt->setValueAsCompleteGesture ((float) i); });
    }

    auto& s = proc.apvts;
    splitAtt = std::make_unique<juce::ParameterAttachment> (*s.getParameter ("split"), [this] (float v)
    {
        splitOn.setToggleState (v > 0.5f, juce::dontSendNotification);
        splitOn.setButtonText (v > 0.5f ? "ON" : "OFF");
        updateDimming();
    });
    splitOn.onClick = [this] { splitAtt->setValueAsCompleteGesture (splitOn.getToggleState() ? 0.0f : 1.0f); };
    bandAtt = std::make_unique<juce::ParameterAttachment> (*s.getParameter ("duckhigh"), [this] (float v)
    {
        band.setToggleState (false, juce::dontSendNotification);
        band.icon = v > 0.5f ? mt::Pill::highBand : mt::Pill::lowBand;
        band.repaint();
    });
    band.onClick = [this] { bandAtt->setValueAsCompleteGesture (band.icon == mt::Pill::highBand ? 0.0f : 1.0f); };
    modeAtt = std::make_unique<juce::ParameterAttachment> (*s.getParameter ("mode"), [this] (float v)
    {
        for (int i = 0; i < 3; ++i) modes[i].setToggleState (i == juce::roundToInt (v), juce::dontSendNotification);
        updateDimming();
        curveView.refresh (curveView.phase, true);
    });
    ratioAtt = std::make_unique<juce::ParameterAttachment> (*s.getParameter ("ratio"), [this] (float v)
    {
        for (int i = 0; i < 3; ++i) ratios[i].setToggleState (i == juce::roundToInt (v), juce::dontSendNotification);
    });
    for (auto* a : { splitAtt.get(), bandAtt.get(), modeAtt.get(), ratioAtt.get() })
        a->sendInitialUpdate();

    const int w = proc.uiWidth;
    setResizable (true, true);
    setResizeLimits (768, 512, 2304, 1536);
    getConstrainer()->setFixedAspectRatio (1.5);
    setSize (w, juce::roundToInt (w / 1.5));
    startTimerHz (30);
}

ModeTrackEditor::~ModeTrackEditor() { setLookAndFeel (nullptr); }

void ModeTrackEditor::resized()
{
    // Uniform scale, centred: nothing is ever stretched, even if a host ignores the aspect ratio.
    const float scale = juce::jmin ((float) getWidth() / 1536.0f, (float) getHeight() / 1024.0f);
    canvas.setTransform (juce::AffineTransform::scale (scale).translated (
        ((float) getWidth() - 1536.0f * scale) * 0.5f, ((float) getHeight() - 1024.0f * scale) * 0.5f));
    proc.uiWidth = getWidth();
}

// Controls that have no effect in the current state are dimmed.
void ModeTrackEditor::updateDimming()
{
    const auto on = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const bool split = on ("split") > 0.5f;
    freq.slider.setEnabled (split);      freq.setAlpha (split ? 1.0f : 0.45f);
    band.setEnabled (split);             band.setAlpha (split ? 1.0f : 0.45f);
    const bool audio = juce::roundToInt (on ("mode")) == mt::modeAudio;
    threshold.slider.setEnabled (audio); threshold.setAlpha (audio ? 1.0f : 0.6f);
}

void ModeTrackEditor::timerCallback()
{
    meters.push (proc.meterIn.exchange (0), proc.meterOut.exchange (0));
    if (presetBox.getButtonText() != proc.getPresetName())
        presetBox.setButtonText (proc.getPresetName());
    const float slopeNow = proc.apvts.getRawParameterValue ("slope")->load();
    const bool slopeChanged = slopeNow != lastSlope;
    lastSlope = slopeNow;
    curveView.refresh (proc.uiPhase.load(), slopeChanged);
}

void ModeTrackEditor::showPresetMenu()
{
    juce::PopupMenu m;
    juce::String category;
    juce::PopupMenu sub;
    const auto current = proc.getPresetName();
    for (int i = 0; i < mt::numFactoryPresets; ++i)
    {
        const auto& p = mt::factoryPresets[i];
        if (category != p.category)
        {
            if (category.isNotEmpty()) m.addSubMenu (category, sub);
            sub.clear();
            category = p.category;
        }
        sub.addItem (i + 1, p.name, true, current == p.name);
    }
    m.addSubMenu (category, sub);
    const auto user = proc.userPresets();
    juce::PopupMenu mine;
    for (int i = 0; i < user.size(); ++i)
        mine.addItem (1000 + i, user[i].getFileNameWithoutExtension(), true, current == user[i].getFileNameWithoutExtension());
    m.addSeparator();
    m.addSubMenu ("User", mine, ! user.isEmpty());

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetBox).withParentComponent (this),
        [safe = juce::Component::SafePointer<ModeTrackEditor> (this), user] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r >= 1000) safe->proc.loadPresetFile (user[r - 1000]);
            else safe->proc.loadFactoryPreset (r - 1);
        });
}

void ModeTrackEditor::savePreset()
{
    proc.userPresetFolder().createDirectory();
    chooser = std::make_unique<juce::FileChooser> ("Save preset", proc.userPresetFolder().getChildFile ("My preset.mtpreset"), "*.mtpreset");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
        [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f != juce::File() && ! proc.saveUserPreset (f.withFileExtension ("mtpreset")))
                juce::NativeMessageBox::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                    "Preset not saved", "Could not write the file. Choose a folder you can write to.");
        });
}

void ModeTrackEditor::openPreset()
{
    chooser = std::make_unique<juce::FileChooser> ("Open preset", proc.userPresetFolder(), "*.mtpreset");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f != juce::File() && ! proc.loadPresetFile (f))
                juce::NativeMessageBox::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                    "Preset not loaded", "This is not a ModeTrack Sidechain preset.");
        });
}

void ModeTrackEditor::showSettings()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Window size");
    const int sizes[] = { 768, 960, 1152, 1536, 1920 };
    for (int i = 0; i < 5; ++i)
        m.addItem (i + 1, juce::String (sizes[i] * 100 / 1536) + "%", true, getWidth() == sizes[i]);
    m.addSeparator();
    const auto name = proc.getPresetName();
    const auto file = proc.userPresetFolder().getChildFile (name + ".mtpreset");
    m.addItem (10, "Delete user preset \"" + name + "\"", file.existsAsFile());
    m.addItem (11, "Show preset folder");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (gear).withParentComponent (this),
        [safe = juce::Component::SafePointer<ModeTrackEditor> (this), file] (int r)
        {
            if (safe == nullptr) return;
            const int w[] = { 768, 960, 1152, 1536, 1920 };
            if (r >= 1 && r <= 5) safe->setSize (w[r - 1], w[r - 1] * 2 / 3);
            if (r == 10 && file.deleteFile()) safe->proc.setPresetName ("Custom Curve");
            if (r == 11) { safe->proc.userPresetFolder().createDirectory(); safe->proc.userPresetFolder().revealToUser(); }
        });
}
