#pragma once
#include "PluginProcessor.h"
#include "Lang.h"

// 画面: 左に 4×4 のパッド (A〜D の 4 面を切り替える。左下が 1 番)、中央に選んでいるパッドのつまみ、右に全体のつまみ
class RN64Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RN64Editor (RN64Processor&);
    ~RN64Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;  // 1〜4・Q〜R・A〜F・Z〜V の 4 段で、出ている面を叩く。← → で面を替える

private:
    struct Look : juce::LookAndFeel_V4
    {
        Look();
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
        void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
        void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
        void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
        juce::Font getPopupMenuFont() override;
        int getSliderThumbRadius (juce::Slider& s) override { return s.getSliderStyle() == juce::Slider::LinearVertical ? 4 : LookAndFeel_V4::getSliderThumbRadius (s); }
        juce::Label* createSliderTextBox (juce::Slider&) override;
        juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
        void drawTooltip (juce::Graphics&, const juce::String&, int, int) override;
    };
    // 説明文の言語の切り替え (JA | EN)。押した側の言語にする
    struct LanguageSwitch : juce::Component, juce::SettableTooltipClient
    {
        LanguageSwitch();
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
    };
    // About の画面 (エディター全体に重ねる)。版・著作権とライセンス (AGPLv3 の「適切な法的告知」)・リンク・保存用のフォルダー。DF-8 と同じ中身
    struct About : juce::Component
    {
        explicit About (juce::AudioProcessor::WrapperType);
        void applyLanguage();
        void open() { setVisible (true); toFront (false); }
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        juce::Rectangle<int> box() const { return getLocalBounds().withSizeKeepingCentre (640, 352); }
        juce::AudioProcessor::WrapperType wrapper;
        std::unique_ptr<juce::Drawable> logo;
        juce::TextButton closeButton { "X" }, folderButton;
        juce::HyperlinkButton repoLink, licenseLink;
        struct Line { juce::Rectangle<int> area; juce::String text; };
        std::vector<Line> lines;
    };
    struct PadView : juce::Component, juce::TooltipClient
    {
        PadView (RN64Editor&, int);
        void resized() override;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        juce::String getTooltip() override;
        RN64Editor& editor;
        RN64Processor& proc;
        int index;
        float glow = 0, phase = 0;  // 揺れの大きさ (0〜1) と、線の進み具合
        juce::Colour colour;
        juce::TextButton mute { "M" };
        juce::AudioProcessorValueTreeState::ButtonAttachment muteAttachment;
    };
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    void setUpKnob (Knob&, const juce::String& name);
    void attach (Knob&, const juce::String& id);
    void selectPad (int);
    void showBank (int);
    void refreshMapping();
    void tintKnobs();
    void applyLanguage();  // 説明文を今の言語で入れ直す
    void timerCallback() override;

    // キットとパッドのメニュー
    void showKitMenu();
    void showPadMenu();
    void chooseFile (bool kit, bool save);
    void useFile (bool kit, bool save, const juce::File&);
    void refreshNames();

    RN64Processor& proc;
    Look look;
    std::vector<std::unique_ptr<PadView>> pads;
    std::array<Knob, 7> global;               // Resonance・React・Bank Link・Room・Gate Time・Output・Human
    juce::ComboBox roomType, gateType;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> roomTypeAttachment, gateTypeAttachment;
    std::array<juce::TextButton, rn64::kBanks> bankButtons;
    std::array<float, rn64::kBanks> bankGlow {};
    int bank = 0;
    juce::Slider note { juce::Slider::LinearBar, juce::Slider::TextBoxLeft }, choke { juce::Slider::LinearBar, juce::Slider::TextBoxLeft }, out { juce::Slider::LinearBar, juce::Slider::TextBoxLeft };
    // 音作りの補助: 選んでいるパッドを、テンポに合わせて繰り返し叩く (保存しない)
    juce::TextButton repeatButton { "Repeat" };
    juce::ComboBox repeatRate;
    juce::Slider tempo { juce::Slider::LinearBar, juce::Slider::TextBoxLeft };
    void showTempo();
    juce::Slider hat { juce::Slider::LinearVertical, juce::Slider::TextBoxBelow };  // ハイハットのペダル。上が開く、下が閉じる
    juce::Label hatLabel;
    juce::Label mapLabel;
    std::array<Knob, kPadKnobs> padKnobs;     // 選んでいるパッドのつまみ。選び直すと、つなぎ先のパラメーターを替える
    int selected = -1;
    juce::TextButton kitButton, padButton { "Pad..." };
    std::unique_ptr<juce::FileChooser> chooser;
    std::array<juce::File, 2> lastFolder;  // [0] パッド、[1] キット
    int shownNames = -1, shownLanguage = -1;
    float shownHostBpm = 0;
    LanguageSwitch languageSwitch;
    juce::TextButton aboutButton { "About" };
    About about;
    juce::TooltipWindow tooltipWindow { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RN64Editor)
};
