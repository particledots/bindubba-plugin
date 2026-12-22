// The panel's own controls, and the look of its menus and buttons.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Style.h"

class SyLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SyLookAndFeel();
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override { return SyStyle::font (14.0f); }

    // The closed menu's text: its font, and the room it has in a menu of this width (panel units).
    static juce::Font comboFont() { return SyStyle::font (13.0f); }
    static float comboRoom (int boxWidth) { return (float) boxWidth - 10.0f - 20.0f; }
};

// A step's pitch: a cream cap with a dark pointer. Drag up or down; double-click puts the default back.
class SyKnob : public juce::Slider
{
public:
    SyKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
private:
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

// The lamp of a step: lit = the step sounds. Click to change.
class SyLampSwitch : public juce::Component
{
public:
    explicit SyLampSwitch (juce::RangedAudioParameter&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
    bool isOn() const { return on; }
private:
    bool on = false;
    juce::ParameterAttachment attachment;
};

// Two choices side by side; the chosen one is lit.
class SySwitch : public juce::Component
{
public:
    SySwitch (juce::RangedAudioParameter&, juce::String first, juce::String second, float firstWidth);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { attachment.setValueAsCompleteGesture ((float) e.x < firstWidth ? 0.0f : 1.0f); }
    const juce::String& getLabel (int i) const { return labels[i]; }
    float widthOfChoice (int i) const { return i == 0 ? firstWidth : (float) getWidth() - firstWidth; }
    static juce::Font labelFont() { return SyStyle::font (12.0f); }
private:
    juce::String labels[2];
    float firstWidth;
    int selected = 0;
    juce::ParameterAttachment attachment;
};

// JUMP NOW: on while the mouse button is down.
class SyPushButton : public juce::Component
{
public:
    SyPushButton (juce::RangedAudioParameter&, juce::String text);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    juce::String label;
    bool on = false, mine = false;
    juce::ParameterAttachment attachment;
};

// A button that does one thing when clicked (Randomize).
class SyActionButton : public juce::Component
{
public:
    explicit SyActionButton (juce::String text) : label (std::move (text)) {}
    std::function<void()> onClick;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const bool click = down && getLocalBounds().contains (e.getPosition());
        down = false;
        repaint();
        if (click && onClick) onClick();
    }
private:
    juce::String label;
    bool down = false;
};

// A number: drag up or down, turn the mouse wheel, or double-click and type.
class SyNumberBox : public juce::Component
{
public:
    explicit SyNumberBox (juce::RangedAudioParameter&, juce::String suffix = {});
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    int getValue() const { return value; }
    void setValue (int v);                          // one complete change, as a click makes it
private:
    juce::String suffix;
    int lo, hi, value = 0, dragStart = 0;
    bool dragging = false;
    float wheel = 0.0f;
    std::unique_ptr<juce::TextEditor> editor;
    juce::ParameterAttachment attachment;
    void closeEditor (bool keep);
};
