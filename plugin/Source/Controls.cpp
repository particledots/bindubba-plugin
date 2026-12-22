#include "Controls.h"
#include <SyFontData.h>

using namespace SyStyle;

// ------------------------------------------------------------------------------------------------ fonts

namespace
{
    juce::Typeface::Ptr load (const char* data, int size) { return juce::Typeface::createSystemTypefaceFor (data, (size_t) size); }
    struct Faces
    {
        juce::Typeface::Ptr regular = load (SyFontData::SpaceGroteskRegular_ttf, SyFontData::SpaceGroteskRegular_ttfSize);
        juce::Typeface::Ptr medium  = load (SyFontData::SpaceGroteskMedium_ttf, SyFontData::SpaceGroteskMedium_ttfSize);
        juce::Typeface::Ptr title   = load (SyFontData::MarcellusRegular_ttf, SyFontData::MarcellusRegular_ttfSize);
    };
    Faces& faces() { static Faces f; return f; }

    juce::Font make (juce::Typeface::Ptr face, float size, float spacing)
    {
        // If a font could not be read for any reason, fall back to the system font rather than draw nothing.
        juce::Font f ((face != nullptr ? juce::FontOptions (face) : juce::FontOptions()).withPointHeight (size));
        return spacing > 0.0f ? f.withExtraKerningFactor (spacing / f.getHeight()) : f;
    }

    void box (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (skirt());
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (faint());
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
    }
}

juce::Font SyStyle::font (float size, bool medium, float spacing) { return make (medium ? faces().medium : faces().regular, size, spacing); }
juce::Font SyStyle::titleFont() { return make (faces().title, titleSize, 3.0f); }

// ------------------------------------------------------------------------------------------------ menus

SyLookAndFeel::SyLookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, menu());
    setColour (juce::PopupMenu::textColourId, text());
    setColour (juce::PopupMenu::highlightedBackgroundColourId, lampFill());
    setColour (juce::PopupMenu::highlightedTextColourId, text());
    setColour (juce::ComboBox::textColourId, juce::Colours::transparentBlack);      // drawComboBox writes the name itself
    setColour (juce::TextEditor::backgroundColourId, menu());
    setColour (juce::TextEditor::textColourId, text());
    setColour (juce::TextEditor::highlightColourId, lampFill());
    setColour (juce::TextEditor::outlineColourId, gold());
    setColour (juce::TextEditor::focusedOutlineColourId, gold());
}

void SyLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b)
{
    const LogScope log (b);
    box (g, juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f));
    const float cx = (float) w - 12.5f, cy = (float) h * 0.5f;
    juce::Path arrow;
    arrow.addTriangle (cx - 4.0f, cy - 2.5f, cx + 4.0f, cy - 2.5f, cx, cy + 3.0f);
    g.setColour (text());
    g.fillPath (arrow);
    textAt (g, b.getText(), comboFont(), 10.0f, cy + 4.6f, text(), J::centredLeft);
}

void SyLookAndFeel::positionComboBoxText (juce::ComboBox& b, juce::Label& l) { l.setBounds (0, 0, b.getWidth() - 14, b.getHeight()); }

// ------------------------------------------------------------------------------------------------ knob

SyKnob::SyKnob (juce::AudioProcessorValueTreeState& state, const juce::String& id)
    : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox), attachment (state, id, *this)
{
    setVelocityBasedMode (false);
    setMouseDragSensitivity (200);
    if (auto* p = state.getParameter (id)) setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
}

void SyKnob::paint (juce::Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    g.setColour (cap());
    g.fillEllipse (c.x - 20.0f, c.y - 20.0f, 40.0f, 40.0f);
    const float a = juce::degreesToRadians (-140.0f + 280.0f * (float) valueToProportionOfLength (getValue()));
    juce::Path p;
    p.addRectangle (-1.5f, -18.0f, 3.0f, 15.0f);
    g.setColour (pointer());
    g.fillPath (p, juce::AffineTransform::rotation (a).translated (c.x, c.y));
}

// ------------------------------------------------------------------------------------------------ lamp switch

SyLampSwitch::SyLampSwitch (juce::RangedAudioParameter& p)
    : attachment (p, [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
{
    attachment.sendInitialUpdate();
}

void SyLampSwitch::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (9.0f, 9.0f);
    g.setColour (on ? lamp() : muted());
    if (on) g.fillEllipse (r);
    else    g.drawEllipse (r.reduced (0.5f), 1.0f);
}

// ------------------------------------------------------------------------------------------------ two-way switch

SySwitch::SySwitch (juce::RangedAudioParameter& p, juce::String a, juce::String b, float w)
    : labels { std::move (a), std::move (b) }, firstWidth (w),
      attachment (p, [this] (float v) { selected = v > 0.5f ? 1 : 0; repaint(); }, nullptr)
{
    attachment.sendInitialUpdate();
}

void SySwitch::paint (juce::Graphics& g)
{
    const LogScope log (*this);
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    box (g, r);
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (r.reduced (0.5f), 4.5f);
        g.reduceClipRegion (clip);
        g.setColour (lampFill());
        g.fillRect (selected == 0 ? 0.0f : firstWidth, 0.0f, widthOfChoice (selected), (float) getHeight());
    }
    for (int i = 0; i < 2; ++i)
        textAt (g, labels[i], labelFont(), (i == 0 ? 0.0f : firstWidth) + widthOfChoice (i) * 0.5f, (float) getHeight() * 0.5f + 4.2f,
                i == selected ? text() : muted(), J::centred);
}

// ------------------------------------------------------------------------------------------------ push button

SyPushButton::SyPushButton (juce::RangedAudioParameter& p, juce::String t)
    : label (std::move (t)), attachment (p, [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
{
    attachment.sendInitialUpdate();
}

void SyPushButton::mouseDown (const juce::MouseEvent&)
{
    mine = true;
    attachment.beginGesture();
    attachment.setValueAsPartOfGesture (1.0f);
}

void SyPushButton::mouseUp (const juce::MouseEvent&)
{
    if (! mine) return;
    mine = false;
    attachment.setValueAsPartOfGesture (0.0f);
    attachment.endGesture();
}

void SyPushButton::paint (juce::Graphics& g)
{
    const LogScope log (*this);
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (on ? lampFill() : skirt());
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on ? lamp() : gold());
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    textAt (g, label, font (12.0f, false, 1.2f), r.getCentreX(), r.getCentreY() + 4.2f, text(), J::centred);
}

// ------------------------------------------------------------------------------------------------ action button

void SyActionButton::paint (juce::Graphics& g)
{
    const LogScope log (*this);
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? lampFill() : skirt());
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (down ? lamp() : gold());
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    textAt (g, label, font (12.0f, false, 1.2f), r.getCentreX(), r.getCentreY() + 4.2f, text(), J::centred);
}

// ------------------------------------------------------------------------------------------------ number box

SyNumberBox::SyNumberBox (juce::RangedAudioParameter& p, juce::String unit)
    : suffix (std::move (unit)), lo (juce::roundToInt (p.getNormalisableRange().start)), hi (juce::roundToInt (p.getNormalisableRange().end)),
      attachment (p, [this] (float v) { value = juce::roundToInt (v); repaint(); }, nullptr)
{
    attachment.sendInitialUpdate();
}

void SyNumberBox::setValue (int v) { attachment.setValueAsCompleteGesture ((float) juce::jlimit (lo, hi, v)); }

void SyNumberBox::paint (juce::Graphics& g)
{
    const LogScope log (*this);
    box (g, getLocalBounds().toFloat().reduced (0.5f));
    if (editor != nullptr) return;
    const float cx = (float) getWidth() - 14.0f, cy = (float) getHeight() * 0.5f;
    juce::Path arrows;                              // up and down: drag it
    arrows.addTriangle (cx - 3.5f, cy - 1.5f, cx + 3.5f, cy - 1.5f, cx, cy - 6.5f);
    arrows.addTriangle (cx - 3.5f, cy + 1.5f, cx + 3.5f, cy + 1.5f, cx, cy + 6.5f);
    g.setColour (text());
    g.fillPath (arrows);
    textAt (g, juce::String (value) + suffix, SyLookAndFeel::comboFont(), 10.0f, cy + 4.6f, text(), J::centredLeft);
}

void SyNumberBox::mouseDown (const juce::MouseEvent&) { dragStart = value; dragging = true; attachment.beginGesture(); }
void SyNumberBox::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging) attachment.setValueAsPartOfGesture ((float) juce::jlimit (lo, hi, dragStart - e.getDistanceFromDragStartY()));
}
void SyNumberBox::mouseUp (const juce::MouseEvent&) { if (dragging) attachment.endGesture(); dragging = false; }

void SyNumberBox::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& d)
{
    wheel += d.deltaY;
    if (std::abs (wheel) < 0.05f) return;
    setValue (value + (wheel > 0.0f ? 1 : -1));
    wheel = 0.0f;
}

void SyNumberBox::mouseDoubleClick (const juce::MouseEvent&)
{
    editor = std::make_unique<juce::TextEditor>();
    editor->setBounds (getLocalBounds().reduced (4, 2));
    editor->setFont (SyLookAndFeel::comboFont());
    editor->setInputRestrictions (3, "0123456789");
    editor->setText (juce::String (value), false);
    editor->onReturnKey = [this] { closeEditor (true); };
    editor->onFocusLost = [this] { closeEditor (true); };
    editor->onEscapeKey = [this] { closeEditor (false); };
    addAndMakeVisible (*editor);
    editor->selectAll();
    editor->grabKeyboardFocus();
    repaint();
}

void SyNumberBox::closeEditor (bool keep)
{
    if (editor == nullptr) return;
    const auto text = editor->getText();
    const int typed = text.getIntValue();
    // the editor is calling us: delete it after it has finished
    juce::Component::SafePointer<SyNumberBox> self (this);
    editor->onFocusLost = nullptr;
    editor->setVisible (false);
    juce::MessageManager::callAsync ([self] { if (self != nullptr) { self->editor.reset(); self->repaint(); } });
    if (keep && text.isNotEmpty()) setValue (typed);        // out of range goes to the nearest end
}
