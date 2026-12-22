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
}

SwitchyardAudioProcessor::~SwitchyardAudioProcessor()
{
    for (auto* id : SyParams::jumpNowIds) apvts.removeParameterListener (id, this);
}

void SwitchyardAudioProcessor::parameterChanged (const juce::String& id, float value)
{
    if (value > 0.5f) pressed[id == SyParams::jumpNowIds[0] ? 0 : 1] = true;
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
    for (auto* id : SyParams::jumpNowIds)               // a button being pressed is not part of a project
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
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* SwitchyardAudioProcessor::createEditor() { return new SwitchyardAudioProcessorEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SwitchyardAudioProcessor(); }
