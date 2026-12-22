#include "PluginProcessor.h"
#include "PluginEditor.h"

bool SwitchyardDisplay::read (Snapshot& s) const
{
    const uint32_t a = seq.load (std::memory_order_acquire);
    if (a & 1u) return false;
    Snapshot r;
    r.step = step.load();
    r.count = juce::jlimit (0, yard::kHistory, count.load());
    for (int i = 0; i < yard::kHistory; ++i) r.last[i] = last[i].load();
    if (seq.load (std::memory_order_acquire) != a) return false;
    s = r;
    return true;
}

void SwitchyardDisplay::write (const Snapshot& s)
{
    seq.fetch_add (1, std::memory_order_acq_rel);
    step = s.step;
    count = s.count;
    for (int i = 0; i < yard::kHistory; ++i) last[i] = s.last[i];
    seq.fetch_add (1, std::memory_order_acq_rel);
}

SwitchyardAudioProcessor::SwitchyardAudioProcessor()
    : AudioProcessor (BusesProperties()),   // a MIDI effect: no audio buses
      apvts (*this, nullptr, "Switchyard", SyParams::createLayout()),
      reader (apvts)
{
    for (int a = 0; a < 2; ++a)
    {
        pressed[a] = false;
        apvts.addParameterListener (SyParams::jumpNowIds[a], this);
    }
    apvts.addParameterListener (SyParams::resetButton, this);
}

SwitchyardAudioProcessor::~SwitchyardAudioProcessor()
{
    for (auto* id : SyParams::jumpNowIds) apvts.removeParameterListener (id, this);
    apvts.removeParameterListener (SyParams::resetButton, this);
}

void SwitchyardAudioProcessor::parameterChanged (const juce::String& id, float value)
{
    if (value <= 0.5f) return;
    if (id == SyParams::resetButton) resetPressed = true;
    else pressed[id == SyParams::jumpNowIds[0] ? 0 : 1] = true;
}

// One complete change from inside the plugin (a preset, Randomize), as Logic's automation expects it.
void SwitchyardAudioProcessor::setValue (const juce::String& id, int value)
{
    if (auto* p = apvts.getParameter (id))
    {
        const float to = p->convertTo0to1 ((float) value);
        if (juce::exactlyEqual (p->getValue(), to)) return;
        p->beginChangeGesture();
        p->setValueNotifyingHost (to);
        p->endChangeGesture();
    }
}

void SwitchyardAudioProcessor::setCurrentProgram (int index)
{
    using namespace SyParams;
    index = juce::jlimit (0, getNumPrograms() - 1, index);
    const auto s = yard::presets::get (index);
    for (int a = 0; a < 2; ++a)
    {
        setValue (clockIds[a], s.clock[a]);
        setValue (directionIds[a], s.direction[a]);
        setValue (jumpIds[a], s.jump[a]);
        setValue (jumpLengthIds[a], s.jumpLength[a]);
        setValue (chanceIds[a], s.chance[a]);
    }
    for (int i = 0; i < 16; ++i)
    {
        setValue (pitchId (i), s.pitch[i]);
        setValue (gateId (i), s.gate[i] ? 1 : 0);
    }
    setValue (resetEvery, s.reset);
    setValue (seed, s.seed);
    setValue (send, s.send);
    setValue (cv, s.inverted ? 1 : 0);
    setValue (range, s.octaves - 1);
    setValue (length, s.length);
    setValue (sameStep, s.sameStep);
    setValue (base, s.base);
    setValue (jumpRule, s.jumpRule);
    programIndex = index;
    presetShown = index;
}

void SwitchyardAudioProcessor::randomizePitches (juce::Random& random)
{
    for (int i = 0; i < 16; ++i) setValue (SyParams::pitchId (i), random.nextInt (yard::kPitchMax + 1));
}

bool SwitchyardAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet().isDisabled() && layouts.getMainInputChannelSet().isDisabled();
}

// Logic may call these when it stops, resets or rebuilds the plugin. A MIDI effect cannot send MIDI from here, so
// the next block starts by switching off the note the plugin has sent.
void SwitchyardAudioProcessor::prepareToPlay (double rate, int)
{
    sampleRate = rate;
    pendingReset = true;
    out.ensureSize (4096);
}
void SwitchyardAudioProcessor::releaseResources() { pendingReset = true; }
void SwitchyardAudioProcessor::reset()            { pendingReset = true; }

void SwitchyardAudioProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m)          { process (m, b.getNumSamples(), false); }
void SwitchyardAudioProcessor::processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer& m)         { process (m, b.getNumSamples(), false); }
void SwitchyardAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer& m)  { process (m, b.getNumSamples(), true); }
void SwitchyardAudioProcessor::processBlockBypassed (juce::AudioBuffer<double>& b, juce::MidiBuffer& m) { process (m, b.getNumSamples(), true); }

namespace
{
    struct BufferSink final : yard::Sink
    {
        juce::MidiBuffer& buffer;
        int last;
        BufferSink (juce::MidiBuffer& b, int lastSample) : buffer (b), last (lastSample) {}
        void note (int offset, bool on, int channel, int pitch, int velocity) override
        {
            buffer.addEvent (on ? juce::MidiMessage::noteOn (channel, pitch, (juce::uint8) velocity)
                                : juce::MidiMessage::noteOff (channel, pitch),
                             juce::jlimit (0, last, offset));
        }
    };
}

// The whole MIDI path. Incoming events pass on unchanged, at their own positions; the sequencer's notes are merged in.
// All Notes Off / All Sound Off from the host ends the note SWITCHYARD has sent, and passes on.
void SwitchyardAudioProcessor::process (juce::MidiBuffer& midi, int numSamples, bool bypassed)
{
    out.clear();
    const int last = juce::jmax (0, numSamples - 1);
    BufferSink sink (out, last);

    if (pendingReset.exchange (false))
        engine.reset();

    bool panic = false;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        panic = panic || m.isAllNotesOff() || m.isAllSoundOff();
    }

    if (bypassed)
    {
        engine.bypass (sink);
    }
    else
    {
        if (panic) engine.allNotesOff (sink);

        yard::Block block;
        block.numSamples = numSamples;
        block.sampleRate = sampleRate;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                block.playing = pos->getIsPlaying();
                if (auto bpm = pos->getBpm()) lastBpm = *bpm;
                if (auto ppq = pos->getPpqPosition()) { block.ppq = *ppq; block.havePosition = true; }
                if (auto loop = pos->getLoopPoints())
                {
                    block.looping = pos->getIsLooping();
                    block.loopStart = loop->ppqStart;
                    block.loopEnd = loop->ppqEnd;
                }
            }
        block.bpm = lastBpm;
        if (numSamples > 0)
            for (int a = 0; a < 2; ++a)
            {
                block.jumpPressed[a] = pressed[a].exchange (false);
                block.jumpHeld[a] = reader.jumpNow (a);
            }
        if (numSamples > 0) block.resetPressed = resetPressed.exchange (false);
        engine.process (reader.read(), block, sink);
    }

    for (const auto meta : midi)
        out.addEvent (meta.getMessage(), juce::jlimit (0, last, meta.samplePosition));
    midi.swapWith (out);

    SwitchyardDisplay::Snapshot shown;
    shown.step = ! bypassed && engine.started() ? engine.currentStep() : -1;
    shown.count = engine.historyCount();
    for (int i = 0; i < shown.count; ++i) shown.last[i] = engine.history (i);
    display.write (shown);
}

void SwitchyardAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("zoom", zoom.load(), nullptr);
    if (presetShown.load() >= 0)
        state.setProperty ("preset", presetShown.load(), nullptr);
    for (auto* id : { SyParams::jumpNowIds[0], SyParams::jumpNowIds[1], SyParams::resetButton })   // a pressed button is not part of a project
    {
        auto child = state.getChildWithProperty ("id", id);
        if (child.isValid()) child.setProperty ("value", 0.0f, nullptr);
    }
    if (auto xml = state.createXml())
    {
        xml->setAttribute ("pluginVersion", JucePlugin_VersionString);
        copyXmlToBinary (*xml, destData);
    }
}

void SwitchyardAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            if (tree.hasProperty ("zoom")) setZoom ((int) tree["zoom"]);
            // A project from an earlier version does not mention the newer controls. They go to their defaults (which
            // play as that version did), not to whatever this instance had before.
            for (auto* p : getParameters())
                if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
                    if (! tree.getChildWithProperty ("id", r->paramID).isValid())
                    {
                        juce::ValueTree child ("PARAM");
                        child.setProperty ("id", r->paramID, nullptr);
                        child.setProperty ("value", r->convertFrom0to1 (r->getDefaultValue()), nullptr);
                        tree.appendChild (child, nullptr);
                    }
            apvts.replaceState (tree);
            const int shown = tree.hasProperty ("preset") ? juce::jlimit (0, getNumPrograms() - 1, (int) tree["preset"]) : -1;
            presetShown = shown;
            programIndex = juce::jmax (0, shown);
        }
}

juce::AudioProcessorEditor* SwitchyardAudioProcessor::createEditor() { return new SwitchyardAudioProcessorEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SwitchyardAudioProcessor(); }
