#include "PluginEditor.h"

using namespace SyStyle;

namespace
{
    constexpr int kX[4] = { 332, 444, 556, 668 }, kY[4] = { 126, 222, 318, 414 };       // knob centres
    constexpr int kRailTop = kY[0] - 46, kRailBottom = kY[3] + 46;
    constexpr int kAxisTop[2] = { 64, 310 };
    constexpr int kCellX = 573, kCellStep = 25, kCellY = 592;

    void frame (juce::Graphics& g, float x, float y, float w, float h, const juce::String& title, float extra = 0.0f)
    {
        g.setColour (gold());
        g.drawRoundedRectangle (x + 0.5f, y + 0.5f, w - 1.0f, h - 1.0f, 8.0f, 1.0f);
        const auto f = font (12.0f, false, 1.8f);
        g.setColour (panel());
        g.fillRect (x + 14.0f, y - 4.0f, widthOf (title, f) + 16.0f + extra, 9.0f);
        textAt (g, title, f, x + 22.0f, y + 4.5f, goldText(), J::centredLeft);
    }

    // A two-headed arrow, across or up and down.
    void arrow (juce::Graphics& g, float cx, float cy, bool upright)
    {
        juce::Path p;
        p.addLineSegment ({ -6.0f, 0.0f, 6.0f, 0.0f }, 1.2f);
        p.addTriangle (-8.0f, 0.0f, -4.0f, -3.0f, -4.0f, 3.0f);
        p.addTriangle (8.0f, 0.0f, 4.0f, -3.0f, 4.0f, 3.0f);
        g.setColour (goldText());
        g.fillPath (p, juce::AffineTransform::rotation (upright ? juce::MathConstants<float>::halfPi : 0.0f).translated (cx, cy));
    }

    void diamond (juce::Graphics& g, float cx, float cy)
    {
        juce::Path p;
        p.addQuadrilateral (cx, cy - 5.5f, cx + 5.5f, cy, cx, cy + 5.5f, cx - 5.5f, cy);
        g.setColour (goldText());
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }

    bool seedIdle (const yard::Settings& s) { return s.chance[0] >= 100 && s.chance[1] >= 100; }    // nothing is missed
    int shownScale (const yard::Settings& s)                                                        // 1..28
    {
        return s.scale28 > 0 ? juce::jmin (s.scale28, yard::kNumScales28) : yard::kOldScaleIn28[juce::jlimit (0, yard::kNumScales - 1, s.scale)];
    }

    bool jumpLandsOn (int step) { return step == 0 || step == 6 || step == 9 || step == 15; }    // 1, 7, 10, 16
}

// ================================================================================================ panel

SwitchyardPanel::SwitchyardPanel (SwitchyardAudioProcessor& p) : proc (p), apvts (p.getValueTreeState())
{
    using namespace SyParams;
    setLookAndFeel (&lnf);
    state.s = proc.getReader().read();

    backdrop.draw = [this] (juce::Graphics& g) { paintBackdrop (g); };
    live.draw = [this] (juce::Graphics& g) { paintLive (g); };
    for (auto* layer : { &backdrop, &live })
    {
        layer->setBounds (0, 0, W, H);
        layer->setInterceptsMouseClicks (false, false);
        addAndMakeVisible (*layer);
    }
    backdrop.setBufferedToImage (true);

    for (int i = 0; i < SwitchyardAudioProcessor::kNumZooms; ++i)
        zoomMenu.addItem ("Zoom " + juce::String (juce::roundToInt (SwitchyardAudioProcessor::kZooms[i] * 100.0f)) + " %", i + 1);
    zoomMenu.setSelectedId (proc.getZoom() + 1, juce::dontSendNotification);
    zoomMenu.setBounds (866, 13, 112, 26);
    zoomMenu.setComponentID ("zoom");
    zoomMenu.onChange = [this]
    {
        const int z = zoomMenu.getSelectedId() - 1;
        if (z >= 0 && onZoomChosen) onZoomChosen (z);
    };
    addAndMakeVisible (zoomMenu);

    for (int a = 0; a < 2; ++a)
    {
        const int top = kAxisTop[a];
        menu (clockIds[a], 224, top + 34, 96);
        add (std::make_unique<SyNumberBox> (*apvts.getParameter (chanceIds[a]), "%"), chanceIds[a], { 128, top + 51, 96, 26 });
        menu (directionIds[a], 224, top + 94, 96);
        menu (jumpIds[a], 224, top + 124, 96);
        twoWay (jumpLengthIds[a], "Short", "Hold", 128, top + 154, 50, 46);
        add (std::make_unique<SyPushButton> (*apvts.getParameter (jumpNowIds[a]), "JUMP NOW"), jumpNowIds[a], { 28, top + 176, 196, 28 });
    }

    for (int i = 0; i < yard::presets::kNumPresets; ++i) presetMenu.addItem (proc.getProgramName (i), i + 1);
    presetMenu.setBounds (328, 497, 228, 26);
    presetMenu.setComponentID ("preset");
    presetMenu.onChange = [this]
    {
        const int id = presetMenu.getSelectedId();
        if (id > 0) proc.setCurrentProgram (id - 1);
    };
    addAndMakeVisible (presetMenu);
    auto randomize = std::make_unique<SyActionButton> ("RANDOMIZE PITCHES");
    randomize->onClick = [this] { proc.randomizePitches (random); };
    add (std::move (randomize), "randomize", { 568, 496, 164, 28 });

    for (int i = 0; i < 16; ++i)
    {
        const int x = kX[i % 4], y = kY[i / 4];
        add (std::make_unique<SyKnob> (apvts, pitchId (i)), pitchId (i), { x - 24, y - 24, 48, 48 });
        add (std::make_unique<SyLampSwitch> (*apvts.getParameter (gateId (i))), gateId (i), { x + 29, y - 38, 20, 20 });
    }

    twoWay (send, "Notes", "Gates", 868, 96, 52, 52);
    twoWay (cv, "Out", "Inverted", 868, 128, 40, 64);
    menu (lowest, 972, 160, 104);
    menu (range, 972, 192, 104);
    menu (key, 972, 224, 104);
    // The Scale menu lists the 28 scales and writes "Scale 28". Until it is used, it shows the old Scale control.
    for (int i = 0; i < yard::kNumScales28; ++i)        // one name is too wide for the box in full
        scaleMenu.addItem (juce::String (yard::kScales28[i].name).replace ("Double Harmonic", "Double Harm."), i + 1);
    scaleMenu.setBounds (776, 269, 196, 26);
    scaleMenu.setComponentID (scale28);
    addAndMakeVisible (scaleMenu);
    scaleAttachment = std::make_unique<juce::ParameterAttachment> (*apvts.getParameter (scale28), [] (float) {}, nullptr);
    scaleMenu.onChange = [this]
    {
        const int id = scaleMenu.getSelectedId();
        if (id > 0) scaleAttachment->setValueAsCompleteGesture ((float) id);
    };
    menu (length, 972, 314, 104);
    add (std::make_unique<SyNumberBox> (*apvts.getParameter (velocity)), velocity, { 868, 333, 104, 26 });
    twoWay (sameStep, "Tie", "Repeat", 868, 378, 44, 60);

    menu (resetEvery, 972, 442, 104);
    add (std::make_unique<SyPushButton> (*apvts.getParameter (resetButton), "RESET NOW"), resetButton, { 776, 462, 196, 28 });
    add (std::make_unique<SyNumberBox> (*apvts.getParameter (seed)), seed, { 868, 501, 104, 26 });

    menu (base, 114, 605, 84);
    twoWay (start, "Follow song", "Restart", 146, 605, 84, 62);
    twoWay (jumpRule, "As wired", "As described", 340, 605, 70, 92);

    setSize (W, H);
    showMenus();
    applyDimming();
    timerCallback();
    startTimerHz (30);
}

SwitchyardPanel::~SwitchyardPanel() { stopTimer(); setLookAndFeel (nullptr); }

void SwitchyardPanel::add (std::unique_ptr<juce::Component> c, const juce::String& id, juce::Rectangle<int> r)
{
    c->setBounds (r);
    c->setComponentID (id);
    addAndMakeVisible (*c);
    controls.push_back (std::move (c));
}

void SwitchyardPanel::twoWay (const char* id, const char* a, const char* b, int left, int centreY, int first, int second)
{
    add (std::make_unique<SySwitch> (*apvts.getParameter (id), a, b, (float) first), id, { left, centreY - 13, first + second, 26 });
}

void SwitchyardPanel::menu (const char* id, int right, int centreY, int width)
{
    auto b = std::make_unique<juce::ComboBox>();
    auto* p = apvts.getParameter (id);
    const auto r = p->getNormalisableRange();
    for (int v = juce::roundToInt (r.start), i = 1; v <= juce::roundToInt (r.end); ++v, ++i)
        b->addItem (p->getText (p->convertTo0to1 ((float) v), 64), i);
    menuAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, id, *b));
    b->setBounds (right - width, centreY - 13, width, 26);
    b->setComponentID (id);
    addAndMakeVisible (*b);
    menus.push_back (std::move (b));
}

// ------------------------------------------------------------------------------------------------ refreshing

juce::Array<juce::Rectangle<int>> SwitchyardPanel::trackAreas (int step)
{
    juce::Array<juce::Rectangle<int>> a;
    const int x = kX[step % 4], y = kY[step / 4];
    a.add ({ 276, y - 2, 448, 4 });
    a.add ({ x - 2, kRailTop, 4, kRailBottom - kRailTop });
    a.add ({ x - 52, y - 38, 104, 88 });
    return a;
}

juce::Rectangle<int> SwitchyardPanel::historyArea() { return { kCellX, kCellY, 16 * kCellStep, 26 }; }

void SwitchyardPanel::showMenus()
{
    const int scaleId = shownScale (state.s);
    if (scaleMenu.getSelectedId() != scaleId) scaleMenu.setSelectedId (scaleId, juce::dontSendNotification);

    const int preset = proc.shownPreset();
    const bool clean = preset >= 0 && yard::presets::matches (state.s, preset);
    const juce::String wanted = preset < 0 ? juce::String ("Custom")
                              : juce::String (yard::presets::name (preset)) + (clean ? "" : " (edited)");
    if (presetMenu.getText() != wanted)
    {
        if (clean) presetMenu.setSelectedId (preset + 1, juce::dontSendNotification);
        else
        {   // nothing selected, so that choosing the same preset again loads it again
            presetMenu.setSelectedId (0, juce::dontSendNotification);
            presetMenu.setText (wanted, juce::dontSendNotification);
        }
    }
}

int SwitchyardPanel::dimState() const { return state.s.send * 4 + state.s.jumpRule * 2 + (seedIdle (state.s) ? 1 : 0); }

// In Gates mode the pitch controls do nothing; with both chances at 100 % the seed does nothing.
void SwitchyardPanel::applyDimming()
{
    const bool gates = state.s.send == yard::kSendGates;
    auto pitchOnly = [] (const juce::String& id)
    {
        return id.startsWith ("step") || id == SyParams::cv || id == SyParams::lowest || id == SyParams::range
               || id == SyParams::key || id == SyParams::scale28 || id == "randomize";
    };
    for (auto* c : getChildren())
        if (pitchOnly (c->getComponentID())) c->setAlpha (gates ? dimAlpha : 1.0f);
        else if (c->getComponentID() == SyParams::seed) c->setAlpha (seedIdle (state.s) ? dimAlpha : 1.0f);
    dimKey = dimState();
}

void SwitchyardPanel::timerCallback()
{
    if (zoomMenu.getSelectedId() != proc.getZoom() + 1)         // a project was loaded with the window open
    {
        zoomMenu.setSelectedId (proc.getZoom() + 1, juce::dontSendNotification);
        if (onZoomChosen) onZoomChosen (proc.getZoom());
    }

    const State before = state;
    state.s = proc.getReader().read();
    SwitchyardDisplay::Snapshot now;
    if (proc.getDisplay().read (now)) state.d = now;
    showMenus();

    if (dimKey != dimState())
    {
        applyDimming();
        backdrop.repaint();
        live.repaint();
        return;
    }
    if (before.d.step != state.d.step)
        for (int step : { before.d.step, state.d.step })
            if (step >= 0)
                for (const auto& a : trackAreas (step)) live.repaint (a);
    if (! (before.d == state.d)) live.repaint (historyArea());
    for (int i = 0; i < 16; ++i)
        if (yard::stepNote (before.s, i) != yard::stepNote (state.s, i) || before.s.gate[i] != state.s.gate[i])
            live.repaint (kX[i % 4] - 24, kY[i / 4] + 32, 48, 18);
}

// ------------------------------------------------------------------------------------------------ fixed artwork

void SwitchyardPanel::paintBackdrop (juce::Graphics& g)
{
    const bool gates = state.s.send == yard::kSendGates;
    const juce::String dot = juce::String::fromUTF8 ("  \xc2\xb7  ");
    g.fillAll (panel());

    label (g, "PARTICLEDOTS", 22.0f, 30.0f, muted(), 11.0f, 2.5f);
    textAt (g, "SWITCHYARD", titleFont(), titleCentre, titleBaseline, goldText(), J::centred);
    g.setColour (gold());
    g.fillRect (230.0f, 25.5f, ornamentLeftEnd - 230.0f, 1.0f);
    g.fillRect (ornamentRightStart, 25.5f, 770.0f - ornamentRightStart, 1.0f);

    const char* const axisTitle[2] = { "HORIZONTAL", "VERTICAL" };
    const char* const axisRows[5] = { "CLOCK", "CHANCE", "DIRECTION", "JUMP", "JUMP LENGTH" };
    for (int a = 0; a < 2; ++a)
    {
        const float top = (float) kAxisTop[a];
        frame (g, 14.0f, top, 224.0f, 226.0f, axisTitle[a], 24.0f);
        arrow (g, 36.0f + widthOf (axisTitle[a], font (12.0f, false, 1.8f)) + 11.0f, top + 0.5f, a == 1);
        for (int i = 0; i < 5; ++i) label (g, axisRows[i], 28.0f, top + 38.0f + 30.0f * (float) i, soft());
    }

    frame (g, 254.0f, 64.0f, 492.0f, 472.0f, "THE YARD" + dot + "16 STEPS");
    g.setColour (rail());
    for (int i = 0; i < 4; ++i)
    {
        g.fillRect (276, kY[i] - 1, 448, 2);
        g.fillRect (kX[i] - 1, kRailTop, 2, kRailBottom - kRailTop);
    }
    for (int i = 0; i < 16; ++i)
    {
        const float x = (float) kX[i % 4], y = (float) kY[i / 4];
        g.setColour (skirt());
        g.fillEllipse (x - 30.0f, y - 30.0f, 60.0f, 60.0f);
        g.setColour (gold());
        g.drawEllipse (x - 29.5f, y - 29.5f, 59.0f, 59.0f, 1.0f);
        g.setColour (panel());
        g.fillRect (x - 22.0f, y + 33.0f, 44.0f, 17.0f);
        if (state.s.jumpRule == yard::kJumpAsWired && jumpLandsOn (i)) diamond (g, x - 38.0f, y - 14.0f);
    }
    // legend
    g.setColour (lamp());
    g.drawEllipse (278.5f, 473.5f, 10.0f, 10.0f, 2.0f);
    label (g, "playing now", 295.0f, 482.5f, muted(), 11.0f, 0.0f);
    g.setColour (lamp());
    g.fillEllipse (392.0f, 474.5f, 8.0f, 8.0f);
    label (g, "step sounds", 405.0f, 482.5f, muted(), 11.0f, 0.0f);
    g.setColour (muted());
    g.drawEllipse (486.5f, 475.0f, 7.0f, 7.0f, 1.0f);
    label (g, "silent", 499.0f, 482.5f, muted(), 11.0f, 0.0f);
    if (state.s.jumpRule == yard::kJumpAsWired)
    {
        diamond (g, 582.0f, 478.5f);
        label (g, "where a jump can land", 593.0f, 482.5f, muted(), 11.0f, 0.0f);
    }
    else label (g, "a jump can land on any step", 724.0f, 482.5f, muted(), 11.0f, 0.0f, J::centredRight);

    label (g, "PRESET", 268.0f, 514.0f, soft());

    frame (g, 762.0f, 64.0f, 224.0f, 338.0f, "OUTPUT");
    const struct { const char* name; int y; } rows[9] = { { "SEND", 96 }, { "CV", 128 }, { "LOWEST NOTE", 160 }, { "RANGE", 192 },
        { "KEY", 224 }, { "SCALE", 254 }, { "NOTE LENGTH", 314 }, { "VELOCITY", 346 }, { "SAME STEP", 378 } };
    for (int i = 0; i < 9; ++i)
        label (g, rows[i].name, 776.0f, (float) rows[i].y + 4.0f, soft().withMultipliedAlpha (gates && i >= 1 && i <= 5 ? dimAlpha : 1.0f));

    frame (g, 762.0f, 414.0f, 224.0f, 122.0f, "RESET" + dot + "SEED");
    label (g, "RESET", 776.0f, 446.0f, soft());
    label (g, "CHANCE SEED", 776.0f, 518.0f, soft().withMultipliedAlpha (seedIdle (state.s) ? dimAlpha : 1.0f));

    frame (g, 14.0f, 556.0f, 972.0f, 78.0f, "TIMING");
    label (g, "/1 EQUALS", 30.0f, 584.0f, soft());
    label (g, "START", 146.0f, 584.0f, soft());
    label (g, "JUMP RULE (BEST READING)", 340.0f, 584.0f, soft());
    label (g, "LAST 16 STEPS", (float) kCellX, 584.0f, soft());

    label (g, "modelled on the Nonlinear Circuits Bindubba, not an NLC product", 500.0f, 656.0f, muted(), 11.0f, 0.4f, J::centred);
}

// ------------------------------------------------------------------------------------------------ live drawing

void SwitchyardPanel::paintLive (juce::Graphics& g)
{
    const int now = state.d.step;
    if (now >= 0)
    {
        // the lit tracks; the rings and note names in their way are drawn again on top
        g.setColour (lamp());
        const int row = now / 4, column = now % 4;
        int from = 276;
        for (int c = 0; c < 4; ++c) { g.fillRect (from, kY[row] - 1, kX[c] - 30 - from, 2); from = kX[c] + 30; }
        g.fillRect (from, kY[row] - 1, 724 - from, 2);
        from = kRailTop;
        for (int r = 0; r < 4; ++r) { g.fillRect (kX[column] - 1, from, 2, kY[r] - 30 - from); from = kY[r] + 50; }
        for (int r = 0; r < 4; ++r) g.fillRect (kX[column] - 1, kY[r] + 30, 2, 3);
        const float x = (float) kX[column], y = (float) kY[row];
        g.drawEllipse (x - 28.5f, y - 28.5f, 57.0f, 57.0f, 3.0f);
    }
    for (int i = 0; i < 16; ++i)
    {
        const int x = kX[i % 4], y = kY[i / 4];
        if (g.clipRegionIntersects ({ x - 52, y - 38, 24, 16 }))
            label (g, juce::String (i + 1), (float) x - 32.0f, (float) y - 26.0f, i == now ? lampText() : soft(), 12.0f, 0.0f, J::centredRight);
        if (g.clipRegionIntersects ({ x - 24, y + 32, 48, 18 }))
            label (g, shownNote (i), (float) x, (float) y + 46.0f, i == now ? lampText() : state.s.gate[i] ? text() : muted(), 13.0f, 0.0f, J::centred);
    }
    if (g.clipRegionIntersects (historyArea()))
        for (int i = 0; i < yard::kHistory; ++i)
        {
            const int k = i - (yard::kHistory - state.d.count);         // the newest is always on the right
            const bool newest = i == yard::kHistory - 1 && k >= 0;
            const auto r = juce::Rectangle<int> (kCellX + i * kCellStep, kCellY + 1, 22, 24).toFloat();
            g.setColour (newest ? lampFill() : skirt());
            g.fillRoundedRectangle (r, 4.0f);
            if (k >= 0) label (g, juce::String (state.d.last[k] + 1), r.getCentreX(), r.getCentreY() + 4.2f, newest ? text() : muted(), 12.0f, 0.0f, J::centred);
        }
}

// ================================================================================================ editor

SwitchyardAudioProcessorEditor::SwitchyardAudioProcessorEditor (SwitchyardAudioProcessor& p)
    : AudioProcessorEditor (p), proc (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.onZoomChosen = [this] (int z) { applyZoom (z); };
    setResizable (false, false);
    applyZoom (proc.getZoom());
}

void SwitchyardAudioProcessorEditor::applyZoom (int z)
{
    proc.setZoom (z);
    const float s = SwitchyardAudioProcessor::kZooms[proc.getZoom()];
    setSize (juce::roundToInt ((float) SwitchyardPanel::W * s), juce::roundToInt ((float) SwitchyardPanel::H * s));
    resized();
}

void SwitchyardAudioProcessorEditor::resized()
{
    panel.setTransform (juce::AffineTransform::scale (SwitchyardAudioProcessor::kZooms[proc.getZoom()]));
    panel.setBounds (0, 0, SwitchyardPanel::W, SwitchyardPanel::H);
}
