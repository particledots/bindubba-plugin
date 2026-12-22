// The SWITCHYARD panel (GUI draft 1, approved 2026-12-21). Laid out at 1000 x 672 units and scaled to the window by the
// Zoom menu (75% to 200%).
//
// Three layers, so the panel stays light to draw:
//   - backdrop: the fixed artwork, drawn once into a stored picture;
//   - live: the lit row and column, rings, step names and the last 16 steps. 30 times a second it is told to redraw only
//     what has changed;
//   - the controls.

#pragma once

#include "PluginProcessor.h"
#include "Controls.h"

class SwitchyardPanel final : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = SyStyle::panelW, H = SyStyle::panelH;
    explicit SwitchyardPanel (SwitchyardAudioProcessor&);
    ~SwitchyardPanel() override;

    std::function<void (int)> onZoomChosen;
    juce::ComboBox& getZoomMenu() { return zoomMenu; }
    juce::ComboBox& getPresetMenu() { return presetMenu; }
    juce::ComboBox& getScaleMenu() { return scaleMenu; }

    // For the check program.
    juce::Component& getBackdrop() { return backdrop; }
    juce::Component& getLive() { return live; }
    void refreshNow() { timerCallback(); }
    int shownStep() const { return state.d.step; }
    juce::String shownNote (int step) const { return SyParams::noteName (yard::stepNote (state.s, step)); }
    static juce::Array<juce::Rectangle<int>> trackAreas (int step);     // what is redrawn when a step is lit or left
    static juce::Rectangle<int> historyArea();

private:
    struct Layer : juce::Component
    {
        std::function<void (juce::Graphics&)> draw;
        void paint (juce::Graphics& g) override { if (draw) draw (g); }
    };
    struct State { yard::Settings s; SwitchyardDisplay::Snapshot d; };

    SwitchyardAudioProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    SyLookAndFeel lnf;
    Layer backdrop, live;

    juce::ComboBox zoomMenu, presetMenu, scaleMenu;
    std::unique_ptr<juce::ParameterAttachment> scaleAttachment;
    juce::Random random;
    std::vector<std::unique_ptr<juce::ComboBox>> menus;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> menuAttachments;
    std::vector<std::unique_ptr<juce::Component>> controls;
    State state;
    int dimKey = -1;

    void timerCallback() override;
    void applyDimming();
    int dimState() const;
    void showMenus();                                   // what the Preset and Scale menus say
    void paintBackdrop (juce::Graphics&);
    void paintLive (juce::Graphics&);
    void menu (const char* id, int right, int centreY, int width);
    void twoWay (const char* id, const char* a, const char* b, int left, int centreY, int firstWidth, int secondWidth);
    void add (std::unique_ptr<juce::Component>, const juce::String& id, juce::Rectangle<int>);
};

class SwitchyardAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit SwitchyardAudioProcessorEditor (SwitchyardAudioProcessor&);
    void paint (juce::Graphics& g) override { g.fillAll (SyStyle::panel()); }
    void resized() override;
    SwitchyardPanel& getPanel() { return panel; }
    void applyZoom (int zoomIndex);
private:
    SwitchyardAudioProcessor& proc;
    SwitchyardPanel panel;
};
