#pragma once
#include "PluginProcessor.h"

// 試作の画面: パッドを横に並べ、下にそれぞれのつまみ。右の欄に全体のつまみ
class RN64Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RN64Editor (RN64Processor&);
    ~RN64Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;  // Z・X・C で叩く

private:
    struct Look : juce::LookAndFeel_V4
    {
        Look();
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    };
    struct PadView : juce::Component
    {
        PadView (RN64Processor&, int);
        void resized() override;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        RN64Processor& proc;
        int index;
        float glow = 0;
        juce::TextButton mute { "Mute" };
        juce::AudioProcessorValueTreeState::ButtonAttachment muteAttachment;
    };
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    Knob& addKnob (const juce::String& id, const juce::String& name);
    void timerCallback() override;

    RN64Processor& proc;
    Look look;
    std::vector<std::unique_ptr<PadView>> pads;
    std::vector<std::unique_ptr<Knob>> knobs;  // 先頭の 3 つが全体、残りはパッドごとに 12 個

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RN64Editor)
};
