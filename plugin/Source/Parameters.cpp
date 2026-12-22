#include "Parameters.h"

namespace SyParams
{
juce::String pitchId (int step) { return "step" + juce::String (step + 1); }
juce::String gateId (int step)  { return "gate" + juce::String (step + 1); }

static const char* const kNoteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

juce::String noteName (int note) { return juce::String (kNoteNames[note % 12]) + juce::String (note / 12 - 2); }

namespace
{
    using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;
    using IntAttributes = juce::AudioParameterIntAttributes;

    void addChoice (Layout& l, const juce::String& id, const juce::String& name, const juce::StringArray& items, int def)
    {
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    }
    void addInt (Layout& l, const juce::String& id, const juce::String& name, int lo, int hi, int def, IntAttributes a = {})
    {
        l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { id, 1 }, name, lo, hi, def, a));
    }
    void addSwitch (Layout& l, const juce::String& id, const juce::String& name, bool def)
    {
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    }
    juce::String pitchText (int v) { return juce::String ((double) v * 100.0 / yard::kPitchMax, 1) + "%"; }
}

Layout createLayout()
{
    Layout l;
    const yard::Settings d;
    const juce::String axis[2] = { "Horizontal ", "Vertical " };
    juce::StringArray ratios;
    for (auto* r : yard::kRatioNames) ratios.add (r);
    juce::StringArray directions { "Forward", "Reverse" }, jumps { "Off" };
    directions.addArray (ratios);
    jumps.addArray (ratios);

    for (int a = 0; a < 2; ++a) addChoice (l, clockIds[a], axis[a] + "Clock", ratios, d.clock[a]);
    for (int a = 0; a < 2; ++a) addChoice (l, directionIds[a], axis[a] + "Direction", directions, d.direction[a]);
    for (int a = 0; a < 2; ++a) addChoice (l, jumpIds[a], axis[a] + "Jump", jumps, d.jump[a]);
    for (int a = 0; a < 2; ++a) addChoice (l, jumpLengthIds[a], axis[a] + "Jump Length", { "Short", "Hold" }, d.jumpLength[a]);
    for (int a = 0; a < 2; ++a) addSwitch (l, jumpNowIds[a], axis[a] + "Jump Now", false);
    for (int i = 0; i < 16; ++i)
        addInt (l, pitchId (i), "Step " + juce::String (i + 1) + " Pitch", 0, yard::kPitchMax, d.pitch[i], IntAttributes()
                    .withStringFromValueFunction ([] (int v, int) { return pitchText (v); })
                    .withValueFromStringFunction ([] (const juce::String& s) {
                        return juce::jlimit (0, yard::kPitchMax, juce::roundToInt (s.getDoubleValue() * yard::kPitchMax / 100.0)); }));
    for (int i = 0; i < 16; ++i) addSwitch (l, gateId (i), "Step " + juce::String (i + 1) + " Sounds", d.gate[i]);
    addChoice (l, send, "Send", { "Notes", "Gates" }, d.send);
    addChoice (l, cv, "CV", { "Out", "Inverted" }, d.inverted ? 1 : 0);
    addInt (l, lowest, "Lowest Note", kLowestMin, kLowestMax, d.lowest, IntAttributes()
                .withStringFromValueFunction ([] (int v, int) { return noteName (v); })
                .withValueFromStringFunction ([] (const juce::String& s) {
                    for (int n = kLowestMin; n <= kLowestMax; ++n)
                        if (noteName (n).equalsIgnoreCase (s.trim())) return n;
                    return juce::jlimit (kLowestMin, kLowestMax, s.getIntValue()); }));
    addChoice (l, range, "Range", { "1 octave", "2 octaves", "3 octaves", "4 octaves", "5 octaves" }, d.octaves - 1);
    juce::StringArray keys, scales;
    for (auto* k : kNoteNames) keys.add (k);
    for (auto* s : yard::kScaleNames) scales.add (s);
    addChoice (l, key, "Key", keys, d.key);
    addChoice (l, scale, "Scale", scales, d.scale);
    addChoice (l, length, "Note Length", { "Full step", "3/4 clock", "1/2 clock", "1/4 clock", "1/8 clock" }, d.length);
    addInt (l, velocity, "Velocity", 1, 127, d.velocity);
    addChoice (l, sameStep, "Same Step", { "Tie", "Repeat" }, d.sameStep);
    addChoice (l, base, "/1 Equals", { "1/4", "1/8", "1/16", "1/32" }, d.base);
    addChoice (l, start, "Start", { "Follow song", "Restart" }, d.start);
    addChoice (l, jumpRule, "Jump Rule", { "As wired", "As described" }, d.jumpRule);

    // added in 0.2.0: version hint 2, so Logic keeps the earlier controls where they were
    juce::StringArray scales28 { "Old Scale menu" }, resets { "Off" };
    for (const auto& s : yard::kScales28) scales28.add (s.name);
    resets.addArray (ratios);
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { scale28, 2 }, "Scale 28", scales28, d.scale28));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { resetEvery, 2 }, "Reset", resets, d.reset));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { resetButton, 2 }, "Reset Now", false));
    for (int a = 0; a < 2; ++a)
        l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { chanceIds[a], 2 }, axis[a] + "Chance", 0, 100, d.chance[a],
                   IntAttributes().withStringFromValueFunction ([] (int v, int) { return juce::String (v) + "%"; })
                                  .withValueFromStringFunction ([] (const juce::String& s) { return juce::jlimit (0, 100, s.getIntValue()); })));
    l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { seed, 2 }, "Chance Seed", 1, kSeedMax, d.seed));
    return l;
}

Reader::Reader (juce::AudioProcessorValueTreeState& s)
{
    auto at = [&s] (const juce::String& id) { auto* v = s.getRawParameterValue (id); jassert (v != nullptr); return v; };
    for (int a = 0; a < 2; ++a)
    {
        clock[a] = at (clockIds[a]); direction[a] = at (directionIds[a]); jump[a] = at (jumpIds[a]);
        jumpLength[a] = at (jumpLengthIds[a]); now[a] = at (jumpNowIds[a]);
    }
    for (int i = 0; i < 16; ++i) { pitch[i] = at (pitchId (i)); gate[i] = at (gateId (i)); }
    sendV = at (send); cvV = at (cv); lowestV = at (lowest); rangeV = at (range); keyV = at (key); scaleV = at (scale);
    lengthV = at (length); velocityV = at (velocity); sameStepV = at (sameStep); baseV = at (base); startV = at (start);
    jumpRuleV = at (jumpRule);
    scale28V = at (scale28); resetV = at (resetEvery); resetNowV = at (resetButton); seedV = at (seed);
    for (int a = 0; a < 2; ++a) chance[a] = at (chanceIds[a]);
}

yard::Settings Reader::read() const
{
    auto v = [] (Value p) { return juce::roundToInt (p->load()); };
    yard::Settings s;
    for (int a = 0; a < 2; ++a)
    {
        s.clock[a] = v (clock[a]); s.direction[a] = v (direction[a]); s.jump[a] = v (jump[a]); s.jumpLength[a] = v (jumpLength[a]);
    }
    for (int i = 0; i < 16; ++i) { s.pitch[i] = v (pitch[i]); s.gate[i] = v (gate[i]) != 0; }
    s.send = v (sendV); s.inverted = v (cvV) != 0; s.lowest = v (lowestV); s.octaves = v (rangeV) + 1; s.key = v (keyV);
    s.scale = v (scaleV); s.length = v (lengthV); s.velocity = v (velocityV); s.sameStep = v (sameStepV); s.base = v (baseV);
    s.start = v (startV); s.jumpRule = v (jumpRuleV);
    s.scale28 = v (scale28V); s.reset = v (resetV); s.seed = v (seedV);
    for (int a = 0; a < 2; ++a) s.chance[a] = v (chance[a]);
    return s;
}
}
