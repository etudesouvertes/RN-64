#include "PluginEditor.h"

namespace
{
const juce::Colour kBack (0xff17191c), kPanel (0xff202327), kLine (0xff363b41), kInk (0xffe6e8ea), kDim (0xff9aa3ab), kGlow (0xffff9f45);
constexpr int kPadW = 116, kPadH = 92, kKnobW = 88, kKnobH = 92, kSideW = 140, kHead = 44, kGap = 8, kMargin = 12;
constexpr int kPanelX = kMargin + 4 * (kPadW + kGap) + 8, kPanelW = 4 * kKnobW + 16, kSideX = kPanelX + kPanelW + 8;
constexpr const char* kKeys = "ZXCVASDFQWER1234";  // パッドの番号の順 (左下から)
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

RN64Editor::PadView::PadView (RN64Editor& e, int i)
    : editor (e), proc (e.proc), index (i), muteAttachment (proc.apvts, padParamId (i, "mute"), prepareMute (mute))
{
    addAndMakeVisible (mute);
}

void RN64Editor::PadView::resized() { mute.setBounds (getWidth() - 34, 6, 28, 20); }

void RN64Editor::PadView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.5f);
    g.setColour (kPanel.interpolatedWith (kGlow, glow * 0.85f));
    g.fillRoundedRectangle (r, 7);
    const bool chosen = editor.selected == index;
    g.setColour (chosen ? kInk : kLine.interpolatedWith (kGlow, glow));
    g.drawRoundedRectangle (r, 7, chosen ? 2.5f : 1.2f);
    const auto& kit = rn64::factoryKit()[(size_t) index];
    g.setColour (kInk);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText (kit.name, getLocalBounds().withTrimmedTop (6), juce::Justification::centred);
    g.setColour (kInk.withAlpha (0.65f));
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (juce::String::charToString ((juce::juce_wchar) kKeys[index]) + "  /  " + juce::String (kit.note),
                getLocalBounds().removeFromBottom (24), juce::Justification::centredTop);
}

// 下の方を押すほど強い。右クリックは、叩かずに選ぶだけ
void RN64Editor::PadView::mouseDown (const juce::MouseEvent& e)
{
    editor.selectPad (index);
    if (! e.mods.isPopupMenu()) proc.strikeFromUI (index, juce::jlimit (0.1f, 1.0f, (float) e.y / (float) getHeight() * 1.1f));
}

RN64Editor::RN64Editor (RN64Processor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);
    const std::array<std::pair<const char*, const char*>, 3> names { { { "coupling", "Resonance" }, { "react", "React" }, { "output", "Output" } } };
    for (size_t i = 0; i < 3; ++i) { setUpKnob (global[i], names[i].second); attach (global[i], names[i].first); }
    for (size_t i = 0; i < kPadKnobs; ++i) setUpKnob (padKnobs[i], padParamDefs()[i].name);
    for (int i = 0; i < RN64Processor::kPads; ++i) addAndMakeVisible (*pads.emplace_back (std::make_unique<PadView> (*this, i)));
    selectPad (0);
    setWantsKeyboardFocus (true);
    setSize (kSideX + kSideW + kMargin, kHead + 4 * (kPadH + kGap) + kMargin - kGap + 36);
    startTimerHz (40);
}

RN64Editor::~RN64Editor() { setLookAndFeel (nullptr); }

void RN64Editor::setUpKnob (Knob& k, const juce::String& name)
{
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 17);
    k.slider.setWantsKeyboardFocus (false);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
}

void RN64Editor::attach (Knob& k, const juce::String& id)
{
    k.attachment.reset();  // 前のパラメーターを放してから、つなぎ替える
    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.slider);
    if (auto* prm = proc.apvts.getParameter (id)) k.slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
}

void RN64Editor::selectPad (int pad)
{
    if (pad == selected) return;
    selected = pad;
    for (size_t i = 0; i < kPadKnobs; ++i) attach (padKnobs[i], padParamId (pad, padParamDefs()[i].id));
    repaint();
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
    if (key.getModifiers().isAnyModifierKeyDown()) return false;
    for (int i = 0; i < RN64Processor::kPads; ++i)
        if (c == (juce::juce_wchar) kKeys[i]) { proc.strikeFromUI (i, 0.85f); return true; }
    return false;
}

void RN64Editor::paint (juce::Graphics& g)
{
    g.fillAll (kBack);
    g.setColour (kInk);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("RN-64", kMargin, 0, 100, kHead, juce::Justification::centredLeft);
    g.drawText (rn64::factoryKit()[(size_t) selected].name, kPanelX + 12, 0, 240, kHead, juce::Justification::centredLeft);
    g.setColour (kDim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("Etudes ouvertes - prototype", kMargin + 88, 2, 300, kHead, juce::Justification::centredLeft);
    g.setColour (kPanel);
    g.fillRoundedRectangle (juce::Rectangle<int> (kPanelX, kHead, kPanelW, getHeight() - kHead - kMargin).toFloat(), 7);
}

void RN64Editor::resized()
{
    auto place = [] (Knob& k, juce::Rectangle<int> r)
    {
        k.label.setBounds (r.removeFromTop (18));
        k.slider.setBounds (r);
    };
    const int rowH = (getHeight() - kMargin - kHead + kGap) / 4;
    for (int p = 0; p < (int) pads.size(); ++p)
        pads[(size_t) p]->setBounds (kMargin + (p % 4) * (kPadW + kGap), kHead + (3 - p / 4) * rowH, kPadW, rowH - kGap);
    for (int i = 0; i < (int) kPadKnobs; ++i)
        place (padKnobs[(size_t) i], { kPanelX + 8 + (i % 4) * kKnobW, kHead + 8 + (i / 4) * (rowH - 1), kKnobW, kKnobH });
    place (global[0], { kSideX, kHead, kSideW, 150 });
    place (global[1], { kSideX + 10, kHead + 162, kSideW - 20, 128 });
    place (global[2], { kSideX + kSideW / 2 - 42, getHeight() - kMargin - kKnobH, 84, kKnobH });
}
