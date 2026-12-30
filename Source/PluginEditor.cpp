#include "PluginEditor.h"
#include "KitFile.h"
#include "BrandData.h"
#include "ParamHelp.h"

namespace
{
const juce::Colour kSky (0xffaedcff), kPaper (0xffffffff), kInk (0xff15120f);
const juce::Colour kRed (0xffff4b38), kYellow (0xffffc800), kViolet (0xffa98bff), kPink (0xffff8fc4), kNote (0xfffff6d6);
constexpr float kStill = 0.05f;  // これより小さな揺れでは、パッドの線を動かさない
constexpr int kPadW = 116, kPadH = 92, kKnobW = 88, kKnobH = 92, kSideW = 236, kHead = 44, kGap = 8, kMargin = 12;
constexpr int kPanelX = kMargin + 4 * (kPadW + kGap) + 8, kPanelW = 6 * kKnobW + 16, kSideX = kPanelX + kPanelW + 8;
constexpr std::array<std::pair<const char*, const char*>, 7> kGlobalKnobs { { { "coupling", "Resonance" }, { "react", "React" }, { "link", "Bank Link" }, { "roomamount", "Room" }, { "gatetime", "Gate Time" }, { "output", "Output" }, { "human", "Human" } } };
constexpr const char* kKeys = "ZXCVASDFQWER1234";  // パッドの番号の順 (左下から)
}

// Windows に入っている書体を使う。ない環境では既定の書体になる
static juce::Font textFont (float h, bool bold = true) { return juce::Font (juce::FontOptions ("Bahnschrift", h, bold ? juce::Font::bold : juce::Font::plain)); }
static juce::Font titleFont (float h) { return juce::Font (juce::FontOptions ("Arial Black", h, juce::Font::plain)).withHorizontalScale (1.12f); }

// 黒い影の付いた、太い枠の四角
static void drawBox (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, float line, float shadow = 0)
{
    if (shadow > 0)
    {
        r = r.withTrimmedRight (shadow).withTrimmedBottom (shadow);
        g.setColour (kInk);
        g.fillRect (r.translated (shadow, shadow));
    }
    g.setColour (fill);
    g.fillRect (r);
    g.setColour (kInk);
    g.drawRect (r, line);
}

RN64Editor::Look::Look()
{
    setColour (juce::Slider::textBoxTextColourId, kInk);
    setColour (juce::Slider::textBoxBackgroundColourId, kPaper);
    setColour (juce::Slider::textBoxOutlineColourId, kInk);
    setColour (juce::Slider::rotarySliderFillColourId, kRed);
    setColour (juce::Label::textColourId, kInk);
    setColour (juce::Label::textWhenEditingColourId, kInk);
    setColour (juce::Label::outlineWhenEditingColourId, kInk);
    setColour (juce::TextEditor::textColourId, kInk);
    setColour (juce::TextEditor::backgroundColourId, kPaper);
    setColour (juce::TextEditor::highlightColourId, kYellow);
    setColour (juce::TextEditor::highlightedTextColourId, kInk);
    setColour (juce::TextEditor::focusedOutlineColourId, kInk);
    setColour (juce::CaretComponent::caretColourId, kInk);
    setColour (juce::TextButton::buttonColourId, kPaper);
    setColour (juce::TextButton::buttonOnColourId, kInk);
    setColour (juce::TextButton::textColourOffId, kInk);
    setColour (juce::TextButton::textColourOnId, kYellow);
    setColour (juce::ComboBox::textColourId, kInk);
    setColour (juce::PopupMenu::backgroundColourId, kPaper);
    setColour (juce::PopupMenu::textColourId, kInk);
    setColour (juce::PopupMenu::headerTextColourId, kInk);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, kYellow);
    setColour (juce::PopupMenu::highlightedTextColourId, kInk);
}

// つまみは、値の分だけ色が付く円
void RN64Editor::Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const auto c = area.getCentre();
    const float rad = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 5, a = a0 + pos * (a1 - a0);
    const auto circle = juce::Rectangle<float> (2 * rad, 2 * rad).withCentre (c);
    g.setColour (kPaper);
    g.fillEllipse (circle);
    const float from = s.getMinimum() < 0 ? 0.5f * (a0 + a1) : a0;
    if (std::abs (a - from) > 0.01f)
    {
        juce::Path value;
        value.addPieSegment (circle, juce::jmin (from, a), juce::jmax (from, a), 0);
        g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
        g.fillPath (value);
    }
    g.setColour (kInk);
    g.drawEllipse (circle, 3.0f);
    g.drawLine ({ c, c.getPointOnCircumference (rad - 1, a) }, 3.8f);
}

// MIDI ノートと止め合いの欄
void RN64Editor::Look::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle style, juce::Slider& s)
{
    if (style == juce::Slider::LinearVertical)  // ハイハットのペダル: 踏んだ分だけ、上から色が付く
    {
        const auto t = juce::Rectangle<int> (x, y, w, h).toFloat().withSizeKeepingCentre (26, (float) h + 8);
        const float at = juce::jlimit (t.getY() + 4, t.getBottom() - 4, pos);
        g.setColour (kPaper);
        g.fillRect (t);
        g.setColour (kYellow);
        g.fillRect (t.withBottom (at));
        g.setColour (kInk);
        g.drawRect (t, 2.4f);
        g.fillRect (t.withSizeKeepingCentre (40, 7).withY (at - 3.5f));
        return;
    }
    const auto r = s.getLocalBounds().toFloat();
    g.setColour (kPaper);
    g.fillRect (r);
    g.setColour (kSky);
    if (s.isEnabled()) g.fillRect (r.withWidth (r.getWidth() * (float) s.valueToProportionOfLength (s.getValue())));
    g.setColour (kInk);
    g.drawRect (r, 2.0f);
}

void RN64Editor::Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& c, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat();
    if (b.getHeight() < 24) { drawBox (g, r, b.getToggleState() ? kInk : over ? kYellow : kPaper, 1.8f); return; }  // ミュート
    const float push = down ? 2.0f : 0.0f;  // 押すと影に近づく
    drawBox (g, r.withTrimmedLeft (push).withTrimmedTop (push), over && ! b.getToggleState() ? c.interpolatedWith (kYellow, 0.5f) : c, 2.2f, 3 - push);
}

void RN64Editor::Look::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    drawBox (g, juce::Rectangle<int> (w, h).toFloat(), kPaper, 2.2f, 3);
    juce::Path p;
    const float x = (float) w - 16, y = (float) h * 0.5f - 1;
    p.addTriangle (x - 4.5f, y - 2.5f, x + 4.5f, y - 2.5f, x, y + 3.5f);
    g.setColour (kInk);
    g.fillPath (p);
}

void RN64Editor::Look::positionComboBoxText (juce::ComboBox& c, juce::Label& l)
{
    l.setBounds (4, 0, c.getWidth() - 26, c.getHeight() - 3);
    l.setFont (getComboBoxFont (c));
    l.setJustificationType (juce::Justification::centred);
}

void RN64Editor::Look::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    const bool small = b.getHeight() < 24;
    g.setFont (textFont (small ? 12.0f : 15.0f));
    g.setColour (b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId));
    auto r = b.getLocalBounds();
    if (! small) r = r.withTrimmedRight (3).withTrimmedBottom (3).translated (down ? 2 : 0, down ? 2 : 0);
    g.drawFittedText (b.getButtonText(), r.reduced (small ? 0 : 5, 0), juce::Justification::centred, 1, 0.8f);
}

juce::Font RN64Editor::Look::getComboBoxFont (juce::ComboBox&) { return textFont (14.5f); }
juce::Font RN64Editor::Look::getPopupMenuFont() { return textFont (16.0f, false); }

juce::Label* RN64Editor::Look::createSliderTextBox (juce::Slider& s)
{
    auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (textFont (14.0f));
    return l;
}

// 説明文: 1 行目 (名前) は太字
static juce::TextLayout layoutTooltip (const juce::String& tip)
{
    auto font = [] (int style) { return juce::Font (juce::FontOptions ("Yu Gothic UI", 15.0f, style)); };
    const auto head = tip.upToFirstOccurrenceOf ("\n", false, false), rest = tip.fromFirstOccurrenceOf ("\n", true, false);
    juce::AttributedString s;
    s.setJustification (juce::Justification::centredLeft);
    s.append (head, font (juce::Font::bold), kInk);
    s.append (rest, font (juce::Font::plain), kInk);
    juce::TextLayout layout;
    layout.createLayoutWithBalancedLineLengths (s, 380.0f);
    return layout;
}

// マウスのある側と反対へ広げて、指している物を隠さない
juce::Rectangle<int> RN64Editor::Look::getTooltipBounds (const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> area)
{
    const auto layout = layoutTooltip (tip);
    const int w = (int) std::ceil (layout.getWidth()) + 25, h = (int) std::ceil (layout.getHeight()) + 19;
    return juce::Rectangle<int> (pos.x > area.getCentreX() ? pos.x - (w + 12) : pos.x + 24,
                                 pos.y > area.getCentreY() ? pos.y - (h + 6) : pos.y + 10, w, h).constrainedWithin (area);
}

void RN64Editor::Look::drawTooltip (juce::Graphics& g, const juce::String& tip, int w, int h)
{
    const auto r = juce::Rectangle<int> (w, h).toFloat();
    drawBox (g, r, kNote, 2.2f, 3);
    layoutTooltip (tip).draw (g, r.withTrimmedRight (3).withTrimmedBottom (3).reduced (11, 8));
}

RN64Editor::About::About (juce::AudioProcessor::WrapperType type) : wrapper (type)
{
    logo = juce::Drawable::createFromImageData (BrandData::etudesouvertesmarkwhite_svg, BrandData::etudesouvertesmarkwhite_svgSize);
    for (auto* b : { &closeButton, &folderButton })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (*b);
    }
    closeButton.onClick = [this] { setVisible (false); };
    folderButton.onClick = []
    {
        const auto f = KitFile::folder (true).getParentDirectory();
        if (f.isDirectory() || f.createDirectory().wasOk()) f.startAsProcess();  // まだ何も保存していなければ、ここで作る
    };
    repoLink.setURL (juce::URL ("https://github.com/etudesouvertes/RN-64"));
    licenseLink.setURL (juce::URL ("https://www.gnu.org/licenses/agpl-3.0.html"));
    for (auto* l : { &repoLink, &licenseLink })
    {
        l->setColour (juce::HyperlinkButton::textColourId, kInk);
        l->setWantsKeyboardFocus (false);
        addAndMakeVisible (*l);
    }
}

static juce::Font sentenceFont (float h) { return juce::Font (juce::FontOptions ("Yu Gothic UI", h, juce::Font::plain)); }

void RN64Editor::About::applyLanguage()
{
    using Lang::tr;
    repoLink.setButtonText (tr ("ソースコード・不具合の報告（GitHub）", "Source code and bug reports (GitHub)"));
    licenseLink.setButtonText (tr ("GNU AGPL v3 の全文", "Full text of the GNU AGPL v3"));
    for (auto* l : { &repoLink, &licenseLink }) l->setFont (sentenceFont (15.0f).withStyle (juce::Font::underlined), false, juce::Justification::centredLeft);
    folderButton.setButtonText (tr ("開く", "Open"));
    closeButton.setTooltip (tr ("Close\n閉じる（Esc キーか、枠の外のクリックでも閉じる）", "Close\nCloses this window (Esc or a click outside works too)"));
    folderButton.setTooltip (tr ("Folder\n保存したキットとパッドのフォルダーを開く", "Folder\nOpens the folder with your saved kits and pads"));
    repoLink.setTooltip (tr ("GitHub\nブラウザーで開く: ", "GitHub\nOpens in your browser: ") + repoLink.getURL().toString (false));
    licenseLink.setTooltip (tr ("License\nブラウザーで開く: ", "License\nOpens in your browser: ") + licenseLink.getURL().toString (false));
    resized();
    repaint();
}

void RN64Editor::About::resized()
{
    using Lang::tr;
    auto r = box();
    closeButton.setBounds (r.getRight() - 46, r.getY() + 12, 32, 28);
    r = r.reduced (22, 18);
    r.removeFromTop (72 + 14);
    lines.clear();
    auto add = [&] (const juce::String& s, int h) { lines.push_back ({ r.removeFromTop (h), s }); r.removeFromTop (5); };
    add (juce::String::fromUTF8 ("© 2026 Études ouvertes"), 20);
    add (tr ("このプログラムはフリーソフトウェアです。GNU Affero General Public License v3 の条件のもとで、再配布や改変ができます。このプログラムは無保証です。",
             "This program is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License v3. It comes with ABSOLUTELY NO WARRANTY."), 42);
    for (auto* l : { &repoLink, &licenseLink })
    {
        l->setBounds (r.removeFromTop (22));
        l->changeWidthToFitText();
    }
    r.removeFromTop (7);
    add (tr ("使っている部品: ", "Components: ") + juce::SystemStats::getJUCEVersion().replace ("JUCE v", "JUCE ") + tr ("（AGPLv3）、VST3 SDK（MIT）", " (AGPLv3), VST3 SDK (MIT)"), 20);
    add (tr ("Études ouvertes のロゴは AGPLv3 の対象外です。", "The Études ouvertes logo is not covered by the AGPLv3."), 20);
    folderButton.setBounds (r.removeFromRight (76).withSizeKeepingCentre (76, 30));
    r.removeFromRight (10);
    const auto folder = KitFile::folder (true).getParentDirectory().getFullPathName();
    lines.push_back ({ r.removeFromTop (r.getHeight() / 2), tr ("保存したキットとパッドのフォルダー:", "Folder for saved kits and pads:") });
    lines.push_back ({ r, folder });
}

void RN64Editor::About::paint (juce::Graphics& g)
{
    g.fillAll (kInk.withAlpha (0.45f));
    drawBox (g, box().toFloat().withTrimmedRight (-5).withTrimmedBottom (-5), kPaper, 3, 5);
    auto head = box().reduced (22, 18).removeFromTop (72);
    const auto mark = head.removeFromLeft (72).toFloat();  // マークは白いので、濃い地に置く
    g.setColour (kInk);
    g.fillRect (mark);
    if (logo != nullptr) logo->drawWithin (g, mark.reduced (7), juce::RectanglePlacement::centred, 1.0f);
    head.removeFromLeft (16);
    g.setFont (titleFont (27.0f));
    g.drawText ("RN-64", head.removeFromTop (32), juce::Justification::centredLeft);
    g.setFont (sentenceFont (15.0f));
    auto version = Lang::tr ("版 ", "Version ") + juce::String (JucePlugin_VersionString);
    if (wrapper != juce::AudioProcessor::wrapperType_Undefined) version << "  (" << juce::AudioProcessor::getWrapperTypeDescription (wrapper) << ")";
    g.drawText (version, head.removeFromTop (20), juce::Justification::centredLeft);
    g.drawText (Lang::tr ("パッドどうしが響き合うドラムキットのシンセサイザー", "A drum kit synthesizer whose pads resonate with each other"), head, juce::Justification::centredLeft);
    for (auto& l : lines) g.drawFittedText (l.text, l.area, juce::Justification::centredLeft, l.area.getHeight() > 30 ? 2 : 1, l.area.getHeight() > 30 ? 1.0f : 0.85f);
}

void RN64Editor::About::mouseDown (const juce::MouseEvent& e)
{
    if (! box().contains (e.getPosition())) setVisible (false);
}

RN64Editor::LanguageSwitch::LanguageSwitch()
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);
    setTooltip ("Language\n" + juce::String::fromUTF8 ("説明文の言語") + " / Language of these descriptions");
}

void RN64Editor::LanguageSwitch::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    drawBox (g, r, kPaper, 2.2f, 3);
    auto left = r.withTrimmedRight (3).withTrimmedBottom (3), right = left.removeFromRight (left.getWidth() / 2);
    const bool ja = Lang::isJapanese();
    g.setColour (kInk);
    g.fillRect (ja ? left : right);
    g.setFont (textFont (14.0f));
    g.setColour (ja ? kYellow : kInk);
    g.drawText ("JA", left, juce::Justification::centred);
    g.setColour (ja ? kInk : kYellow);
    g.drawText ("EN", right, juce::Justification::centred);
}

void RN64Editor::LanguageSwitch::mouseDown (const juce::MouseEvent& e)
{
    Lang::set (e.x < getWidth() / 2 ? Lang::Id::ja : Lang::Id::en);
}

// 音の種類ごとの色。名前ではなく、つまみの値から決める (音を作り替えると、色も変わる)
static juce::Colour soundColour (RN64Processor& p, int pad)
{
    auto v = [&] (const char* id) { return p.apvts.getRawParameterValue (padParamId (pad, id))->load(); };
    if (v ("material") > 0.9f) return v ("density") > 0.5f ? kYellow : kViolet;  // シンバル、ベルや板
    if (v ("material") > 0.2f) return kPink;                                     // 木
    return v ("wires") > 0.25f ? kPaper : kRed;                                  // 響き線のある太鼓、ない太鼓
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

void RN64Editor::PadView::resized() { mute.setBounds (getWidth() - 37, 7, 26, 18); }

void RN64Editor::PadView::paint (juce::Graphics& g)
{
    const bool chosen = editor.selected == index;
    const float e = std::pow (glow, 1.5f), push = 3 * juce::jmin (1.0f, e * 1.5f);  // 鳴っている間は、影の方へ沈む
    auto r = getLocalBounds().toFloat().withTrimmedRight (6).withTrimmedBottom (6);
    g.setColour (kInk);
    g.fillRect (r.translated (6, 6));
    r = r.translated (push, push);
    g.setColour (colour);
    g.fillRect (r);
    if (glow > kStill)  // 縁を内側へ進む線。大きく揺れているほど太い
    {
        g.setColour (colour == kPaper ? kYellow : kPaper);
        for (int i = 0; i < 4; ++i) g.drawRect (r.reduced (1 + 10 * std::fmod ((float) i / 4 + phase, 1.0f)), 0.8f + 2.4f * e);
    }
    g.setColour (kInk);
    g.drawRect (r, chosen ? 6.0f : 3.0f);
    if (chosen) { g.setColour (kPaper); g.drawRect (r.reduced (5), 2.0f); g.setColour (kInk); }
    g.setFont (textFont (18.0f));
    g.drawFittedText (proc.padName (index), juce::Rectangle<int> (10, 32, getWidth() - 26, 36), juce::Justification::centred, 2, 0.8f);
    g.setFont (textFont (13.0f, false));
    g.drawText (juce::String::charToString ((juce::juce_wchar) kKeys[index % rn64::kBank]) + "  /  " + juce::String (proc.padNote (index)),
                juce::Rectangle<int> (0, 68, getWidth() - 6, 16), juce::Justification::centred);
}

// 下の方を押すほど強い。右クリックは、叩かずに選ぶだけ
void RN64Editor::PadView::mouseDown (const juce::MouseEvent& e)
{
    editor.selectPad (index);
    if (! e.mods.isPopupMenu()) proc.strikeFromUI (index, juce::jlimit (0.1f, 1.0f, (float) e.y / (float) getHeight() * 1.1f));
}

juce::String RN64Editor::PadView::getTooltip()
{
    return padLabel (index) + "  " + proc.padName (index) + "\n"
         + Lang::tr ("クリックで叩く（下の方ほど強い）。右クリックは、叩かずに選ぶだけ。縁の線が動いている間は鳴っている",
                     "Click to hit (harder towards the bottom). Right-click selects without hitting. The rim lines move while the pad is ringing");
}

// 説明文。つまみや選択欄では、名前と数値の欄に重ねても出るようにする
void RN64Editor::applyLanguage()
{
    using Lang::tr;
    shownLanguage = Lang::version();
    auto set = [] (juce::SettableTooltipClient& c, const juce::String& tip)
    {
        c.setTooltip (tip);
        if (auto* s = dynamic_cast<juce::Slider*> (&c))
            for (auto* child : s->getChildren()) if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (child)) t->setTooltip (tip);
    };
    auto setKnob = [&set] (Knob& k, const juce::String& tip) { set (k.slider, tip); set (k.label, tip); };
    for (size_t i = 0; i < kPadKnobs; ++i) setKnob (padKnobs[i], ParamHelp::pad (padParamDefs()[i].id));
    for (size_t i = 0; i < global.size(); ++i) setKnob (global[i], ParamHelp::global (kGlobalKnobs[i].first));
    set (roomType, ParamHelp::global ("roomtype"));
    set (gateType, ParamHelp::global ("gatetype"));

    const auto noteTip = tr ("MIDI Note\nこのパッドを鳴らす MIDI ノート。横にドラッグするか、ダブルクリックで数を入れる。同じノートのパッドは一緒に鳴る",
                             "MIDI Note\nMIDI note that plays this pad. Drag sideways, or double-click to type a number. Pads with the same note play together");
    set (note, noteTip);
    set (mapLabel, noteTip);
    set (choke, tr ("Choke\n止め合いの番号。同じ番号のパッドは、叩くと互いの音を止める（閉じたハイハットが、開いたハイハットを止めるように）。横にドラッグして変える",
                    "Choke\nChoke group. Hitting a pad stops the others with the same number, as a closed hi-hat stops an open one. Drag sideways to change"));
    set (out, tr ("Out\nこのパッドの音の出口。Out 1〜8 を選ぶと、DAW の別のトラックで加工できる。部屋とゲートリバーブの響きは Main から出る。DAW が出口を使っていないときや、スタンドアロンでは、全部 Main から出る。横にドラッグして変える",
                  "Out\nWhere this pad's sound comes out. Out 1 to 8 can go to separate DAW tracks for their own effects. Room and gated reverb stay on Main. If the DAW does not use an output, or in the standalone app, everything comes from Main. Drag sideways to change"));
    set (repeatButton, tr ("Repeat\n選んでいるパッドを、テンポに合わせて繰り返し叩く。音を作るときの補助で、キットにも DAW のプロジェクトにも保存しない。画面を閉じると止まり、書き出しでは鳴らない",
                           "Repeat\nKeeps hitting the selected pad in time while you shape its sound. Not saved with kits or the DAW project. Stops when you close this window, and stays silent in offline renders"));
    set (repeatRate, tr ("Repeat Rate\n叩く間隔（T = 3 連）。DAW の再生中は、曲の拍の位置に合わせる",
                         "Repeat Rate\nTime between hits (T = triplet), locked to the beat while the DAW plays"));
    set (tempo, tr ("Tempo\nRepeat のテンポ。DAW の中では DAW のテンポに合わせる。分からないとき（スタンドアロンなど）は、横にドラッグするか、ダブルクリックで数を入れる",
                    "Tempo\nTempo for Repeat. Follows the DAW when there is one; otherwise (as in the standalone app) drag sideways, or double-click to type a number"));
    for (auto* c : std::initializer_list<juce::SettableTooltipClient*> { &hat, &hatLabel })
        set (*c, tr ("Hat Pedal\nハイハットのペダル。上が開いた音、下が閉じた音。鳴っている途中でも効く。MIDI では CC4（0 = 開く、127 = 閉じる）で動く。効くのは、Pedal を上げたパッド（最初は Open Hat だけ）。保存はしない",
                     "Hat Pedal\nHi-hat pedal: up is open, down is closed. Works while the hat is ringing. MIDI CC4 moves it (0 = open, 127 = closed). It acts on pads with Pedal turned up (only Open Hat at first). Not saved"));
    set (kitButton, tr ("Kit\nキット（64 パッドと全体のつまみ）の保存と読み込み。読み込みは 1 回分だけ元に戻せる",
                        "Kit\nSave or open a kit (all 64 pads and the global knobs). The last load can be undone"));
    set (padButton, tr ("Pad\n選んでいるパッドの音の保存と読み込み、コピーと入れ替え。Copy pad のあとで別のパッドを選ぶと、貼り付けか入れ替えができる。MIDI ノートは場所に残る。内蔵の音も選べる",
                        "Pad\nSave, open, copy or swap the sound of the selected pad. After Copy pad, select another pad to paste or swap. MIDI notes stay in place. The built-in sounds are here too"));
    for (int i = 0; i < rn64::kBanks; ++i)
        set (bankButtons[(size_t) i], "Bank " + juce::String::charToString ((juce::juce_wchar) ('A' + i)) + "\n"
             + tr ("この面の 16 パッドを出す（← → キーでも切り替え）。その面が鳴っている間は赤くなる",
                   "Shows the 16 pads of this bank (or use the ← → keys). Turns red while the bank is ringing"));
    for (auto& v : pads)
        set (v->mute, tr ("Mute\nこのパッドの音だけを消す。叩けばほかのパッドは揺れるので、共鳴だけを聴ける",
                          "Mute\nSilences only this pad. Hitting it still shakes the others, so you can hear the resonance alone"));
    set (aboutButton, tr ("About\n版・ライセンス・保存用のフォルダー", "About\nVersion, license and the folder for saved kits"));
    about.applyLanguage();
    languageSwitch.repaint();
}

RN64Editor::RN64Editor (RN64Processor& p) : AudioProcessorEditor (p), proc (p), about (p.wrapperType)
{
    setLookAndFeel (&look);
    for (size_t i = 0; i < global.size(); ++i) { setUpKnob (global[i], kGlobalKnobs[i].second); attach (global[i], kGlobalKnobs[i].first); }
    for (int i = 0; i < rn64::kRooms; ++i) roomType.addItem (rn64::kRoomSpecs[(size_t) i].name, i + 1);
    for (int i = 0; i < rn64::kGates; ++i) gateType.addItem (rn64::kGateNames[(size_t) i], i + 1);
    for (size_t i = 0; i < RepeatClock::kRates.size(); ++i) repeatRate.addItem (RepeatClock::kRates[i].name, (int) i + 1);
    for (auto* c : { &roomType, &gateType, &repeatRate })
    {
        c->setWantsKeyboardFocus (false);
        c->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (*c);
    }
    gateTypeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "gatetype", gateType);
    roomTypeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "roomtype", roomType);
    for (size_t i = 0; i < kPadKnobs; ++i) setUpKnob (padKnobs[i], padParamDefs()[i].name);
    for (int i = 0; i < RN64Processor::kPads; ++i) addChildComponent (*pads.emplace_back (std::make_unique<PadView> (*this, i)));
    for (auto* b : { &kitButton, &padButton, &repeatButton })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (*b);
    }
    for (int i = 0; i < rn64::kBanks; ++i)
    {
        auto& b = bankButtons[(size_t) i];
        b.setButtonText (juce::String::charToString ((juce::juce_wchar) ('A' + i)));
        b.setWantsKeyboardFocus (false);
        b.setMouseClickGrabsKeyboardFocus (false);
        b.onClick = [this, i] { showBank (i); };
        addAndMakeVisible (b);
    }
    // 選んでいるパッドの MIDI ノートと、止め合いの番号。横にドラッグするか、ダブルクリックで数を打つ
    for (auto* sl : { &note, &choke, &out, &tempo })
    {
        sl->setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        sl->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        sl->setWantsKeyboardFocus (false);
        addAndMakeVisible (*sl);
    }
    note.setRange (0, 127, 1);
    note.textFromValueFunction = [] (double v) { return "Note " + juce::String ((int) v) + " (" + juce::MidiMessage::getMidiNoteName ((int) v, true, true, 3) + ")"; };
    choke.setRange (0, RN64Processor::kChokeGroups, 1);
    choke.textFromValueFunction = [] (double v) { return v < 1 ? juce::String ("Choke off") : "Choke " + juce::String ((int) v); };
    auto firstNumber = [] (const juce::String& t) { return (double) t.trimCharactersAtStart ("NoteChkOuMain ").getIntValue(); };
    note.valueFromTextFunction = firstNumber;
    choke.valueFromTextFunction = firstNumber;
    out.setRange (0, RN64Processor::kOuts, 1);
    out.textFromValueFunction = [] (double v) { return v < 1 ? juce::String ("Main Out") : "Out " + juce::String ((int) v); };
    out.valueFromTextFunction = firstNumber;
    out.onValueChange = [this] { proc.setPadOut (selected, (int) out.getValue()); };
    note.onValueChange = [this] { proc.setPadNote (selected, (int) note.getValue()); };
    choke.onValueChange = [this] { proc.setPadChoke (selected, (int) choke.getValue()); };
    // 音作りの補助。切ってから始まり、画面を閉じると止まる
    repeatButton.setClickingTogglesState (true);
    repeatButton.onClick = [this] { proc.repeatOn = repeatButton.getToggleState(); };
    repeatRate.setSelectedId (proc.repeatRate.load() + 1, juce::dontSendNotification);
    repeatRate.onChange = [this] { proc.repeatRate = repeatRate.getSelectedId() - 1; };
    tempo.setRange (40, 240, 1);
    tempo.textFromValueFunction = [this] (double v) { const float host = proc.hostBpm.load(); return juce::String (host > 0 ? juce::roundToInt (host) : (int) v) + " BPM"; };
    tempo.valueFromTextFunction = [] (const juce::String& t) { return t.getDoubleValue(); };
    tempo.setValue (proc.repeatBpm.load(), juce::dontSendNotification);
    tempo.setDoubleClickReturnValue (false, 0);
    tempo.onValueChange = [this] { proc.repeatBpm = (float) tempo.getValue(); };
    showTempo();
    hat.setRange (0, 1);  // 値は開き具合 (上が 1)
    hat.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 17);
    hat.setWantsKeyboardFocus (false);
    hat.textFromValueFunction = [] (double v) { const int c = juce::roundToInt (100 * (1 - v)); return c == 0 ? juce::String ("Open") : c == 100 ? juce::String ("Closed") : juce::String (c) + " %"; };
    hat.valueFromTextFunction = [] (const juce::String& t) { return t.startsWithIgnoreCase ("o") ? 1.0 : t.startsWithIgnoreCase ("c") ? 0.0 : 1 - t.getDoubleValue() / 100; };
    hat.setValue (1 - proc.hatPedal.load(), juce::dontSendNotification);
    hat.setDoubleClickReturnValue (true, 1);
    hat.onValueChange = [this] { proc.hatPedal = (float) (1 - hat.getValue()); };
    hatLabel.setText ("Hat Pedal", juce::dontSendNotification);
    hatLabel.setJustificationType (juce::Justification::centred);
    hatLabel.setFont (textFont (13.0f, false));
    hatLabel.setBorderSize ({ 0, 0, 0, 0 });
    addAndMakeVisible (hat);
    addAndMakeVisible (hatLabel);
    mapLabel.setText ("MIDI", juce::dontSendNotification);
    mapLabel.setJustificationType (juce::Justification::centred);
    mapLabel.setFont (textFont (14.0f, false));
    addAndMakeVisible (mapLabel);
    kitButton.onClick = [this] { showKitMenu(); };
    padButton.onClick = [this] { showPadMenu(); };
    for (auto& v : pads) v->colour = soundColour (proc, v->index);
    showBank (0);
    selectPad (0);
    refreshNames();
    setWantsKeyboardFocus (true);
    setSize (kSideX + kSideW + kMargin, kHead + 4 * (kPadH + kGap) + kMargin - kGap + 40);
    sendLookAndFeelChange();  // 数値の欄は、親が決まる前に作られるので、色と書体をここで入れ直す
    addAndMakeVisible (languageSwitch);
    aboutButton.setWantsKeyboardFocus (false);
    aboutButton.setMouseClickGrabsKeyboardFocus (false);
    aboutButton.onClick = [this] { about.open(); };
    addAndMakeVisible (aboutButton);
    addChildComponent (about);
    tooltipWindow.setOpaque (false);  // 影の角の外側は、下の画面が見える
    applyLanguage();
    startTimerHz (40);
}

RN64Editor::~RN64Editor()
{
    proc.repeatOn = false;  // 止めるボタンが見えなくなるので
    setLookAndFeel (nullptr);
}

// DAW のテンポが分かるときは、それを見せるだけにする
void RN64Editor::showTempo()
{
    shownHostBpm = proc.hostBpm.load();
    tempo.setEnabled (shownHostBpm <= 0);
    tempo.updateText();
}

void RN64Editor::setUpKnob (Knob& k, const juce::String& name)
{
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 17);
    k.slider.setWantsKeyboardFocus (false);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (textFont (14.0f, false));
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
    proc.repeatPad = pad;
    for (size_t i = 0; i < kPadKnobs; ++i) attach (padKnobs[i], padParamId (pad, padParamDefs()[i].id));
    refreshMapping();
    tintKnobs();
    repaint();
}

// つまみの色を、選んでいるパッドの色に合わせる (白いパッドは黄色で)
void RN64Editor::tintKnobs()
{
    const auto c = pads[(size_t) selected]->colour;
    for (auto& k : padKnobs) k.slider.setColour (juce::Slider::rotarySliderFillColourId, c == kPaper ? kYellow : c);
}

void RN64Editor::refreshMapping()
{
    if (selected < 0) return;
    note.setValue (proc.padNote (selected), juce::dontSendNotification);
    choke.setValue (proc.padChoke (selected), juce::dontSendNotification);
    out.setValue (proc.padOut (selected), juce::dontSendNotification);
    // 表示の文字は、値が同じでも選び直したパッドのものに合わせる
    note.updateText();
    choke.updateText();
    out.updateText();
}

// 面を替えると、同じ位置のパッドを選ぶ
void RN64Editor::showBank (int b)
{
    bank = juce::jlimit (0, rn64::kBanks - 1, b);
    for (auto& v : pads) v->setVisible (v->index / rn64::kBank == bank);
    for (int i = 0; i < rn64::kBanks; ++i) bankButtons[(size_t) i].setToggleState (i == bank, juce::dontSendNotification);
    if (selected >= 0) selectPad (bank * rn64::kBank + selected % rn64::kBank);
}

// 名前が変わったら描き直す (DAW が状態を戻したときも)
void RN64Editor::refreshNames()
{
    const int v = proc.nameVersion.load();
    if (v == shownNames) return;
    shownNames = v;
    kitButton.setButtonText (proc.kitName());
    refreshMapping();
    repaint();
}

// 保存用のフォルダーにあるファイルを、メニューから直接選べるようにする
static void addFiles (juce::PopupMenu& menu, bool kit, std::function<void (juce::File)> use)
{
    auto files = KitFile::folder (kit).findChildFiles (juce::File::findFiles, false, juce::String ("*") + (kit ? KitFile::kKitExt : KitFile::kPadExt));
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; });
    if (files.isEmpty()) return;
    menu.addSeparator();
    menu.addSectionHeader (kit ? "Saved kits" : "Saved pads");
    for (int i = 0; i < juce::jmin (200, files.size()); ++i) menu.addItem (files[i].getFileNameWithoutExtension(), [use, f = files[i]] { use (f); });
}

void RN64Editor::showKitMenu()
{
    juce::PopupMenu m;
    m.addItem ("Save kit...", [this] { chooseFile (true, true); });
    m.addItem ("Open kit...", [this] { chooseFile (true, false); });
    m.addItem ("Undo last load, paste or swap", proc.canUndoLoad(), false, [this] { proc.undoLoad(); refreshNames(); });
    m.addSeparator();
    m.addSectionHeader ("Built-in kits");
    m.addItem ("Factory Kit", [this] { proc.loadFactoryKit(); refreshNames(); });
    for (int i = 0; i < (int) rn64::extraKits().size(); ++i)
        m.addItem (rn64::extraKits()[(size_t) i].name, [this, i] { proc.loadExtraKit (i); refreshNames(); });
    addFiles (m, true, [this] (juce::File f) { useFile (true, false, f); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (kitButton).withDeletionCheck (*this));
}

void RN64Editor::showPadMenu()
{
    juce::PopupMenu m, factory;
    for (int b = 0; b < rn64::kBanks; ++b)
    {
        juce::PopupMenu sub;
        for (int i = b * rn64::kBank; i < (b + 1) * rn64::kBank; ++i)
            sub.addItem (rn64::factoryKit()[(size_t) i].name, [this, i] { proc.loadFactoryPad (selected, i); refreshNames(); });
        factory.addSubMenu ("Bank " + bankButtons[(size_t) b].getButtonText(), sub);
    }
    factory.addSeparator();
    {
        juce::PopupMenu sub;
        for (auto& from : rn64::extraPads()) sub.addItem (from.name, [this, &from] { proc.loadPreset (selected, from); refreshNames(); });
        factory.addSubMenu ("Claps & Flams", sub);
    }
    for (auto& k : rn64::extraKits())
    {
        juce::PopupMenu sub;
        for (auto& from : k.bankA) sub.addItem (from.name, [this, &from] { proc.loadPreset (selected, from); refreshNames(); });
        factory.addSubMenu (k.name, sub);
    }
    m.addSectionHeader (padLabel (selected) + "  " + proc.padName (selected));
    m.addItem ("Copy pad", [this] { proc.copyPad (selected); });
    if (const int from = proc.copiedPad(); from >= 0)
    {
        m.addItem ("Paste " + padLabel (from) + "  " + proc.copiedName(), [this] { proc.pastePad (selected); refreshNames(); });
        m.addItem ("Swap with " + padLabel (from) + "  " + proc.padName (from), from != selected, false, [this, from] { proc.swapPads (selected, from); refreshNames(); });
    }
    else
    {
        m.addItem ("Paste", false, false, [] {});
        m.addItem ("Swap with the copied pad", false, false, [] {});
    }
    m.addSeparator();
    m.addItem ("Save pad...", [this] { chooseFile (false, true); });
    m.addItem ("Open pad...", [this] { chooseFile (false, false); });
    m.addItem ("Undo last load, paste or swap", proc.canUndoLoad(), false, [this] { proc.undoLoad(); refreshNames(); });
    m.addSeparator();
    m.addSubMenu ("Factory sounds", factory);
    addFiles (m, false, [this] (juce::File f) { useFile (false, false, f); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (padButton).withDeletionCheck (*this));
}

void RN64Editor::chooseFile (bool kit, bool save)
{
    const juce::String ext (kit ? KitFile::kKitExt : KitFile::kPadExt);
    auto dir = lastFolder[kit ? 1 : 0];
    if (! dir.isDirectory()) { dir = KitFile::folder (kit); dir.createDirectory(); }
    const auto name = juce::File::createLegalFileName (kit ? proc.kitName() : proc.padName (selected));
    chooser = std::make_unique<juce::FileChooser> (juce::String (save ? "Save " : "Open ") + (kit ? "kit" : "pad"), save ? dir.getChildFile (name + ext) : dir, "*" + ext);
    const auto mode = juce::FileBrowserComponent::canSelectFiles
                     | (save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting : juce::FileBrowserComponent::openMode);
    chooser->launchAsync (mode, [this, kit, save, ext] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        if (save && ! f.hasFileExtension (ext)) f = f.getSiblingFile (f.getFileName() + ext);  // 名前に点があっても削らない
        lastFolder[kit ? 1 : 0] = f.getParentDirectory();
        useFile (kit, save, f);
    });
}

void RN64Editor::useFile (bool kit, bool save, const juce::File& f)
{
    juce::String notice;
    const auto error = kit ? (save ? proc.saveKit (f) : proc.loadKit (f, notice))
                           : (save ? proc.savePad (selected, f) : proc.loadPad (selected, f, notice));
    refreshNames();
    if (error.isNotEmpty()) juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "RN-64", error, {}, this);
    else if (notice.isNotEmpty()) juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "RN-64", notice, {}, this);
}

void RN64Editor::timerCallback()
{
    refreshNames();
    if (Lang::version() != shownLanguage) applyLanguage();  // ほかの RN-64 で切り替えたときも
    if (proc.hostBpm.load() != shownHostBpm) showTempo();
    if (const double open = 1 - proc.hatPedal.load(); ! hat.isMouseButtonDown() && std::abs (open - hat.getValue()) > 1e-4) hat.setValue (open, juce::dontSendNotification);  // CC4 で動いた分
    std::array<float, rn64::kBanks> most {};
    for (auto& v : pads)
    {
        // 小さな共鳴も見えるように、対数の目盛りで光らせる (-60 dB〜0 dB)
        const float db = juce::Decibels::gainToDecibels (proc.motion[(size_t) v->index].load() / 6.0f, -60.0f);
        const float g = juce::jlimit (0.0f, 1.0f, 1.0f + db / 60.0f);
        const auto colour = soundColour (proc, v->index);
        const bool changed = colour != v->colour;
        v->colour = colour;
        if (changed && v->index == selected) tintKnobs();
        v->phase = std::fmod (v->phase + 1.4f / 40, 1.0f);
        const bool moved = std::abs (g - v->glow) > 0.004f;
        if (moved) v->glow = g;
        if (moved || changed || v->glow > kStill) v->repaint();
        most[(size_t) (v->index / rn64::kBank)] = juce::jmax (most[(size_t) (v->index / rn64::kBank)], g);
    }
    // 出ていない面の揺れは、面のボタンの色で見せる
    for (size_t i = 0; i < most.size(); ++i)
        if (std::abs (most[i] - bankGlow[i]) > 0.01f)
        {
            bankGlow[i] = most[i];
            bankButtons[i].setColour (juce::TextButton::buttonColourId, kPaper.interpolatedWith (kRed, most[i] * 0.8f));
        }
}

bool RN64Editor::keyPressed (const juce::KeyPress& key)
{
    const auto c = juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) key.getKeyCode());
    if (about.isVisible() && key == juce::KeyPress::escapeKey) { about.setVisible (false); return true; }
    if (key.getModifiers().isAnyModifierKeyDown() || about.isVisible()) return false;
    if (key == juce::KeyPress::leftKey || key == juce::KeyPress::rightKey) { showBank (bank + (key == juce::KeyPress::leftKey ? -1 : 1)); return true; }
    for (int i = 0; i < rn64::kBank; ++i)
        if (c == (juce::juce_wchar) kKeys[i]) { proc.strikeFromUI (bank * rn64::kBank + i, 0.85f); return true; }
    return false;
}

void RN64Editor::paint (juce::Graphics& g)
{
    g.fillAll (kSky);
    g.setColour (kInk);
    g.setFont (titleFont (24.0f));
    g.drawText ("RN-64", kMargin, 0, 92, kHead, juce::Justification::centredLeft);
    g.setFont (titleFont (25.0f));
    g.drawFittedText (padLabel (selected) + "  " + proc.padName (selected), kPanelX + 12, 0, kPanelW - 110, kHead, juce::Justification::centredLeft, 1, 0.7f);
    g.setFont (textFont (12.5f, false));
    g.drawText ("Etudes ouvertes", kMargin + 94, 1, 94, kHead, juce::Justification::centredLeft);
    drawBox (g, juce::Rectangle<int> (kPanelX, kHead, kPanelW, getHeight() - kHead - kMargin).toFloat(), kPaper, 3, 6);  // 下端と影の厚さは、パッドと同じ
}

void RN64Editor::resized()
{
    auto place = [] (Knob& k, juce::Rectangle<int> r)
    {
        k.label.setBounds (r.removeFromTop (18));
        k.slider.setBounds (r);
    };
    kitButton.setBounds (kMargin + 4 * (kPadW + kGap) - kGap - 160, 9, 160, 26);
    for (int i = 0; i < rn64::kBanks; ++i) bankButtons[(size_t) i].setBounds (kMargin + 192 + i * 33, 9, 30, 26);
    padButton.setBounds (kPanelX + kPanelW - 84, 9, 84, 26);
    // 右の列の上: テンポに合わせて叩く補助 (どのパッドにも共通)。言語の切り替えは右下の隅
    repeatButton.setBounds (kSideX + 2, 9, 74, 26);
    repeatRate.setBounds (kSideX + 80, 9, 72, 26);
    tempo.setBounds (kSideX + 156, 9, 75, 23);
    languageSwitch.setBounds (kSideX + kSideW - 58, getHeight() - kMargin - 26, 58, 26);
    aboutButton.setBounds (languageSwitch.getBounds().translated (0, -32));
    about.setBounds (getLocalBounds());
    const int rowH = (getHeight() - kMargin - kHead + kGap) / 4;
    for (int p = 0; p < (int) pads.size(); ++p)
        pads[(size_t) p]->setBounds (kMargin + (p % 4) * (kPadW + kGap), kHead + (3 - (p % rn64::kBank) / 4) * rowH, kPadW, rowH - kGap);
    // 4 列に 16 個。5 列目は、鳴ったあとの音の行き先 (Room Send・Gate Send・Gate Cut) と、ハイハットのペダルの効き。6 列目は、何度も鳴らす設定と空気の雑音
    for (int i = 0; i < 16; ++i)
        place (padKnobs[(size_t) i], { kPanelX + 8 + (i % 4) * kKnobW, kHead + 6 + (i / 4) * 97, kKnobW, kKnobH });
    for (int i = 16; i < (int) kPadKnobs; ++i) place (padKnobs[(size_t) i], { kPanelX + 8 + (i / 4) * kKnobW, kHead + 6 + (i % 4) * 97, kKnobW, kKnobH });
    // 一番下の段: MIDI ノートと止め合い、出口
    juce::Rectangle<int> row (kPanelX + 8, kHead + 6 + 4 * 97 + 2, 6 * kKnobW, 22);
    mapLabel.setBounds (row.removeFromLeft (56));
    note.setBounds (row.removeFromLeft (180).reduced (3, 0));
    choke.setBounds (row.removeFromLeft (150).reduced (3, 0));
    out.setBounds (row.withTrimmedLeft (3).withTrimmedRight (5));
    const int half = kSideW / 2;
    place (global[0], { kSideX, kHead, half, 122 });
    place (global[6], { kSideX + half, kHead + 34, half, 88 });
    place (global[1], { kSideX, kHead + 126, half, 88 });
    place (global[2], { kSideX + half, kHead + 126, half, 88 });
    // 左に部屋、右にゲートリバーブ
    roomType.setBounds (kSideX + 2, kHead + 224, half - 4, 25);
    gateType.setBounds (kSideX + half + 2, kHead + 224, half - 4, 25);
    place (global[3], { kSideX, kHead + 253, half, 88 });
    place (global[4], { kSideX + half, kHead + 253, half, 88 });
    hatLabel.setBounds (kSideX, kHead + 345, 60, 18);
    hat.setBounds (kSideX + 2, kHead + 363, 56, 66);
    place (global[5], { kSideX + half / 2, kHead + 345, half, 84 });
}
