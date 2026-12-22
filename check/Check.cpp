// SwitchyardCheck: runs the plugin layer without a host. The build workflow runs it on every push and fails if any
// check fails.
//   1. The control list is exactly what every shipped version had, and projects saved by each version load unchanged.
//   2. It is a MIDI effect: no audio buses, MIDI in and out, no latency, no tail.
//   3. The MIDI path through the real plugin, against the engine alone; stop, bypass, reset and All Notes Off.
//   4. A stuck-note fuzz with random controls, transport, block sizes and host calls.
//   5. Saved state, and the texts Logic shows.
//   6. The panel: title, texts, overlaps, what it shows against what plays, every control works by mouse, drawing cost.
//      --snapshot <folder> writes pictures of it.

#include "PluginEditor.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <random>
#include <set>
#include <vector>

static int checks = 0, failures = 0;
#define CHECK(cond, ...)                                                   \
    do { ++checks;                                                         \
         if (! (cond)) { ++failures;                                       \
             if (failures < 30) { std::printf ("FAIL line %d: %s   ", __LINE__, #cond); std::printf (__VA_ARGS__); std::printf ("\n"); } } \
    } while (0)

using Processor = SwitchyardAudioProcessor;
static constexpr int kControls = 60;

static std::vector<juce::RangedAudioParameter*> allParams (Processor& proc)
{
    std::vector<juce::RangedAudioParameter*> v;
    for (auto* base : proc.getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (base)) v.push_back (p);
    return v;
}
static juce::RangedAudioParameter* param (Processor& proc, const juce::String& id) { return proc.getValueTreeState().getParameter (id); }
static void set (Processor& proc, const juce::String& id, int value)
{
    auto* p = param (proc, id);
    p->setValueNotifyingHost (p->convertTo0to1 ((float) value));
}
static int get (juce::RangedAudioParameter* p) { return juce::roundToInt (p->convertFrom0to1 (p->getValue())); }
static bool isButton (const juce::String& id)
{
    return id == SyParams::jumpNowIds[0] || id == SyParams::jumpNowIds[1] || id == SyParams::resetButton;
}

struct FakePlayHead final : juce::AudioPlayHead
{
    bool playing = false, looping = false;
    double ppq = 0.0, bpm = 120.0, loopStart = 0.0, loopEnd = 4.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setIsPlaying (playing); info.setPpqPosition (ppq); info.setBpm (bpm);
        info.setIsLooping (looping); info.setLoopPoints (LoopPoints { loopStart, loopEnd });
        return info;
    }
};

struct Out { long long sample; int pos; juce::MidiMessage m; };

// The plugin in a pretend host.
struct Rig
{
    Processor proc;
    FakePlayHead head;
    long long clock = 0;
    std::map<int, int> held;
    Rig()
    {
        proc.setPlayHead (&head);
        proc.setRateAndBufferSizeDetails (48000.0, 512);
        proc.prepareToPlay (48000.0, 512);
    }
    std::vector<Out> run (int numSamples, juce::MidiBuffer midi = {}, bool bypassed = false)
    {
        juce::AudioBuffer<float> audio (0, numSamples);
        if (bypassed) proc.processBlockBypassed (audio, midi);
        else          proc.processBlock (audio, midi);
        std::vector<Out> v;
        for (const auto meta : midi)
        {
            v.push_back ({ clock + meta.samplePosition, meta.samplePosition, meta.getMessage() });
            const auto m = meta.getMessage();
            CHECK (meta.samplePosition >= 0 && meta.samplePosition < juce::jmax (1, numSamples), "position %d of %d", meta.samplePosition, numSamples);
            if (m.isNoteOn() || m.isNoteOff())
            {
                int& n = held[m.getChannel() * 128 + m.getNoteNumber()];
                n += m.isNoteOn() ? 1 : -1;
                CHECK (n == 0 || n == 1, "note %d counted %d", m.getNoteNumber(), n);
            }
        }
        clock += numSamples;
        if (head.playing)
        {
            const double before = head.ppq;
            head.ppq += numSamples * head.bpm / 60.0 / 48000.0;
            if (head.looping && before < head.loopEnd && head.ppq >= head.loopEnd - 1.0e-9)
                head.ppq = head.loopStart + juce::jmax (0.0, head.ppq - head.loopEnd);
        }
        return v;
    }
    std::vector<Out> play (long long samples, int block = 512)
    {
        std::vector<Out> all;
        head.playing = true;
        while (samples > 0)
        {
            const int n = (int) juce::jmin<long long> (samples, block);
            const auto v = run (n);
            all.insert (all.end(), v.begin(), v.end());
            samples -= n;
        }
        return all;
    }
    int sounding() const { int n = 0; for (auto& h : held) n += h.second; return n; }
};

static std::vector<int> pitches (const std::vector<Out>& v)
{
    std::vector<int> r;
    for (auto& o : v) if (o.m.isNoteOn()) r.push_back (o.m.getNoteNumber());
    return r;
}

// ------------------------------------------------------------------------------------------------ 1. control list

static juce::StringArray dumpLayout (Processor& proc)
{
    juce::StringArray lines;
    int i = 0;
    for (auto* p : allParams (proc))
    {
        const auto& r = p->getNormalisableRange();
        juce::String line;
        line << i++ << " " << p->paramID << " v" << p->getVersionHint() << " | " << p->getName (100)
             << " | range " << juce::String (r.start, 4) << ".." << juce::String (r.end, 4) << " step " << juce::String (r.interval, 4)
             << " | default " << juce::String (p->convertFrom0to1 (p->getDefaultValue()), 4);
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p)) line << " | choices " << c->choices.joinIntoString (";");
        lines.add (line);
    }
    return lines;
}

static const char* const kVersions[] = { "0.1.0", "0.2.0" };    // every version that shipped a golden list and state

// The value every control gets in a golden project: away from its default.
static int goldenValue (juce::RangedAudioParameter* p, int i)
{
    if (isButton (p->paramID)) return 0;
    const int lo = juce::roundToInt (p->getNormalisableRange().start), n = juce::roundToInt (p->getNormalisableRange().end) - lo + 1;
    const int def = juce::roundToInt (p->convertFrom0to1 (p->getDefaultValue())) - lo;
    int v = (i * 7 + 3) % n;
    if (v == def) v = (v + 1) % n;
    return lo + v;
}

static void testControlList (const juce::File& dir, bool writeGolden)
{
    Processor proc;
    const auto now = dumpLayout (proc);
    const auto params = allParams (proc);
    if (writeGolden)
    {   // writes the golden files of THIS version only, and never overwrites a version that already shipped
        const juce::String version (JucePlugin_VersionString);
        const auto golden = dir.getChildFile ("layout-" + version + ".txt"), state = dir.getChildFile ("state-" + version + ".xml");
        if (golden.existsAsFile() || state.existsAsFile()) { std::printf ("golden files for %s already exist: not touched\n", version.toRawUTF8()); return; }
        dir.createDirectory();
        golden.replaceWithText (now.joinIntoString ("\n") + "\n", false, false, "\n");
        for (int i = 0; i < (int) params.size(); ++i) set (proc, params[(size_t) i]->paramID, goldenValue (params[(size_t) i], i));
        proc.setZoom (3);
        juce::MemoryBlock mb;
        proc.getStateInformation (mb);
        state.replaceWithText (juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize())->toString(), false, false, "\n");
        std::printf ("wrote golden files for %s (%d controls)\n", version.toRawUTF8(), now.size());
        return;
    }
    CHECK (now.size() == kControls, "%d controls", now.size());
    for (const char* version : kVersions)
    {
        juce::StringArray old;
        old.addLines (dir.getChildFile (juce::String ("layout-") + version + ".txt").loadFileAsString());
        old.removeEmptyStrings();
        CHECK (old.size() > 0 && now.size() >= old.size(), "golden list %s: %d", version, old.size());
        for (int i = 0; i < old.size() && i < now.size(); ++i)
            CHECK (now[i] == old[i], "control %d changed since %s: %s", i, version, now[i].toRawUTF8());
        const auto xml = juce::parseXML (dir.getChildFile (juce::String ("state-") + version + ".xml"));
        CHECK (xml != nullptr, "golden state %s readable", version);
        if (xml == nullptr) continue;
        Processor fresh;
        juce::MemoryBlock mb;
        juce::AudioProcessor::copyXmlToBinary (*xml, mb);
        fresh.setStateInformation (mb.getData(), (int) mb.getSize());
        const auto loaded = allParams (fresh);
        int same = 0;
        for (int i = 0; i < old.size() && i < (int) loaded.size(); ++i)
            same += get (loaded[(size_t) i]) == goldenValue (loaded[(size_t) i], i) ? 1 : 0;
        CHECK (same == old.size() && fresh.getZoom() == 3, "project saved by %s: %d of %d controls as saved", version, same, old.size());

        // the same project loaded into an instance that has been used: controls the old version did not have go to
        // their defaults, so it plays as it did
        Processor used;
        for (auto* p : allParams (used)) if (! isButton (p->paramID)) p->setValueNotifyingHost (0.63f);
        used.setCurrentProgram (4);
        used.setStateInformation (mb.getData(), (int) mb.getSize());
        const auto after = allParams (used);
        for (int i = 0; i < (int) after.size(); ++i)
        {
            auto* p = after[(size_t) i];
            const int wanted = i < old.size() ? goldenValue (p, i) : juce::roundToInt (p->convertFrom0to1 (p->getDefaultValue()));
            CHECK (get (p) == wanted, "%s project into a used instance: %s is %d, not %d", version, p->paramID.toRawUTF8(), get (p), wanted);
        }
        CHECK (used.shownPreset() == (juce::String (version) == "0.1.0" ? -1 : 0), "%s project: preset %d", version, used.shownPreset());
    }
}

// ------------------------------------------------------------------------------------------------ 2, 3. MIDI

static void testMidi()
{
    {
        Processor proc;
        CHECK (proc.isMidiEffect() && proc.acceptsMidi() && proc.producesMidi(), "MIDI effect");
        CHECK (proc.getTotalNumInputChannels() == 0 && proc.getTotalNumOutputChannels() == 0, "no audio buses");
        CHECK (proc.getLatencySamples() == 0 && std::abs (proc.getTailLengthSeconds()) < 1.0e-9, "no latency, no tail");
    }
    {   // a new instance walks through steps 1 to 16, one 1/16 note each
        Rig rig;
        std::vector<int> want;
        for (int i = 0; i < 16; ++i) want.push_back (yard::stepNote (yard::Settings(), i));
        CHECK (pitches (rig.play (96000 - 100)) == want, "the default bar");
    }
    {   // the settings used in the README and the test list: horizontal /1, vertical /3, horizontal jump /7
        Rig rig;
        set (rig.proc, SyParams::send, 1); set (rig.proc, SyParams::clockIds[1], 4); set (rig.proc, SyParams::jumpIds[0], 9);
        auto got = pitches (rig.play (6000 * 16 + 100));
        for (auto& p : got) p -= 35;
        CHECK (got == (std::vector<int> { 1, 2, 3, 8, 5, 6, 11, 10, 11, 16, 13, 14, 3, 4, 1, 6, 7 }), "the README's example");
    }
    // every control reaches the engine: random settings through the plugin and through the engine alone
    std::mt19937 rng (5);
    struct Alone final : yard::Sink
    {
        std::vector<std::pair<long long, int>> events; long long at = 0;
        void note (int offset, bool on, int, int pitch, int velocity) override { events.push_back ({ at + offset, (on ? 1000 * velocity : -1) * 128 + pitch }); }
    };
    for (int run = 0; run < 40; ++run)
    {
        Rig rig;
        for (auto* p : allParams (rig.proc)) if (! isButton (p->paramID)) p->setValueNotifyingHost ((float) (rng() % 1001) / 1000.0f);
        yard::Settings s = rig.proc.getReader().read();
        yard::Engine engine;
        Alone alone;
        const auto got = rig.play (96000 * 2);
        for (long long pos = 0; pos < 96000 * 2; pos += 512)
        {
            yard::Block b;
            b.playing = b.havePosition = true; b.numSamples = (int) juce::jmin<long long> (512, 96000 * 2 - pos); b.ppq = (double) pos / 24000.0;
            b.loopEnd = 4.0;
            alone.at = pos;
            engine.process (s, b, alone);
        }
        std::vector<std::pair<long long, int>> plugin;
        for (auto& o : got) plugin.push_back ({ o.sample, (o.m.isNoteOn() ? 1000 * o.m.getVelocity() : -1) * 128 + o.m.getNoteNumber() });
        CHECK (plugin == alone.events, "run %d: plugin and engine differ (%zu, %zu)", run, plugin.size(), alone.events.size());
    }
    // everything that comes in goes out unchanged, at its position, playing, stopped or bypassed
    for (int mode = 0; mode < 3; ++mode)
    {
        Rig rig;
        rig.head.playing = mode != 1;
        juce::MidiBuffer in;
        in.addEvent (juce::MidiMessage::noteOn (3, 61, (juce::uint8) 77), 5);
        in.addEvent (juce::MidiMessage::controllerEvent (2, 74, 33), 40);
        in.addEvent (juce::MidiMessage::pitchWheel (1, 12000), 40);
        const juce::uint8 sysex[] = { 0x7d, 1, 2, 3 };
        in.addEvent (juce::MidiMessage::createSysExMessage (sysex, 4), 200);
        in.addEvent (juce::MidiMessage::noteOff (3, 61), 300);
        const auto out = rig.run (512, in, mode == 2);
        for (const auto meta : in)
        {
            bool found = false;
            for (auto& o : out)
                found = found || (o.pos == meta.samplePosition && o.m.getRawDataSize() == meta.numBytes && std::memcmp (o.m.getRawData(), meta.data, (size_t) meta.numBytes) == 0);
            CHECK (found, "mode %d: an incoming message at %d is missing or changed", mode, meta.samplePosition);
        }
        if (mode != 0) CHECK ((int) out.size() == in.getNumEvents(), "mode %d: nothing added", mode);
    }
    // ways to end the note
    for (int way = 0; way < 7; ++way)
    {
        Rig rig;
        rig.play (7000, 100);
        CHECK (rig.sounding() == 1, "sounding (way %d)", way);
        juce::MidiBuffer in;
        if (way == 0) rig.head.playing = false;
        if (way == 2) rig.proc.reset();
        if (way == 3) rig.proc.prepareToPlay (48000.0, 512);
        if (way == 4) rig.proc.releaseResources();
        if (way == 5) in.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        if (way == 6) in.addEvent (juce::MidiMessage::allSoundOff (1), 0);
        const auto out = rig.run (64, in, way == 1);
        CHECK (! out.empty(), "way %d", way);
        int offs = 0; for (auto& o : out) offs += o.m.isNoteOff() ? 1 : 0;
        CHECK (offs == 1, "way %d: %d note-offs", way, offs);
    }
    // a click on Reset Now that is shorter than a block still resets, once
    {
        Rig r;
        set (r.proc, SyParams::send, 1);
        r.play (6000 * 5 + 500);
        set (r.proc, SyParams::resetButton, 1); set (r.proc, SyParams::resetButton, 0);
        CHECK (pitches (r.run (256)) == (std::vector<int> { 36 }), "Reset Now goes from step 6 to step 1");
        CHECK (pitches (r.run (256)).empty(), "and only once");
    }
    // a click on Jump Now that is shorter than a block still jumps, once
    Rig rig;
    set (rig.proc, SyParams::send, 1);
    rig.play (6000 * 5 + 500);                                      // step 6
    set (rig.proc, SyParams::jumpNowIds[0], 1); set (rig.proc, SyParams::jumpNowIds[0], 0);
    CHECK (pitches (rig.run (256)) == (std::vector<int> { 42 }), "Jump Now goes from step 6 to step 7");
    CHECK (pitches (rig.run (256)).empty(), "and only once");
}

// ------------------------------------------------------------------------------------------------ 4. fuzz

static void testFuzz (unsigned seed)
{
    std::mt19937 rng (seed);
    auto pick = [&rng] (int lo, int hi) { return lo + (int) (rng() % (unsigned) (hi - lo + 1)); };
    int blocks = 0; long long notes = 0;
    for (int run = 0; run < 60; ++run)
    {
        Rig rig;
        const auto params = allParams (rig.proc);
        rig.head.playing = true;
        for (int block = 0; block < 500; ++block, ++blocks)
        {
            if (pick (0, 2) == 0)
                for (int k = pick (1, 6); k > 0; --k)
                    params[(size_t) pick (0, (int) params.size() - 1)]->setValueNotifyingHost ((float) pick (0, 1000) / 1000.0f);
            if (pick (0, 40) == 0) rig.head.playing = ! rig.head.playing;
            if (pick (0, 40) == 0) rig.head.ppq = pick (-16, 200) * 0.25;
            if (pick (0, 40) == 0) rig.head.bpm = pick (20, 400);
            if (pick (0, 40) == 0) { rig.head.looping = ! rig.head.looping; rig.head.loopStart = pick (0, 16) * 0.5; rig.head.loopEnd = rig.head.loopStart + pick (1, 16) * 0.25; }
            if (pick (0, 200) == 0) rig.proc.reset();
            juce::MidiBuffer in;
            if (pick (0, 100) == 0) in.addEvent (juce::MidiMessage::allNotesOff (pick (1, 16)), 0);
            notes += (long long) pitches (rig.run (pick (0, 20) == 0 ? pick (0, 2) : pick (1, 4096), in, pick (0, 60) == 0)).size();
        }
        rig.head.playing = false;
        rig.run (512);
        CHECK (rig.sounding() == 0, "run %d: %d notes stuck", run, rig.sounding());
    }
    CHECK (notes > 1500, "the fuzz played %lld notes", notes);
    std::printf ("stuck-note fuzz (seed %u): %d blocks, %lld notes, none stuck\n", seed, blocks, notes);
}

// ------------------------------------------------------------------------------------------------ 5. state

static void testPresetsAndRandomize()
{
    Processor proc;
    CHECK (proc.getNumPrograms() == yard::presets::kNumPresets && proc.getCurrentProgram() == 0 && proc.shownPreset() == 0, "starts on Init");
    CHECK (yard::presets::matches (proc.getReader().read(), 0), "a new instance is Init");
    // the player's own set-up, which no preset may touch
    set (proc, SyParams::key, 3); set (proc, SyParams::scale28, 13); set (proc, SyParams::scale, 2);
    set (proc, SyParams::lowest, 50); set (proc, SyParams::velocity, 61); set (proc, SyParams::start, 1);
    for (int i : { 3, 7, 12, 1, 0, 5 })
    {
        proc.setCurrentProgram (i);
        const auto s = proc.getReader().read();
        CHECK (yard::presets::matches (s, i) && proc.shownPreset() == i && proc.getCurrentProgram() == i, "preset %d", i);
        CHECK (s.key == 3 && s.scale28 == 13 && s.scale == 2 && s.lowest == 50 && s.velocity == 61 && s.start == 1, "preset %d set-up", i);
        juce::MemoryBlock mb;
        proc.getStateInformation (mb);
        Processor other;
        other.setStateInformation (mb.getData(), (int) mb.getSize());
        CHECK (other.shownPreset() == i && yard::presets::matches (other.getReader().read(), i), "preset %d saved", i);
    }
    juce::Random random (1234);
    std::map<juce::String, int> before;
    for (auto* p : allParams (proc)) before[p->paramID] = get (p);
    std::set<int> values;
    int changed = 0;
    for (int n = 0; n < 50; ++n)
    {
        proc.randomizePitches (random);
        for (int i = 0; i < 16; ++i) values.insert (get (param (proc, SyParams::pitchId (i))));
    }
    for (auto* p : allParams (proc))
        if (get (p) != before[p->paramID])
        {
            ++changed;
            CHECK (p->paramID.startsWith ("step"), "Randomize changed %s", p->paramID.toRawUTF8());
        }
    CHECK (changed >= 14 && values.size() == 121, "%d changed, %zu values", changed, values.size());
}

static void testState()
{
    Rig a, b;
    const auto params = allParams (a.proc);
    for (int i = 0; i < (int) params.size(); ++i) set (a.proc, params[(size_t) i]->paramID, goldenValue (params[(size_t) i], i + 5));
    set (a.proc, SyParams::jumpNowIds[0], 1); set (a.proc, SyParams::resetButton, 1);
    a.proc.setZoom (4);
    juce::MemoryBlock mb;
    a.proc.getStateInformation (mb);
    b.proc.setStateInformation (mb.getData(), (int) mb.getSize());
    const auto other = allParams (b.proc);
    for (int i = 0; i < (int) params.size(); ++i)
        if (! isButton (params[(size_t) i]->paramID))
            CHECK (get (params[(size_t) i]) == get (other[(size_t) i]), "%s after reload", params[(size_t) i]->paramID.toRawUTF8());
    CHECK (get (param (b.proc, SyParams::jumpNowIds[0])) == 0, "a pressed button is not saved");
    CHECK (get (param (b.proc, SyParams::resetButton)) == 0, "nor is Reset Now");
    CHECK (b.proc.getZoom() == 4, "size saved");

    Processor p;
    CHECK (SyParams::noteName (36) == "C1" && SyParams::noteName (51) == "D#2" && SyParams::noteName (45) == "A1" && SyParams::noteName (60) == "C3", "note names");
    CHECK (param (p, SyParams::lowest)->getCurrentValueAsText() == "A1", "lowest note text");
    for (auto* prm : allParams (p))                                 // the text Logic shows, typed back
        for (int i = 0; i <= 20; ++i)
        {
            const auto shown = prm->getText ((float) i / 20.0f, 32);
            const auto back = prm->getText (prm->getValueForText (shown), 32);
            CHECK (back == shown, "%s: \"%s\" typed back gives \"%s\"", prm->paramID.toRawUTF8(), shown.toRawUTF8(), back.toRawUTF8());
        }
}

// ------------------------------------------------------------------------------------------------ 6. the panel

struct Shown
{
    Rig rig;
    std::unique_ptr<juce::AudioProcessorEditor> ed;
    SwitchyardPanel* panel = nullptr;
    void open()
    {
        ed.reset (rig.proc.createEditorAndMakeActive());
        panel = &dynamic_cast<SwitchyardAudioProcessorEditor*> (ed.get())->getPanel();
        panel->refreshNow();
    }
    juce::Component* find (const juce::String& id)
    {
        for (auto* c : panel->getChildren()) if (c->getComponentID() == id) return c;
        return nullptr;
    }
    std::vector<juce::Component*> controls()
    {
        std::vector<juce::Component*> v;
        for (auto* c : panel->getChildren()) if (c != &panel->getBackdrop() && c != &panel->getLive()) v.push_back (c);
        return v;
    }
    ~Shown() { if (ed != nullptr) rig.proc.editorBeingDeleted (ed.get()); }
};

static const char* const kScenes[] = { "1-new-instance", "2-approved-draft", "3-gates", "4-as-described", "5-widest-texts", "6-preset" };
static void arrange (Shown& s, int scene)
{
    using namespace SyParams;
    auto& p = s.rig.proc;
    if (scene == 1 || scene == 2 || scene == 3) { set (p, clockIds[1], 4); set (p, jumpIds[0], 9); set (p, gateId (3), 0); set (p, gateId (12), 0); }
    if (scene == 2) set (p, send, 1);
    if (scene == 3) { set (p, jumpRule, 1); set (p, cv, 1); set (p, start, 1); set (p, sameStep, 1); set (p, jumpLengthIds[1], 1); }
    if (scene == 4)
    {
        for (int a = 0; a < 2; ++a) { set (p, clockIds[a], 13); set (p, directionIds[a], 1); set (p, jumpIds[a], 14); }
        set (p, lowest, 82); set (p, range, 4); set (p, key, 10); set (p, scale, 3); set (p, length, 1); set (p, velocity, 127);
        for (int i = 0; i < 16; ++i) set (p, pitchId (i), 120);
    }
    if (scene == 4)
    {
        set (p, scale28, 13); set (p, resetEvery, 15); set (p, seed, 999); set (p, chanceIds[0], 100); set (p, chanceIds[1], 100);
    }
    if (scene == 5) { s.rig.proc.setCurrentProgram (8); set (p, scale28, 8); set (p, resetEvery, 11); }
    if (scene != 0) s.rig.play (6000 * 16 + 1000);
}

static std::vector<SyStyle::TextBox> collectTexts (Shown& s)
{
    std::vector<SyStyle::TextBox> texts;
    juce::Image img (juce::Image::ARGB, SwitchyardPanel::W, SwitchyardPanel::H, true);
    SyStyle::textLog = &texts;
    for (auto* c : s.panel->getChildren())
    {
        juce::Graphics g (img);
        g.setOrigin (c->getPosition());
        c->paint (g);
    }
    SyStyle::textLog = nullptr;
    return texts;
}

static juce::MouseEvent mouse (juce::Component& c, juce::Point<float> at, juce::Point<float> down)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, juce::MouseInputSource::defaultPressure,
             juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX,
             juce::MouseInputSource::defaultTiltY, &c, &c, now, down, now, 1, at != down };
}

static void testPanel()
{
    using namespace SyStyle;
    {
        Shown s;
        s.open();
        CHECK (s.ed->getWidth() == 1000 && s.ed->getHeight() == 672, "design size");
        for (int z = 0; z < Processor::kNumZooms; ++z)
        {
            s.panel->getZoomMenu().setSelectedId (z + 1, juce::sendNotificationSync);
            CHECK (s.ed->getWidth() == juce::roundToInt (1000.0f * Processor::kZooms[z]) && s.rig.proc.getZoom() == z, "zoom %d", z);
        }
        s.rig.proc.setZoom (0);                                     // a project with another size, loaded with the window open
        s.panel->refreshNow();
        CHECK (s.ed->getWidth() == 750, "the window follows a loaded size");
    }
    const float tw = widthOf ("SWITCHYARD", titleFont());
    CHECK (tw > 150.0f && tw + 16.0f < ornamentRightStart - ornamentLeftEnd, "title width %.1f", tw);

    {   // no controls overlap; every control is there
        Shown s;
        s.open();
        const auto controls = s.controls();
        // every control but the old Scale one (the Scale menu stands for both), plus Zoom, Preset and Randomize
        CHECK ((int) controls.size() == kControls - 1 + 3, "%zu controls on the panel", controls.size());
        for (size_t i = 0; i < controls.size(); ++i)
        {
            CHECK (s.panel->getLocalBounds().contains (controls[i]->getBounds()), "inside the panel");
            for (size_t j = i + 1; j < controls.size(); ++j)
                CHECK (! controls[i]->getBounds().intersects (controls[j]->getBounds()), "%s and %s overlap",
                       controls[i]->getComponentID().toRawUTF8(), controls[j]->getComponentID().toRawUTF8());
        }
        for (auto* p : allParams (s.rig.proc))
            if (p->paramID != SyParams::scale) CHECK (s.find (p->paramID) != nullptr, "%s has no control", p->paramID.toRawUTF8());
    }

    for (int scene = 0; scene < (int) juce::numElementsInArray (kScenes); ++scene)      // texts
    {
        Shown s;
        arrange (s, scene);
        s.open();
        const auto texts = collectTexts (s);
        CHECK (texts.size() > 90, "%s: %zu texts", kScenes[scene], texts.size());
        for (size_t i = 0; i < texts.size(); ++i)
        {
            const auto& a = texts[i];
            CHECK (juce::Rectangle<float> (2.0f, 2.0f, 996.0f, 668.0f).contains (a.box), "%s: \"%s\" leaves the panel", kScenes[scene], a.text.toRawUTF8());
            for (size_t j = i + 1; j < texts.size(); ++j)
                CHECK (! a.box.reduced (0.0f, 0.4f).intersects (texts[j].box.reduced (0.0f, 0.4f)), "%s: \"%s\" touches \"%s\"",
                       kScenes[scene], a.text.toRawUTF8(), texts[j].text.toRawUTF8());
            if (! a.inControl)
                for (auto* c : s.controls())
                    CHECK (! c->getBounds().toFloat().intersects (a.box), "%s: \"%s\" runs into %s", kScenes[scene], a.text.toRawUTF8(), c->getComponentID().toRawUTF8());
        }
        for (auto* c : s.controls())
        {
            if (auto* box = dynamic_cast<juce::ComboBox*> (c))
                for (int i = 0; i < box->getNumItems(); ++i)
                    CHECK (widthOf (box->getItemText (i), SyLookAndFeel::comboFont()) <= SyLookAndFeel::comboRoom (box->getWidth()),
                           "menu entry \"%s\" too wide (%.1f of %.1f)", box->getItemText (i).toRawUTF8(),
                           widthOf (box->getItemText (i), SyLookAndFeel::comboFont()), SyLookAndFeel::comboRoom (box->getWidth()));
            if (auto* two = dynamic_cast<SySwitch*> (c))
                for (int i = 0; i < 2; ++i)
                    CHECK (widthOf (two->getLabel (i), SySwitch::labelFont()) + 10.0f <= two->widthOfChoice (i), "choice \"%s\" too wide (%.1f of %.1f)",
                           two->getLabel (i).toRawUTF8(), widthOf (two->getLabel (i), SySwitch::labelFont()), two->widthOfChoice (i));
        }
    }

    // the lit step and the note names are what plays
    for (int scene = 1; scene < 4; ++scene)
    {
        Shown s;
        arrange (s, scene);
        s.open();
        int compared = 0, wrong = 0;
        for (int block = 0; block < 800; ++block)
        {
            const auto got = pitches (s.rig.run (256));
            s.panel->refreshNow();
            if (got.empty()) continue;
            ++compared;
            wrong += s.panel->shownStep() < 0 || SyParams::noteName (got.back()) != s.panel->shownNote (s.panel->shownStep()) ? 1 : 0;
        }
        CHECK (compared > 20 && wrong == 0, "%s: %d of %d shown steps differ from what played", kScenes[scene], wrong, compared);
        s.rig.head.playing = false;
        s.rig.run (256);
        s.panel->refreshNow();
        CHECK (s.panel->shownStep() == -1, "nothing lit when stopped");
    }

    {   // the mouse: every control changes its own setting and nothing else
        Shown s;
        s.open();
        for (auto* p : allParams (s.rig.proc))
        {
            if (p->paramID == SyParams::scale) continue;            // shown by the Scale menu: tried below
            std::map<juce::String, int> before;
            for (auto* q : allParams (s.rig.proc)) before[q->paramID] = get (q);
            auto* c = s.find (p->paramID);
            const auto r = c->getLocalBounds().toFloat();
            int during = -1;
            if (auto* box = dynamic_cast<juce::ComboBox*> (c))
                box->setSelectedItemIndex ((box->getSelectedItemIndex() + 1) % box->getNumItems(), juce::sendNotificationSync);
            else if (dynamic_cast<SySwitch*> (c) != nullptr)
            {
                const juce::Point<float> at (before[p->paramID] == 0 ? r.getRight() - 4.0f : 4.0f, r.getCentreY());
                c->mouseDown (mouse (*c, at, at)); c->mouseUp (mouse (*c, at, at));
            }
            else
            {
                const auto at = r.getCentre(), up = at.translated (0.0f, before[p->paramID] > 60 ? 30.0f : -20.0f);
                c->mouseDown (mouse (*c, at, at));
                during = get (p);
                if (! isButton (p->paramID) && dynamic_cast<SyLampSwitch*> (c) == nullptr) c->mouseDrag (mouse (*c, up, at));
                c->mouseUp (mouse (*c, up, at));
            }
            for (auto* q : allParams (s.rig.proc))
                if (q != p) CHECK (get (q) == before[q->paramID], "%s also changed %s", p->paramID.toRawUTF8(), q->paramID.toRawUTF8());
            if (isButton (p->paramID)) CHECK (during == 1 && get (p) == 0, "%s is on only while pressed", p->paramID.toRawUTF8());
            else CHECK (get (p) != before[p->paramID], "%s does not react", p->paramID.toRawUTF8());
        }
    }

    {   // the Scale, Preset and Randomize controls
        Shown s;
        s.open();
        auto& scales = s.panel->getScaleMenu();
        CHECK (scales.getNumItems() == 28 && scales.getText() == "Minor Pentatonic", "shows the old scale: %s", scales.getText().toRawUTF8());
        for (int old = 0; old < yard::kNumScales; ++old)
        {
            set (s.rig.proc, SyParams::scale, old);
            s.panel->refreshNow();
            CHECK (scales.getSelectedId() == yard::kOldScaleIn28[old] && get (param (s.rig.proc, SyParams::scale28)) == 0, "old scale %d", old);
        }
        scales.setSelectedId (13, juce::sendNotificationSync);
        CHECK (get (param (s.rig.proc, SyParams::scale28)) == 13, "the menu writes Scale 28");

        auto& presets = s.panel->getPresetMenu();
        CHECK (presets.getNumItems() == yard::presets::kNumPresets && presets.getText() == "Init", "%s", presets.getText().toRawUTF8());
        presets.setSelectedId (3, juce::sendNotificationSync);
        s.panel->refreshNow();
        CHECK (s.rig.proc.shownPreset() == 2 && presets.getText() == "Jumping Sevens", "%s", presets.getText().toRawUTF8());
        CHECK (scales.getSelectedId() == 13, "a preset keeps the scale");

        auto* r = s.find ("randomize");
        const auto at = r->getLocalBounds().toFloat().getCentre();
        const int firstPitches = get (param (s.rig.proc, SyParams::pitchId (0))) * 1000 + get (param (s.rig.proc, SyParams::pitchId (1)));
        r->mouseDown (mouse (*r, at, at)); r->mouseUp (mouse (*r, at, at));
        s.panel->refreshNow();
        CHECK (get (param (s.rig.proc, SyParams::pitchId (0))) * 1000 + get (param (s.rig.proc, SyParams::pitchId (1))) != firstPitches, "randomized");
        CHECK (presets.getText() == "Jumping Sevens (edited)" && presets.getSelectedId() == 0, "%s", presets.getText().toRawUTF8());
        presets.setSelectedId (3, juce::sendNotificationSync);       // the same one again puts it back
        s.panel->refreshNow();
        CHECK (presets.getText() == "Jumping Sevens" && yard::presets::matches (s.rig.proc.getReader().read(), 2), "loaded again");
    }

    for (float scale : { 1.0f, 2.0f })                              // drawing cost
    {
        Shown s;
        s.rig.proc.setZoom (scale > 1.5f ? 4 : 1);
        s.rig.play (48000);
        s.open();
        juce::Image img (juce::Image::ARGB, s.ed->getWidth(), s.ed->getHeight(), true);
        auto timeIt = [&] (const std::vector<juce::Rectangle<int>>& areas, int n)
        {
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < n; ++i)
            {
                if (areas.empty()) { juce::Graphics g (img); s.ed->paintEntireComponent (g, true); }
                for (const auto& a : areas)
                {
                    juce::Graphics g (img);
                    g.reduceClipRegion (a.toFloat().transformedBy (juce::AffineTransform::scale (scale)).getSmallestIntegerContainer());
                    s.ed->paintEntireComponent (g, true);
                }
            }
            return std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count() / n;
        };
        std::vector<juce::Rectangle<int>> usual { SwitchyardPanel::historyArea() };     // the play position moving one step
        for (int step : { 5, 10 }) for (const auto& a : SwitchyardPanel::trackAreas (step)) usual.push_back (a);
        s.panel->getBackdrop().setBufferedToImage (false);
        timeIt ({}, 3);
        const double whole = timeIt ({}, 20);
        s.panel->getBackdrop().setBufferedToImage (true);
        timeIt (usual, 3);
        const double tick = timeIt (usual, 60);
        std::printf ("::notice title=panel drawing::size %.0f%%: one step %.2f ms, whole panel %.2f ms\n", scale * 100.0f, tick, whole);
        CHECK (tick < 0.6 * whole && tick < 10.0, "size %.0f%%: one step takes %.2f ms, the whole panel %.2f ms", scale * 100.0f, tick, whole);
    }
}

static void writeSnapshots (const juce::File& dir)
{
    dir.createDirectory();
    auto write = [&] (Shown& s, const juce::String& name)
    {
        const auto image = s.ed->createComponentSnapshot (s.ed->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        juce::FileOutputStream os (dir.getChildFile (name));
        os.setPosition (0); os.truncate();
        png.writeImageToStream (image, os);
        std::printf ("wrote %s\n", name.toRawUTF8());
    };
    for (int scene = 0; scene < (int) juce::numElementsInArray (kScenes); ++scene)
    {
        Shown s;
        arrange (s, scene);
        s.rig.proc.setZoom (3);
        s.open();
        write (s, juce::String ("panel-") + kScenes[scene] + ".png");
    }
    for (int z : { 0, 1, 4 })
    {
        Shown s;
        arrange (s, 1);
        s.rig.proc.setZoom (z);
        s.open();
        write (s, "panel-size-" + juce::String (juce::roundToInt (Processor::kZooms[z] * 100.0f)) + ".png");
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    bool writeGolden = false;
    for (int i = 1; i < argc; ++i)
    {
        if (juce::String (argv[i]) == "--write-golden") writeGolden = true;
        if (juce::String (argv[i]) == "--snapshot" && i + 1 < argc)
        {
            writeSnapshots (juce::File::getCurrentWorkingDirectory().getChildFile (argv[i + 1]));
            return 0;
        }
    }
    testControlList (juce::File (SWITCHYARD_GOLDEN_DIR), writeGolden);
    if (writeGolden) return 0;
    testMidi();
    testFuzz (777);
    testFuzz (4242);
    testState();
    testPresetsAndRandomize();
    testPanel();
    std::printf ("plugin checks: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
