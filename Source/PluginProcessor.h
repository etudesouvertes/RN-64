#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "Kits.h"
#include "RepeatClock.h"

// パッドごとのつまみ。ID は「p01_tune」の形。パッドを増やしても、前からあるつまみの ID は変わらない
struct PadParamDef
{
    const char* id;
    const char* name;
    float rn64::PadParams::* field;
    float lo, hi, centre;  // centre: つまみの真ん中の値
    const char* unit;
};
constexpr size_t kPadKnobs = 23;
const std::array<PadParamDef, kPadKnobs>& padParamDefs();  // 画面に並べる順
juce::String padParamId (int pad, const char* id);
juce::String padLabel (int pad);  // 「A01」の形。面とその中の番号

class RN64Processor : public juce::AudioProcessor
{
public:
    static constexpr int kPads = rn64::kKitPads;
    static constexpr int kChokeGroups = 8;
    static constexpr int kOuts = rn64::Engine::kOuts;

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
    double getTailLengthSeconds() const override { return 14.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Factory Kit"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // 画面から叩く (どのスレッドからでもよい)
    void strikeFromUI (int pad, float velocity) { uiStrike[(size_t) pad].store (velocity); }

    // ハイハットのペダル (0 = 開く、1 = 閉じる)。MIDI の CC4 か画面で動かす演奏の操作で、保存しない
    std::atomic<float> hatPedal { 0.0f };

    // 音作りの補助: 選んでいるパッドを、テンポに合わせて繰り返し叩く。キットにも DAW の状態にも保存しない
    static constexpr float kRepeatVelocity = 108 / 127.0f;
    std::atomic<bool> repeatOn { false };
    std::atomic<int> repeatPad { 0 }, repeatRate { 2 };
    std::atomic<float> repeatBpm { 120.0f };  // DAW のテンポが分からないときに使う
    std::atomic<float> hostBpm { 0.0f };      // DAW のテンポ (画面用)。0 = 分からない

    // キットとパッドのファイル (KitFile.h)。どれもメッセージスレッドから呼ぶ。
    // 戻り値は、うまくいけば空、だめなら理由 (そのときは何も変わらない)。notice には、読めたが知らせたいことが入る
    juce::String saveKit (const juce::File&);
    juce::String loadKit (const juce::File&, juce::String& notice);
    juce::String savePad (int pad, const juce::File&);
    juce::String loadPad (int pad, const juce::File&, juce::String& notice);
    void loadFactoryKit();
    void loadExtraKit (int index);  // rn64::extraKits() の番号
    void loadFactoryPad (int pad, int source) { loadPreset (pad, rn64::factoryKit()[(size_t) source]); }
    void loadPreset (int pad, const rn64::PadPreset& from);
    // パッドのコピー・貼り付け・入れ替え。音・名前・止め合い・出口が動き、MIDI ノートだけは場所に残る。
    // コピーは写した時点の内容を覚える。貼り付けではミュートを変えない
    void copyPad (int pad) { copied = snapshot (pad); copiedFrom = pad; }
    int copiedPad() const { return copiedFrom; }  // -1 = まだない
    juce::String copiedName() const { return copied.name; }
    void pastePad (int pad);
    void swapPads (int a, int b);
    bool canUndoLoad() const { return ! undoState.isEmpty(); }
    void undoLoad();  // 最後の読み込み・貼り付け・入れ替えの前に戻す。もう一度呼ぶと、した後に戻る

    juce::String kitName() const { const juce::ScopedLock l (nameLock); return kit; }
    // ノートと止め合いは、音ではなくパッドの位置に付く。DAW から動かすつまみではなく、キットと DAW の状態に保存する
    int padNote (int pad) const { return notes[(size_t) pad].load(); }
    int padChoke (int pad) const { return chokes[(size_t) pad].load(); }  // 同じ番号のパッドは互いに止め合う。0 = なし
    void setPadNote (int pad, int note);
    void setPadChoke (int pad, int group);
    int padOut (int pad) const { return outs[(size_t) pad].load(); }  // 個別出力。0 = Main、1〜8 = Out 1〜8
    void setPadOut (int pad, int out);

    juce::String padName (int pad) const { const juce::ScopedLock l (nameLock); return names[(size_t) pad]; }
    std::atomic<int> nameVersion { 0 };  // 名前が変わるたびに増える (画面用)

    juce::AudioProcessorValueTreeState apvts;
    std::array<std::atomic<float>, kPads> motion {};  // 各パッドの今の揺れの大きさ (画面用)

private:
    void pushParams();
    void strike (int pad, float velocity);
    juce::RangedAudioParameter* padParam (int pad, const char* id) const { return apvts.getParameter (padParamId (pad, id)); }
    void setNames (const juce::String& kitName, const std::array<juce::String, kPads>&);
    void setPadName (int pad, const juce::String&);
    void setFactoryMapping();
    struct PadContent { std::array<float, kPadKnobs> value {}; juce::String name; int choke = 0, out = 0; bool mute = false; };
    PadContent snapshot (int pad) const;
    void place (int pad, const PadContent&, bool withMute);
    PadContent copied;
    int copiedFrom = -1;
    void keepForUndo() { undoState.reset(); getStateInformation (undoState); }

    juce::CriticalSection nameLock;  // DAW は、画面とは別のスレッドで状態を読み書きすることがある
    juce::String kit;
    std::array<juce::String, kPads> names;
    juce::MemoryBlock undoState;
    std::array<std::atomic<int>, kPads> notes {}, chokes {}, outs {};

    rn64::Engine engine { kPads };
    std::array<std::array<std::atomic<float>*, kPadKnobs>, kPads> raw {};
    std::array<std::atomic<float>*, kPads> rawMute {};
    std::atomic<float>* rawCoupling = nullptr;
    std::atomic<float>* rawReact = nullptr;
    std::atomic<float>* rawLink = nullptr;
    std::atomic<float>* rawOutput = nullptr;
    std::atomic<float>* rawRoomType = nullptr;
    std::atomic<float>* rawRoomAmount = nullptr;
    std::atomic<float>* rawGateType = nullptr;
    std::atomic<float>* rawGateTime = nullptr;
    std::atomic<float>* rawHuman = nullptr;
    std::array<std::atomic<float>, kPads> uiStrike {};
    RepeatClock repeat;
    double fs = 48000;
    int sinceMotion = 0;  // motion を測ってからのサンプル数
    juce::SmoothedValue<float> outGain { 1.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RN64Processor)
};
