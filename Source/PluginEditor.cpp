#include "PluginEditor.h"
#include "KitFile.h"

namespace
{
const juce::Colour kBack (0xff17191c), kPanel (0xff202327), kLine (0xff363b41), kInk (0xffe6e8ea), kDim (0xff9aa3ab), kGlow (0xffff9f45);
constexpr int kPadW = 116, kPadH = 92, kKnobW = 88, kKnobH = 92, kSideW = 236, kHead = 44, kGap = 8, kMargin = 12;
constexpr int kPanelX = kMargin + 4 * (kPadW + kGap) + 8, kPanelW = 5 * kKnobW + 16, kSideX = kPanelX + kPanelW + 8;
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
    setColour (juce::ComboBox::backgroundColourId, kBack);
    setColour (juce::ComboBox::textColourId, kInk);
    setColour (juce::ComboBox::arrowColourId, kDim);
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
    g.setColour (kInk);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawFittedText (proc.padName (index), getLocalBounds().withTrimmedTop (6).reduced (8, 28), juce::Justification::centred, 2, 0.8f);
    g.setColour (kInk.withAlpha (0.65f));
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (juce::String::charToString ((juce::juce_wchar) kKeys[index % rn64::kBank]) + "  /  " + juce::String (proc.padNote (index)),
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
    const std::array<std::pair<const char*, const char*>, 6> names { { { "coupling", "Resonance" }, { "react", "React" }, { "link", "Bank Link" }, { "roomamount", "Room" }, { "gatetime", "Gate Time" }, { "output", "Output" } } };
    for (size_t i = 0; i < names.size(); ++i) { setUpKnob (global[i], names[i].second); attach (global[i], names[i].first); }
    for (int i = 0; i < rn64::kRooms; ++i) roomType.addItem (rn64::kRoomSpecs[(size_t) i].name, i + 1);
    for (int i = 0; i < rn64::kGates; ++i) gateType.addItem (rn64::kGateNames[(size_t) i], i + 1);
    for (auto* c : { &roomType, &gateType })
    {
        c->setWantsKeyboardFocus (false);
        c->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (*c);
    }
    gateTypeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "gatetype", gateType);
    roomTypeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "roomtype", roomType);
    for (size_t i = 0; i < kPadKnobs; ++i) setUpKnob (padKnobs[i], padParamDefs()[i].name);
    for (int i = 0; i < RN64Processor::kPads; ++i) addChildComponent (*pads.emplace_back (std::make_unique<PadView> (*this, i)));
    for (auto* b : { &kitButton, &padButton })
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
    for (auto* sl : { &note, &choke })
    {
        sl->setColour (juce::Slider::trackColourId, kLine);
        sl->setColour (juce::Slider::textBoxOutlineColourId, kLine);
        sl->setWantsKeyboardFocus (false);
        addAndMakeVisible (*sl);
    }
    note.setRange (0, 127, 1);
    note.textFromValueFunction = [] (double v) { return "Note " + juce::String ((int) v) + " (" + juce::MidiMessage::getMidiNoteName ((int) v, true, true, 3) + ")"; };
    choke.setRange (0, RN64Processor::kChokeGroups, 1);
    choke.textFromValueFunction = [] (double v) { return v < 1 ? juce::String ("Choke off") : "Choke " + juce::String ((int) v); };
    auto firstNumber = [] (const juce::String& t) { return (double) t.trimCharactersAtStart ("NoteChk ").getIntValue(); };
    note.valueFromTextFunction = firstNumber;
    choke.valueFromTextFunction = firstNumber;
    note.onValueChange = [this] { proc.setPadNote (selected, (int) note.getValue()); };
    choke.onValueChange = [this] { proc.setPadChoke (selected, (int) choke.getValue()); };
    mapLabel.setText ("MIDI", juce::dontSendNotification);
    mapLabel.setJustificationType (juce::Justification::centred);
    mapLabel.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (mapLabel);
    kitButton.onClick = [this] { showKitMenu(); };
    padButton.onClick = [this] { showPadMenu(); };
    showBank (0);
    selectPad (0);
    refreshNames();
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
    refreshMapping();
    repaint();
}

void RN64Editor::refreshMapping()
{
    if (selected < 0) return;
    note.setValue (proc.padNote (selected), juce::dontSendNotification);
    choke.setValue (proc.padChoke (selected), juce::dontSendNotification);
    // 表示の文字は、値が同じでも選び直したパッドのものに合わせる
    note.updateText();
    choke.updateText();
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
    m.addItem ("Undo last load", proc.canUndoLoad(), false, [this] { proc.undoLoad(); refreshNames(); });
    m.addSeparator();
    m.addItem ("Factory Kit", [this] { proc.loadFactoryKit(); refreshNames(); });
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
    m.addSectionHeader (padLabel (selected) + "  " + proc.padName (selected));
    m.addItem ("Save pad...", [this] { chooseFile (false, true); });
    m.addItem ("Open pad...", [this] { chooseFile (false, false); });
    m.addItem ("Undo last load", proc.canUndoLoad(), false, [this] { proc.undoLoad(); refreshNames(); });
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
    std::array<float, rn64::kBanks> most {};
    for (auto& v : pads)
    {
        // 小さな共鳴も見えるように、対数の目盛りで光らせる (-60 dB〜0 dB)
        const float db = juce::Decibels::gainToDecibels (proc.motion[(size_t) v->index].load() / 6.0f, -60.0f);
        const float g = juce::jlimit (0.0f, 1.0f, 1.0f + db / 60.0f);
        if (std::abs (g - v->glow) > 0.004f) { v->glow = g; v->repaint(); }
        most[(size_t) (v->index / rn64::kBank)] = juce::jmax (most[(size_t) (v->index / rn64::kBank)], g);
    }
    // 出ていない面の揺れは、面のボタンの色で見せる
    for (size_t i = 0; i < most.size(); ++i)
        if (std::abs (most[i] - bankGlow[i]) > 0.01f)
        {
            bankGlow[i] = most[i];
            bankButtons[i].setColour (juce::TextButton::buttonColourId, kBack.interpolatedWith (kGlow, most[i] * 0.6f));
        }
}

bool RN64Editor::keyPressed (const juce::KeyPress& key)
{
    const auto c = juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) key.getKeyCode());
    if (key.getModifiers().isAnyModifierKeyDown()) return false;
    if (key == juce::KeyPress::leftKey || key == juce::KeyPress::rightKey) { showBank (bank + (key == juce::KeyPress::leftKey ? -1 : 1)); return true; }
    for (int i = 0; i < rn64::kBank; ++i)
        if (c == (juce::juce_wchar) kKeys[i]) { proc.strikeFromUI (bank * rn64::kBank + i, 0.85f); return true; }
    return false;
}

void RN64Editor::paint (juce::Graphics& g)
{
    g.fillAll (kBack);
    g.setColour (kInk);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("RN-64", kMargin, 0, 100, kHead, juce::Justification::centredLeft);
    g.drawText (padLabel (selected) + "  " + proc.padName (selected), kPanelX + 12, 0, kPanelW - 110, kHead, juce::Justification::centredLeft);
    g.setColour (kDim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("Etudes ouvertes", kMargin + 88, 2, 110, kHead, juce::Justification::centredLeft);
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
    kitButton.setBounds (kMargin + 4 * (kPadW + kGap) - kGap - 160, 9, 160, 26);
    for (int i = 0; i < rn64::kBanks; ++i) bankButtons[(size_t) i].setBounds (kMargin + 192 + i * 33, 9, 30, 26);
    padButton.setBounds (kPanelX + kPanelW - 84, 9, 84, 26);
    const int rowH = (getHeight() - kMargin - kHead + kGap) / 4;
    for (int p = 0; p < (int) pads.size(); ++p)
        pads[(size_t) p]->setBounds (kMargin + (p % 4) * (kPadW + kGap), kHead + (3 - (p % rn64::kBank) / 4) * rowH, kPadW, rowH - kGap);
    // 4 列に 16 個。5 列目は、鳴ったあとの音の行き先 (Room Send・Gate Send・Gate Cut)
    for (int i = 0; i < 16; ++i)
        place (padKnobs[(size_t) i], { kPanelX + 8 + (i % 4) * kKnobW, kHead + 6 + (i / 4) * 98, kKnobW, kKnobH });
    for (int i = 16; i < (int) kPadKnobs; ++i) place (padKnobs[(size_t) i], { kPanelX + 8 + 4 * kKnobW, kHead + 6 + (i - 16) * 98, kKnobW, kKnobH });
    // 一番下の段: MIDI ノートと止め合い
    juce::Rectangle<int> row (kPanelX + 8, kHead + 6 + 4 * 98 + 2, 4 * kKnobW, 22);
    mapLabel.setBounds (row.removeFromLeft (56));
    note.setBounds (row.removeFromLeft (150).reduced (3, 0));
    choke.setBounds (row.removeFromLeft (130).reduced (3, 0));
    const int half = kSideW / 2;
    place (global[0], { kSideX, kHead, kSideW, 122 });
    place (global[1], { kSideX, kHead + 126, half, 88 });
    place (global[2], { kSideX + half, kHead + 126, half, 88 });
    // 左に部屋、右にゲートリバーブ
    roomType.setBounds (kSideX + 2, kHead + 224, half - 4, 25);
    gateType.setBounds (kSideX + half + 2, kHead + 224, half - 4, 25);
    place (global[3], { kSideX, kHead + 253, half, 88 });
    place (global[4], { kSideX + half, kHead + 253, half, 88 });
    place (global[5], { kSideX + half / 2, kHead + 345, half, 84 });
}
