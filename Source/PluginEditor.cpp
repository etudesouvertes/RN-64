#include "PluginEditor.h"

namespace
{
const juce::Colour kBack (0xff17191c), kPanel (0xff202327), kLine (0xff363b41), kInk (0xffe6e8ea), kDim (0xff9aa3ab), kGlow (0xffff9f45);
constexpr int kPadW = 252, kSideW = 150, kHead = 44, kPadH = 150, kKnobH = 92, kGap = 10;
constexpr const char* kKeys = "ZXC";
}

RN64Editor::Look::Look()
{
    setColour (juce::Slider::textBoxTextColourId, kInk);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, kDim);
    setColour (juce::TextButton::buttonColourId, kBack);
    setColour (juce::TextButton::buttonOnColourId, kGlow);
    setColour (juce::TextButton::textColourOffId, kDim);
    setColour (juce::TextButton::textColourOnId, kBack);
    setColour (juce::ComboBox::outlineColourId, kLine);
}

void RN64Editor::Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto r = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4);
    const float d = juce::jmin (r.getWidth(), r.getHeight());
    r = r.withSizeKeepingCentre (d, d);
    const auto c = r.getCentre();
    const float rad = d * 0.5f - 2, a = a0 + pos * (a1 - a0);
    juce::Path track, value;
    track.addCentredArc (c.x, c.y, rad, rad, 0, a0, a1, true);
    g.setColour (kLine);
    g.strokePath (track, juce::PathStrokeType (3));
    const float from = s.getMinimum() < 0 ? 0.5f * (a0 + a1) : a0;
    value.addCentredArc (c.x, c.y, rad, rad, 0, juce::jmin (from, a), juce::jmax (from, a), true);
    g.setColour (kGlow);
    g.strokePath (value, juce::PathStrokeType (3));
    g.setColour (kInk);
    g.drawLine ({ c.getPointOnCircumference (rad * 0.35f, a), c.getPointOnCircumference (rad * 0.8f, a) }, 2.0f);
}

static juce::TextButton& prepareMute (juce::TextButton& b)
{
    b.setClickingTogglesState (true);
    b.setWantsKeyboardFocus (false);
    b.setMouseClickGrabsKeyboardFocus (false);
    return b;
}

RN64Editor::PadView::PadView (RN64Processor& pr, int i)
    : proc (pr), index (i), muteAttachment (pr.apvts, padParamId (i, "mute"), prepareMute (mute))
{
    addAndMakeVisible (mute);
}

void RN64Editor::PadView::resized() { mute.setBounds (getWidth() - 60, 8, 52, 22); }

void RN64Editor::PadView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1);
    g.setColour (kPanel.interpolatedWith (kGlow, glow * 0.85f));
    g.fillRoundedRectangle (r, 8);
    g.setColour (kLine.interpolatedWith (kGlow, glow));
    g.drawRoundedRectangle (r, 8, 1.5f);
    const auto& kit = rn64::protoKit()[(size_t) index];
    g.setColour (kInk);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText (kit.name, getLocalBounds().withTrimmedBottom (18), juce::Justification::centred);
    g.setColour (kInk.withAlpha (0.65f));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("Key " + juce::String::charToString ((juce::juce_wchar) kKeys[index]) + "   MIDI " + juce::String (kit.note),
                getLocalBounds().withTrimmedTop (getHeight() / 2 + 12).withHeight (20), juce::Justification::centred);
}

// 下の方を押すほど強い
void RN64Editor::PadView::mouseDown (const juce::MouseEvent& e)
{
    proc.strikeFromUI (index, juce::jlimit (0.1f, 1.0f, (float) e.y / (float) getHeight() * 1.1f));
}

RN64Editor::RN64Editor (RN64Processor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);
    addKnob ("coupling", "Resonance");
    addKnob ("react", "React");
    addKnob ("output", "Output");
    for (int i = 0; i < RN64Processor::kPads; ++i)
    {
        addAndMakeVisible (*pads.emplace_back (std::make_unique<PadView> (p, i)));
        for (auto& d : padParamDefs()) addKnob (padParamId (i, d.id), d.name);
    }
    setWantsKeyboardFocus (true);
    setSize (kGap + RN64Processor::kPads * (kPadW + kGap) + kSideW + kGap, kHead + kPadH + 4 * kKnobH + 3 * kGap);
    startTimerHz (40);
}

RN64Editor::~RN64Editor() { setLookAndFeel (nullptr); }

RN64Editor::Knob& RN64Editor::addKnob (const juce::String& id, const juce::String& name)
{
    auto& k = *knobs.emplace_back (std::make_unique<Knob>());
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 78, 17);
    k.slider.setWantsKeyboardFocus (false);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.slider);
    if (auto* prm = proc.apvts.getParameter (id)) k.slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    return k;
}

void RN64Editor::timerCallback()
{
    for (auto& v : pads)
    {
        // 小さな共鳴も見えるように、対数の目盛りで光らせる (-60 dB〜0 dB)
        const float db = juce::Decibels::gainToDecibels (proc.motion[(size_t) v->index].load() / 6.0f, -60.0f);
        const float g = juce::jlimit (0.0f, 1.0f, 1.0f + db / 60.0f);
        if (std::abs (g - v->glow) > 0.004f) { v->glow = g; v->repaint(); }
    }
}

bool RN64Editor::keyPressed (const juce::KeyPress& key)
{
    const auto c = juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) key.getKeyCode());
    for (int i = 0; i < RN64Processor::kPads; ++i)
        if (c == (juce::juce_wchar) kKeys[i] && ! key.getModifiers().isAnyModifierKeyDown()) { proc.strikeFromUI (i, 0.85f); return true; }
    return false;
}

void RN64Editor::paint (juce::Graphics& g)
{
    g.fillAll (kBack);
    g.setColour (kInk);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("RN-64", kGap + 4, 0, 100, kHead, juce::Justification::centredLeft);
    g.setColour (kDim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("Etudes ouvertes - prototype", 100, 2, 300, kHead, juce::Justification::centredLeft);
}

void RN64Editor::resized()
{
    auto place = [this] (size_t i, juce::Rectangle<int> r)
    {
        knobs[i]->label.setBounds (r.removeFromTop (18));
        knobs[i]->slider.setBounds (r);
    };
    for (int p = 0; p < (int) pads.size(); ++p)
    {
        const int x = kGap + p * (kPadW + kGap), y = kHead + kPadH + kGap;
        pads[(size_t) p]->setBounds (x, kHead, kPadW, kPadH);
        for (int i = 0; i < 12; ++i)
            place ((size_t) (3 + p * 12 + i), { x + (i % 3) * kPadW / 3, y + (i / 3) * kKnobH, kPadW / 3, kKnobH - 4 });
    }
    const int sx = getWidth() - kSideW - kGap;
    place (0, { sx, kHead, kSideW, kPadH });
    place (1, { sx + kSideW / 2 - 55, kHead + kPadH + kGap, 110, kKnobH + 22 });
    place (2, { sx + kSideW / 2 - 42, kHead + kPadH + kGap + 3 * kKnobH, 84, kKnobH - 4 });
}
