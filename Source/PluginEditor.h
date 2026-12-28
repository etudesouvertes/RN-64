#pragma once
#include "PluginProcessor.h"

// 画面: 左に 4×4 のパッド (左下が MIDI 36)、中央に選んでいるパッドのつまみ、右に全体のつまみ
class RN64Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RN64Editor (RN64Processor&);
    ~RN64Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;  // 1〜4・Q〜R・A〜F・Z〜V の 4 段で叩く

private:
    struct Look : juce::LookAndFeel_V4
    {
        Look();
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    };
    struct PadView : juce::Component
    {
        PadView (RN64Editor&, int);
        void resized() override;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        RN64Editor& editor;
        RN64Processor& proc;
        int index;
        float glow = 0;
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
    void timerCallback() override;

    RN64Processor& proc;
    Look look;
    std::vector<std::unique_ptr<PadView>> pads;
    std::array<Knob, 3> global;               // Resonance・React・Output
    std::array<Knob, kPadKnobs> padKnobs;     // 選んでいるパッドのつまみ。選び直すと、つなぎ先のパラメーターを替える
    int selected = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RN64Editor)
};
