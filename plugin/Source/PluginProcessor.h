// The SWITCHYARD plugin: an AU MIDI effect (type aumi) for Logic's MIDI FX slot. No audio.
// The wrapper hands the engine the song position and the control values; the engine hands notes back.
// Whatever arrives on the MIDI input is passed on unchanged.

#pragma once

#include "Parameters.h"
#include <yard/Presets.h>
#include <atomic>

// What the panel shows (written by the audio thread, read by the panel).
struct SwitchyardDisplay
{
    struct Snapshot
    {
        int step = -1;                                  // 0..15, or -1: nothing playing
        int count = 0;                                  // how many of the last 16 steps are filled in
        int last[yard::kHistory] = {};
        bool operator== (const Snapshot& o) const
        {
            if (step != o.step || count != o.count) return false;
            for (int i = 0; i < count; ++i) if (last[i] != o.last[i]) return false;
            return true;
        }
    };
    bool read (Snapshot&) const;                        // false if it was being written (try again next frame)
    void write (const Snapshot&);
private:
    std::atomic<uint32_t> seq { 0 };                    // odd while being written
    std::atomic<int> step { -1 }, count { 0 }, last[yard::kHistory] {};
};

class SwitchyardAudioProcessor final : public juce::AudioProcessor,
                                       private juce::AudioProcessorValueTreeState::Listener
{
public:
    SwitchyardAudioProcessor();
    ~SwitchyardAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Switchyard"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }

    // Programs = the Preset menu (engine Presets.h). A preset never changes Key, Scale, Lowest Note, Velocity or Start.
    int getNumPrograms() override { return yard::presets::kNumPresets; }
    int getCurrentProgram() override { return programIndex.load(); }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int i) override { return yard::presets::name (juce::jlimit (0, getNumPrograms() - 1, i)); }
    void changeProgramName (int, const juce::String&) override {}
    // The preset chosen last (saved with the project), or -1 if a saved state does not say (a 0.1.0 project).
    int shownPreset() const { return presetShown.load(); }

    // The Randomize button: new values for the 16 step pitches, and nothing else.
    void randomizePitches (juce::Random&);

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getValueTreeState() { return apvts; }
    const SyParams::Reader& getReader() const { return reader; }
    const SwitchyardDisplay& getDisplay() const { return display; }

    // The panel's zoom (saved with the project). Index into kZooms.
    static constexpr int kNumZooms = 5;
    static constexpr float kZooms[kNumZooms] = { 0.75f, 1.0f, 1.25f, 1.5f, 2.0f };
    static constexpr int kDefaultZoom = 1;
    int getZoom() const { return zoom.load(); }
    void setZoom (int z) { zoom = juce::jlimit (0, kNumZooms - 1, z); }

private:
    juce::AudioProcessorValueTreeState apvts;
    SyParams::Reader reader;
    yard::Engine engine;                                // used by the audio thread only
    juce::MidiBuffer out;
    std::atomic<bool> pendingReset { false };
    std::atomic<bool> pressed[2], resetPressed { false };   // Jump / Reset Now went down; kept so a quick click is never missed
    std::atomic<int> programIndex { 0 }, presetShown { 0 };
    std::atomic<int> zoom { kDefaultZoom };
    double sampleRate = 48000.0, lastBpm = 120.0;
    SwitchyardDisplay display;

    void parameterChanged (const juce::String& id, float value) override;
    void setValue (const juce::String& id, int value);
    void process (juce::MidiBuffer& midi, int numSamples, bool bypassed);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SwitchyardAudioProcessor)
};
