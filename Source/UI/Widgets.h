#pragma once
#include <BinaryData.h>
#include "../PluginProcessor.h"

namespace mt {

namespace col {
    const juce::Colour amber (0xffffa812), bright (0xffffd21a), orange (0xfff57c00),
                       text (0xfff1ece4), panel (0xff1a1816), deep (0xff0a0806), edge (0xff3a352f);
}

inline juce::Font font (float height, int style = 0) // 0 semibold, 1 bold, 2 bold italic
{
    static const juce::Typeface::Ptr faces[3] = {
        juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedSemiBold_ttf, BinaryData::BarlowSemiCondensedSemiBold_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedBold_ttf, BinaryData::BarlowSemiCondensedBold_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedBoldItalic_ttf, BinaryData::BarlowSemiCondensedBoldItalic_ttfSize) };
    return juce::Font (juce::FontOptions (faces[style]).withHeight (height));
}

inline void text (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, float h,
                  juce::Colour c = col::text, int style = 1,
                  juce::Justification j = juce::Justification::centred)
{
    g.setColour (c);
    g.setFont (font (h, style));
    g.drawText (s, r, j, false);
}

// The "M" monogram, drawn as a path inside r.
inline void drawM (juce::Graphics& g, juce::Rectangle<float> r)
{
    juce::Path m;
    m.startNewSubPath (0.00f, 1.0f);  m.lineTo (0.24f, 0.0f); m.lineTo (0.47f, 0.0f);
    m.lineTo (0.54f, 0.50f);          m.lineTo (0.79f, 0.0f); m.lineTo (1.00f, 0.0f);
    m.lineTo (0.80f, 1.0f);           m.lineTo (0.62f, 1.0f); m.lineTo (0.72f, 0.46f);
    m.lineTo (0.53f, 0.83f);          m.lineTo (0.40f, 0.83f); m.lineTo (0.34f, 0.44f);
    m.lineTo (0.20f, 1.0f);           m.closeSubPath();
    m.applyTransform (juce::AffineTransform::scale (r.getWidth(), r.getHeight()).translated (r.getX(), r.getY()));
    g.setGradientFill ({ juce::Colour (0xffffc83a), r.getX(), r.getY(), juce::Colour (0xffd86a00), r.getRight(), r.getBottom(), false });
    g.fillPath (m);
}

inline void glow (juce::Graphics& g, const juce::Path& p, juce::Colour c, float width)
{
    const juce::PathStrokeType::JointStyle j = juce::PathStrokeType::curved;
    for (auto [mul, alpha] : { std::pair { 3.4f, 0.07f }, { 2.2f, 0.13f }, { 1.5f, 0.22f } })
    {
        g.setColour (c.withAlpha (alpha));
        g.strokePath (p, { width * mul, j, juce::PathStrokeType::rounded });
    }
    g.setColour (c);
    g.strokePath (p, { width, j, juce::PathStrokeType::rounded });
}

inline void box (juce::Graphics& g, juce::Rectangle<float> r, float radius,
                 juce::Colour top, juce::Colour bottom, juce::Colour outline, float line = 2.0f)
{
    g.setGradientFill ({ top, 0, r.getY(), bottom, 0, r.getBottom(), false });
    g.fillRoundedRectangle (r, radius);
    g.setColour (outline);
    g.drawRoundedRectangle (r, radius, line);
}

// Static chrome. Cached as an image at the current scale, so it costs nothing per frame.
struct Background : juce::Component
{
    Background() { setBufferedToImage (true); setInterceptsMouseClicks (false, false); setOpaque (true); }

    void paint (juce::Graphics& g) override
    {
        juce::Random rnd (7);
        g.fillAll (juce::Colour (0xff050302));
        g.setGradientFill ({ col::orange.withAlpha (0.28f), 768, 960, juce::Colours::transparentBlack, 768, 1060, true });
        g.fillRect (0, 900, 1536, 124);

        // top braces
        for (float dir : { 1.0f, -1.0f })
        {
            juce::Path p;
            const float x = 768.0f - dir * 768.0f;
            p.startNewSubPath (x + dir * 250, 0); p.lineTo (x + dir * 200, 66);
            p.startNewSubPath (x + dir * 560, 0); p.lineTo (x + dir * 510, 66);
            glow (g, p, col::orange.withAlpha (0.5f), 4);
        }

        // chassis
        juce::Path chassis;
        chassis.addRoundedRectangle (26, 68, 1484, 850, 30);
        g.setGradientFill ({ juce::Colour (0xff25211d), 0, 68, juce::Colour (0xff0e0c0a), 0, 918, false });
        g.fillPath (chassis);
        glow (g, chassis, col::orange, 5);
        juce::Path foot;
        foot.startNewSubPath (390, 893); foot.lineTo (430, 926); foot.lineTo (1106, 926); foot.lineTo (1146, 893);
        glow (g, foot, col::amber, 5);
        for (float x : { 110.0f, 768.0f })
        {
            juce::Path s;
            s.startNewSubPath (x - 60, x < 200 ? 918.0f : 68.0f);
            s.lineTo (x + 60, x < 200 ? 918.0f : 68.0f);
            glow (g, s, col::bright, 5);
        }

        auto panel = [&] (juce::Rectangle<float> r, bool screws)
        {
            box (g, r, 16, juce::Colour (0xff24211e), juce::Colour (0xff141210), col::edge);
            g.setColour (juce::Colours::black);
            g.drawRoundedRectangle (r.expanded (3), 18, 3);
            // brushed metal
            for (int i = 0; i < (int) (r.getHeight() / 2.5f); ++i)
            {
                const float y = r.getY() + 3 + rnd.nextFloat() * (r.getHeight() - 6);
                const float x = r.getX() + 4 + rnd.nextFloat() * (r.getWidth() * 0.5f);
                g.setColour (juce::Colours::white.withAlpha (0.015f + rnd.nextFloat() * 0.025f));
                g.fillRect (x, y, rnd.nextFloat() * (r.getRight() - x - 4), 1.0f);
            }
            if (screws)
                for (auto c : { r.getTopLeft() + juce::Point<float> (24, 24), r.getTopRight() + juce::Point<float> (-24, 24),
                                r.getBottomLeft() + juce::Point<float> (24, -24), r.getBottomRight() + juce::Point<float> (-24, -24) })
                    screw (g, c);
        };

        panel ({ 40, 84, 1460, 134 }, false);   // header
        panel ({ 38, 232, 382, 420 }, true);    // mix
        panel ({ 1232, 236, 254, 214 }, false); // mode
        panel ({ 1232, 458, 126, 192 }, false); // slope
        panel ({ 1362, 458, 124, 192 }, false); // freq
        panel ({ 38, 668, 318, 196 }, true);    // band split
        panel ({ 370, 668, 213, 196 }, false);
        panel ({ 592, 668, 217, 196 }, false);
        panel ({ 818, 668, 229, 196 }, false);
        panel ({ 1058, 668, 326, 196 }, true);  // ratio
        panel ({ 1400, 668, 92, 196 }, false);  // meters
        screw (g, { 62, 104 }); screw (g, { 1478, 104 }); screw (g, { 1474, 252 });

        // logo
        drawM (g, { 80, 116, 128, 74 });
        g.setColour (col::text);
        g.setFont (font (76, 2));
        g.drawText ("Mode", 240, 112, 178, 76, juce::Justification::centredRight, false);
        g.setColour (col::amber);
        g.drawText ("Track", 420, 112, 190, 76, juce::Justification::centredLeft, false);
        g.setColour (col::text.withAlpha (0.55f));
        g.fillRect (240, 194, 60, 2); g.fillRect (540, 194, 58, 2);
        g.setFont (font (24, 0).withExtraKerningFactor (0.42f));
        g.drawText ("SIDECHAIN", 300, 182, 244, 26, juce::Justification::centred, false);

        box (g, { 628, 124, 724, 72 }, 16, juce::Colour (0xff15120f), juce::Colour (0xff0b0908), col::edge);
        text (g, "Presets:", { 640, 140, 86, 40 }, 27, col::text, 0);
        text (g, juce::String ("v") + JucePlugin_VersionString, { 1384, 140, 74, 40 }, 24, col::text, 0);
        juce::Path led; led.addEllipse (1466, 150, 18, 18);
        glow (g, led, col::bright, 3); g.fillPath (led);

        text (g, "MODE", { 1232, 240, 254, 34 }, 30);
        text (g, "SLOPE", { 1232, 470, 120, 34 }, 27);
        text (g, "FREQ", { 1369, 470, 124, 34 }, 27);
        text (g, "BAND SPLIT", { 38, 690, 304, 36 }, 27);
        text (g, "ATTACK", { 370, 682, 213, 36 }, 27);
        text (g, "RELEASE", { 594, 682, 217, 36 }, 27);
        text (g, "THRESHOLD", { 818, 682, 219, 36 }, 27);
        text (g, "RATIO", { 1058, 688, 306, 36 }, 27);
        text (g, "MIX", { 81, 548, 302, 38 }, 34);
        box (g, { 1080, 742, 276, 72 }, 16, juce::Colour (0xff0f0d0b), juce::Colour (0xff17140f), col::edge);

        // display
        box (g, { 434, 240, 780, 404 }, 18, juce::Colour (0xff100c08), juce::Colour (0xff070504), col::edge, 3);
        const char* pct[] = { "100%", "75%", "50%", "25%", "0%" };
        for (int i = 0; i < 5; ++i)
            text (g, pct[i], { 436, 283 + 73.25f * (float) i, 74, 36 }, 28, col::amber, 1, juce::Justification::centredRight);
    }

    static void screw (juce::Graphics& g, juce::Point<float> c)
    {
        juce::Rectangle<float> r (c.x - 11, c.y - 11, 22, 22);
        g.setGradientFill ({ juce::Colour (0xff8a8178), c.x - 8, c.y - 8, juce::Colour (0xff1c1916), c.x + 8, c.y + 8, false });
        g.fillEllipse (r);
        g.setColour (juce::Colour (0xff0b0a09));
        g.drawEllipse (r, 2);
        g.fillEllipse (r.reduced (6));
    }
};

struct LookAndFeel : juce::LookAndFeel_V4
{
    LookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, col::panel);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::amber);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
        setColour (juce::PopupMenu::headerTextColourId, col::amber);
        setColour (juce::Label::textWhenEditingColourId, col::text);
        setColour (juce::TextEditor::highlightColourId, col::orange);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider& s) override
    {
        const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
        const auto c = area.getCentre();
        const float R = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
        const bool big = R > 100; // only the MIX knob
        const float alpha = s.isEnabled() ? 1.0f : 0.35f;
        const float angle = start + pos * (end - start);

        if (big)
            for (int i = 0; i <= 40; ++i)
            {
                const float a = start - 0.25f + (float) i * (end - start + 0.5f) / 40.0f;
                g.setColour (col::amber.withAlpha (i % 5 == 0 ? 0.9f : 0.4f));
                g.drawLine ({ c.getPointOnCircumference (R * 0.91f, a), c.getPointOnCircumference (R * (i % 5 == 0 ? 1.0f : 0.97f), a) }, 2.5f);
            }

        const float arcR = R * (big ? 0.77f : 0.87f), arcW = big ? R * 0.14f : 7.0f;
        auto arc = [&] (float to)
        {
            juce::Path p;
            p.addCentredArc (c.x, c.y, arcR, arcR, 0, start, to, true);
            return p;
        };
        g.setColour (juce::Colour (0xff060504));
        g.fillEllipse (juce::Rectangle<float> (2 * R * (big ? 0.87f : 0.98f), 2 * R * (big ? 0.87f : 0.98f)).withCentre (c));
        g.setColour (juce::Colour (0xff3b342c));
        g.strokePath (arc (end), { arcW, juce::PathStrokeType::curved, juce::PathStrokeType::butt });
        if (pos > 0.001f)
            glow (g, arc (angle), (big ? col::bright : col::amber).withMultipliedAlpha (alpha), big ? arcW : arcW * 0.8f);

        const float capR = R * (big ? 0.60f : 0.64f);
        const auto cap = juce::Rectangle<float> (2 * capR, 2 * capR).withCentre (c);
        g.setGradientFill ({ juce::Colour (0xff6b635a), c.x - capR, c.y - capR, juce::Colour (0xff0d0b0a), c.x + capR * 0.7f, c.y + capR, false });
        g.fillEllipse (cap);
        g.setGradientFill ({ juce::Colour (0xff141210), c.x - capR, c.y - capR, juce::Colour (0xff37322d), c.x + capR, c.y + capR, false });
        g.fillEllipse (cap.reduced (capR * 0.13f));
        if (big)
        {
            g.setColour (juce::Colours::white.withAlpha (0.035f));
            for (float r = capR * 0.15f; r < capR * 0.84f; r += 4.0f)
                g.drawEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre (c), 1.0f);
            drawM (g, { c.x - 55, c.y - 37, 112, 72 });
        }
        else
        {
            g.setColour (col::amber.withMultipliedAlpha (alpha));
            g.drawLine ({ c.getPointOnCircumference (capR * 0.45f, angle), c.getPointOnCircumference (capR * 0.82f, angle) }, 4.0f);
        }
    }
};

// Rotary knob plus an editable value box, bound to one parameter.
struct Knob : juce::Component
{
    Knob (juce::AudioProcessorValueTreeState& state, const char* id, juce::Rectangle<int> knobArea, juce::Rectangle<int> valueArea, float textHeight)
    {
        auto* param = state.getParameter (id);
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider.setMouseDragSensitivity (220);
        slider.setTitle (param->getName (64));
        attachment = std::make_unique<juce::SliderParameterAttachment> (*param, slider);
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        slider.onValueChange = [this] { value.setText (slider.getTextFromValue (slider.getValue()), juce::dontSendNotification); };
        value.setFont (font (textHeight, 1));
        value.setJustificationType (juce::Justification::centred);
        value.setColour (juce::Label::textColourId, textHeight > 32 ? col::amber : col::text);
        value.setEditable (false, true);
        value.onTextChange = [this] { slider.setValue (slider.getValueFromText (value.getText()), juce::sendNotificationSync); slider.onValueChange(); };
        slider.onValueChange();
        setBounds (knobArea.getUnion (valueArea));
        addAndMakeVisible (slider);
        addAndMakeVisible (value);
        slider.setBounds (knobArea - getPosition());
        value.setBounds (valueArea - getPosition());
        setInterceptsMouseClicks (false, true);
    }

    void paint (juce::Graphics& g) override
    {
        box (g, value.getBounds().toFloat().reduced (1), 14, juce::Colour (0xff070605), juce::Colour (0xff100d0a),
             value.getHeight() > 44 ? col::orange.withAlpha (0.6f) : col::edge);
    }

    juce::Slider slider;
    juce::Label value;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
};

struct Pill : juce::Button
{
    enum Icon { none, left, right, disk, folder, cog, lowBand, highBand, dropdown };
    Pill() : juce::Button ({}) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const bool on = getToggleState();
        const auto r = getLocalBounds().toFloat().reduced (4);
        if (on)
        {
            juce::Path p; p.addRoundedRectangle (r, 12);
            glow (g, p, col::amber, 3);
            box (g, r, 12, col::bright, col::orange, col::bright);
        }
        else
            box (g, r, 12, juce::Colour (down ? 0xff0c0a09 : over ? 0xff38322b : 0xff25211d), juce::Colour (0xff0f0d0c),
                 over ? col::orange : col::edge);
        if (hasKeyboardFocus (false)) { g.setColour (col::bright); g.drawRoundedRectangle (r.expanded (3), 14, 2); }

        const auto ink = on ? juce::Colour (0xff1a0f00) : col::text;
        auto c = r.getCentre();
        if (icon == dropdown)
        {
            mt::text (g, getButtonText(), r.withTrimmedLeft (16).withTrimmedRight (46), 28, col::text, 0, juce::Justification::centredLeft);
            juce::Path t; t.addTriangle (r.getRight() - 36, c.y - 6, r.getRight() - 18, c.y - 6, r.getRight() - 27, c.y + 8);
            g.setColour (col::amber); g.fillPath (t);
            return;
        }
        if (icon == none) { mt::text (g, getButtonText(), r, textHeight, ink); return; }

        juce::Path p;
        if (icon == left)  { p.startNewSubPath (c.x + 6, c.y - 13); p.lineTo (c.x - 6, c.y); p.lineTo (c.x + 6, c.y + 13); }
        if (icon == right) { p.startNewSubPath (c.x - 6, c.y - 13); p.lineTo (c.x + 6, c.y); p.lineTo (c.x - 6, c.y + 13); }
        if (icon == disk)  { p.addRoundedRectangle (c.x - 14, c.y - 14, 28, 28, 3); p.addRectangle (c.x - 7, c.y - 14, 14, 9); p.addRectangle (c.x - 8, c.y + 2, 16, 12); }
        if (icon == folder){ p.startNewSubPath (c.x - 16, c.y + 12); p.lineTo (c.x - 16, c.y - 12); p.lineTo (c.x - 5, c.y - 12); p.lineTo (c.x, c.y - 7); p.lineTo (c.x + 13, c.y - 7); p.lineTo (c.x + 13, c.y - 2);
                             p.startNewSubPath (c.x - 16, c.y + 12); p.lineTo (c.x - 8, c.y - 2); p.lineTo (c.x + 18, c.y - 2); p.lineTo (c.x + 11, c.y + 12); p.closeSubPath(); }
        if (icon == cog)   { p.addStar (c, 8, 12.0f, 17.0f, 0.39f); p.addEllipse (c.x - 5, c.y - 5, 10, 10); }
        if (icon == lowBand)  { p.startNewSubPath (c.x - 24, c.y - 9); p.lineTo (c.x - 6, c.y - 9); p.cubicTo (c.x + 6, c.y - 9, c.x + 6, c.y + 11, c.x + 24, c.y + 11); }
        if (icon == highBand) { p.startNewSubPath (c.x - 24, c.y + 11); p.cubicTo (c.x - 6, c.y + 11, c.x - 6, c.y - 9, c.x + 6, c.y - 9); p.lineTo (c.x + 24, c.y - 9); }
        g.setColour (on ? ink : col::amber);
        g.strokePath (p, { 3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }

    Icon icon = none;
    float textHeight = 29;
};

// Editable curve. Drag points, double-click to add, right-click to remove.
struct CurveView : juce::Component, juce::SettableTooltipClient
{
    explicit CurveView (ModeTrackProcessor& p) : proc (p), curve (p.getCurve())
    {
        setTooltip ("Drag a point. Double-click adds one, right-click removes it.");
    }

    static constexpr float x0 = 84, x1 = 706, y0 = 55, y1 = 357; // inside the 780 x 404 display

    juce::Point<float> toScreen (Curve::Point q) const { return { x0 + q.x * (x1 - x0), y1 - q.y * (y1 - y0) }; }
    Curve::Point toCurve (juce::Point<float> s) const
    { return { juce::jlimit (0.0f, 1.0f, (s.x - x0) / (x1 - x0)), juce::jlimit (0.0f, 1.0f, (y1 - s.y) / (y1 - y0)) }; }

    void paint (juce::Graphics& g) override
    {
        const float slope = proc.apvts.getRawParameterValue ("slope")->load() * 0.01f;
        for (int i = 0; i <= 4; ++i)
        {
            g.setColour (col::orange.withAlpha (0.22f));
            g.fillRect (90.0f, y0 + (y1 - y0) * (float) i / 4.0f, 676.0f, 1.0f);
        }
        for (int i = 0; i <= 8; ++i)
            g.fillRect (x0 + (x1 - x0) * (float) i / 8.0f, 18.0f, 1.0f, y1 - 18.0f);

        juce::Path line;
        line.startNewSubPath (toScreen ({ 0, curve.valueAt (0, slope) }));
        for (int seg = 1; seg < curve.n; ++seg)
        {
            const auto a = curve.p[(size_t) seg - 1], b = curve.p[(size_t) seg];
            for (int k = 1; k <= 40; ++k)
            {
                const float t = (float) k / 40.0f;
                line.lineTo (toScreen ({ a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * Curve::shape (t, slope) }));
            }
        }
        auto fill = line;
        fill.lineTo (x1, y1); fill.lineTo (x0, y1); fill.closeSubPath();
        g.setGradientFill ({ col::orange.withAlpha (0.55f), 0, y0, col::orange.withAlpha (0.05f), 0, y1, false });
        g.fillPath (fill);
        g.setColour (col::amber);
        g.strokePath (fill, juce::PathStrokeType (2.0f));
        glow (g, line, col::bright, 5);

        if (phase >= 0)
        {
            const float x = x0 + phase * (x1 - x0);
            g.setColour (col::text.withAlpha (0.45f));
            g.fillRect (x, y0, 2.0f, y1 - y0);
            g.setColour (col::text);
            g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre (toScreen ({ phase, curve.valueAt (phase, slope) })));
        }

        for (int i = 0; i < curve.n; ++i)
        {
            const auto r = juce::Rectangle<float> (26, 26).withCentre (toScreen (curve.p[(size_t) i]));
            g.setColour (col::bright.withAlpha (0.25f)); g.fillEllipse (r.expanded (6));
            g.setColour (col::bright); g.fillEllipse (r);
            g.setColour (i == dragging ? col::text : col::orange); g.fillEllipse (r.reduced (6));
        }

        const int mode = juce::roundToInt (proc.apvts.getRawParameterValue ("mode")->load());
        const char* hint[] = { "Synced to host tempo", "Triggered by MIDI notes", "Triggered by the sidechain input" };
        text (g, hint[mode], { 90, 366, 610, 26 }, 20, col::text.withAlpha (0.5f), 0);
    }

    int hit (juce::Point<float> at) const
    {
        for (int i = 0; i < curve.n; ++i)
            if (toScreen (curve.p[(size_t) i]).getDistanceFrom (at) < 22) return i;
        return -1;
    }

    void commit() { curve.sanitise(); proc.setCurve (curve); proc.setPresetName ("Custom Curve"); repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = hit (e.position);
        if (e.mods.isPopupMenu())
        {
            if (dragging > 0 && dragging < curve.n - 1)
            {
                for (int i = dragging; i < curve.n - 1; ++i) curve.p[(size_t) i] = curve.p[(size_t) i + 1];
                --curve.n;
                commit();
            }
            dragging = -1;
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || hit (e.position) >= 0 || curve.n >= Curve::maxPoints) return;
        curve.p[(size_t) curve.n++] = toCurve (e.position);
        dragging = -1;
        commit();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < 0) return;
        auto q = toCurve (e.position);
        auto& target = curve.p[(size_t) dragging];
        if (dragging == 0 || dragging == curve.n - 1) q.x = target.x; // endpoints stay at the edges
        else q.x = juce::jlimit (curve.p[(size_t) dragging - 1].x, curve.p[(size_t) dragging + 1].x, q.x);
        target = q;
        commit();
    }

    void mouseUp (const juce::MouseEvent&) override { dragging = -1; repaint(); }

    void refresh (float newPhase, bool force)
    {
        const auto latest = proc.getCurve();
        bool changed = force || latest.n != curve.n;
        for (int i = 0; ! changed && i < latest.n; ++i)
            changed = latest.p[(size_t) i].x != curve.p[(size_t) i].x || latest.p[(size_t) i].y != curve.p[(size_t) i].y;
        if (changed && dragging < 0) curve = latest;
        if (changed || std::abs (newPhase - phase) > 0.002f) { phase = newPhase; repaint(); }
    }

    ModeTrackProcessor& proc;
    Curve curve;
    int dragging = -1;
    float phase = -1;
};

// Two LED ladders: input (left) and output (right), -48 to 0 dBFS.
struct Meters : juce::Component, juce::SettableTooltipClient
{
    Meters() { setTooltip ("Input (left) and output (right) level"); }

    void paint (juce::Graphics& g) override
    {
        const float w = (float) getWidth() * 0.5f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 18; ++i)
            {
                const bool lit = level[ch] > -48.0f + (float) i * (48.0f / 18.0f);
                g.setColour (lit ? (i > 15 ? juce::Colour (0xffff5a1f) : i > 11 ? col::bright : col::amber)
                                 : juce::Colour (0xff2a2016));
                g.fillRect ((float) ch * w + 4, (float) getHeight() - 9.6f * (float) (i + 1), w - 8, 7.0f);
            }
    }

    void push (float in, float out)
    {
        const float next[2] = { in, out };
        for (int ch = 0; ch < 2; ++ch)
        {
            const float db = juce::Decibels::gainToDecibels (next[ch], -100.0f);
            const float v = juce::jmax (db, level[ch] - 1.5f);
            if (std::abs (v - level[ch]) > 0.1f) repaint();
            level[ch] = juce::jmax (v, -100.0f);
        }
    }

    float level[2] { -100, -100 };
};

} // namespace mt
