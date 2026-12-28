#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

// パッドごとのつまみ。ID は「p01_tune」の形。パッドを増やしても、前からあるつまみの ID は変わらない
struct PadParamDef
{
    const char* id;
    const char* name;
    float rn64::PadParams::* field;
    float lo, hi, centre;  // centre: つまみの真ん中の値
    const char* unit;
};
const std::array<PadParamDef, 12>& padParamDefs();
juce::String padParamId (int pad, const char* id);

class RN64Processor : public juce::AudioProcessor
{
public:
    static constexpr int kPads = rn64::kProtoPads;  // 試作は 3。音源は 64 まで動く

    RN64Processor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "RN-64"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Prototype Kit"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // 画面から叩く (どのスレッドからでもよい)
    void strikeFromUI (int pad, float velocity) { uiStrike[(size_t) pad].store (velocity); }

    juce::AudioProcessorValueTreeState apvts;
    std::array<std::atomic<float>, kPads> motion {};  // 各パッドの今の揺れの大きさ (画面用)

private:
    void pushParams();

    rn64::Engine engine { kPads };
    std::array<std::array<std::atomic<float>*, 12>, kPads> raw {};
    std::array<std::atomic<float>*, kPads> rawMute {};
    std::atomic<float>* rawCoupling = nullptr;
    std::atomic<float>* rawReact = nullptr;
    std::atomic<float>* rawOutput = nullptr;
    std::array<std::atomic<float>, kPads> uiStrike {};
    juce::SmoothedValue<float> outGain { 1.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RN64Processor)
};
