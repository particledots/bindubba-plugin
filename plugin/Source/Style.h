// Colours, fonts and text helpers of the SWITCHYARD panel: particledots' "gold sections" look (Anamnesis, TrigMatrix),
// laid out as in GUI draft 1, approved 2026-12-21. The panel is own artwork: nothing is taken from NLC's panel.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

namespace SyStyle
{
    inline juce::Colour panel()       { return juce::Colour (0xFF0B0B0C); }
    inline juce::Colour gold()        { return juce::Colour (0xFFB08D57); }   // frames
    inline juce::Colour rail()        { return juce::Colour (0xFF6B5838); }   // tracks that are not in use
    inline juce::Colour goldText()    { return juce::Colour (0xFFD4B27A); }   // the title and section titles
    inline juce::Colour text()        { return juce::Colour (0xFFE8E1D0); }   // chosen settings
    inline juce::Colour soft()        { return juce::Colour (0xFFB5AC98); }   // labels
    inline juce::Colour muted()       { return juce::Colour (0xFFA39886); }   // choices not chosen, notes
    inline juce::Colour faint()       { return juce::Colour (0xFF5E574B); }   // boxes
    inline juce::Colour lamp()        { return juce::Colour (0xFF4C9BFF); }
    inline juce::Colour lampText()    { return juce::Colour (0xFF7DB6FF); }
    inline juce::Colour lampFill()    { return juce::Colour (0xFF1B3A66); }
    inline juce::Colour skirt()       { return juce::Colour (0xFF121212); }
    inline juce::Colour cap()         { return juce::Colour (0xFFE9E2D2); }
    inline juce::Colour pointer()     { return juce::Colour (0xFF161514); }
    inline juce::Colour menu()        { return juce::Colour (0xFF16161A); }

    inline constexpr float dimAlpha = 0.38f;        // a control that does nothing at the moment

    // Designed at 1000 x 672 units and scaled to the window (the Zoom menu).
    inline constexpr int panelW = 1000, panelH = 672;

    // The title is centred at x = 500 and must stay between the two gold lines (checked in the drawn pixels).
    inline constexpr float titleCentre = 500.0f, titleBaseline = 35.0f, titleSize = 27.0f;
    inline constexpr float ornamentLeftEnd = 356.0f, ornamentRightStart = 644.0f;

    // Space Grotesk (built in, so every Mac and the check measure the same). spacing = extra letter spacing in units.
    juce::Font font (float size, bool medium = false, float spacing = 0.0f);
    juce::Font titleFont();                         // Marcellus

    inline float widthOf (const juce::String& s, const juce::Font& f)
    {
        juce::GlyphArrangement ga;
        ga.addLineOfText (f, s, 0.0f, 0.0f);
        return ga.getBoundingBox (0, -1, true).getWidth();
    }

    // Used only by SwitchyardCheck: when textLog is set, every text drawn is written down with the box it covers (panel
    // units), so the check can prove that none touches another.
    struct TextBox { juce::String text; juce::Rectangle<float> box; bool inControl; };
    inline std::vector<TextBox>* textLog = nullptr;
    inline juce::Point<float> logOrigin;
    inline bool logInControl = false;
    struct LogScope                                 // put at the top of a control's paint()
    {
        explicit LogScope (const juce::Component& c) { logOrigin = c.getPosition().toFloat(); logInControl = true; }
        ~LogScope() { logOrigin = {}; logInControl = false; }
    };

    using J = juce::Justification;

    // Text starting at, centred on or ending at x, with y as its baseline.
    inline void textAt (juce::Graphics& g, const juce::String& s, const juce::Font& f, float x, float y, juce::Colour c, J just)
    {
        g.setColour (c);
        g.setFont (f);
        const float asc = f.getAscent(), h = f.getHeight(), w = 600.0f;
        const float left = just == J::centredLeft ? x : just == J::centredRight ? x - w : x - w * 0.5f;
        g.drawText (s, juce::Rectangle<float> (left, y - asc, w, h), just, false);
        if (textLog != nullptr)
        {
            const float tw = widthOf (s, f), size = f.getHeightInPoints();
            const float tx = just == J::centredLeft ? x : just == J::centredRight ? x - tw : x - tw * 0.5f;
            textLog->push_back ({ s, juce::Rectangle<float> (tx, y - size * 0.72f, tw, size * 0.92f).translated (logOrigin.x, logOrigin.y), logInControl });
        }
    }
    inline void label (juce::Graphics& g, const juce::String& s, float x, float y, juce::Colour c, float size = 12.0f,
                       float spacing = 0.8f, J just = J::centredLeft)
    {
        textAt (g, s, font (size, false, spacing), x, y, c, just);
    }
}
