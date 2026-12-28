// プラグイン本体を DAW なしで動かす検査: MIDI・画面からの打撃・状態の保存。引数にフォルダーを渡すと、画面の PNG も書き出す
#include "PluginProcessor.h"
#include <cstdio>

namespace kit = rn64::kit;

static bool report (const char* name, bool ok) { std::printf ("%-44s %s\n", name, ok ? "ok" : "FAIL"); return ok; }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    bool ok = true;
    RN64Processor a;
    a.setPlayConfigDetails (0, 2, 48000, 512);
    a.prepareToPlay (48000, 512);
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer none;

    a.processBlock (buf, none);
    ok &= report ("silent before the first hit", buf.getMagnitude (0, 512) == 0);

    juce::MidiBuffer hit;
    hit.addEvent (juce::MidiMessage::noteOn (10, 36, 1.0f), 300);
    a.processBlock (buf, hit);
    ok &= report ("note 36 starts at its sample", buf.getMagnitude (0, 300) == 0 && buf.getMagnitude (300, 212) > 0);
    for (int i = 0; i < 20; ++i) a.processBlock (buf, none);
    ok &= report ("kick moves snare and metal", a.motion[kit::Snare] > 1e-4f && a.motion[kit::Metal] > 1e-4f);

    juce::MidiBuffer off;
    off.addEvent (juce::MidiMessage::allSoundOff (1), 0);
    a.processBlock (buf, off);
    ok &= report ("all sound off", buf.getMagnitude (0, 512) == 0);
    a.strikeFromUI (2, 0.8f);
    a.processBlock (buf, none);
    ok &= report ("strike from the editor", buf.getMagnitude (0, 512) > 0);

    // ミュートしたキックは、自分の音だけが消えて、ほかのパッドを揺らす
    a.processBlock (buf, off);
    a.apvts.getParameter ("p01_mute")->setValueNotifyingHost (1.0f);
    for (int i = 0; i < 20; ++i) a.processBlock (buf, none);
    a.strikeFromUI (0, 1.0f);
    float with = 0, without = 0;
    for (int i = 0; i < 20; ++i) { a.processBlock (buf, none); with = juce::jmax (with, buf.getMagnitude (0, 512)); }
    a.processBlock (buf, off);
    a.apvts.getParameter ("coupling")->setValueNotifyingHost (0.0f);
    for (int i = 0; i < 20; ++i) a.processBlock (buf, none);
    a.strikeFromUI (0, 1.0f);
    for (int i = 0; i < 20; ++i) { a.processBlock (buf, none); without = juce::jmax (without, buf.getMagnitude (0, 512)); }
    ok &= report ("muted kick leaves only the resonance", with > 0.01f && without == 0);

    // 閉じたハイハットが、開いたハイハットを止める。共鳴は切っておく (このときは 0 %)
    auto openHatAfter = [&] (int second)
    {
        a.processBlock (buf, off);
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::noteOn (10, 46, 1.0f), 0);
        a.processBlock (buf, m);
        for (int i = 0; i < 5; ++i) a.processBlock (buf, none);
        m.clear();
        m.addEvent (juce::MidiMessage::noteOn (10, second, 1.0f), 0);
        a.processBlock (buf, m);
        for (int i = 0; i < 15; ++i) a.processBlock (buf, none);
        return a.motion[kit::OpenHat].load();
    };
    ok &= report ("closed hat chokes the open hat", openHatAfter (42) < 0.01f * openHatAfter (38));

    a.apvts.getParameter ("p03_tune")->setValueNotifyingHost (0.7f);
    a.apvts.getParameter ("coupling")->setValueNotifyingHost (0.9f);
    juce::MemoryBlock state;
    a.getStateInformation (state);
    RN64Processor b;
    b.setStateInformation (state.getData(), (int) state.getSize());
    bool same = true;
    for (int i = 0; i < a.getParameters().size(); ++i)
        same &= std::abs (a.getParameters()[i]->getValue() - b.getParameters()[i]->getValue()) < 1e-5f;
    ok &= report ("state round trip", same);

    bool texts = true;
    for (auto* p : b.getParameters())
        texts &= std::abs (p->getValueForText (p->getText (p->getValue(), 64)) - p->getValue()) < 0.01f;
    ok &= report ("values can be typed back", texts);

    std::unique_ptr<juce::AudioProcessorEditor> ed (a.createEditor());
    ok &= report ("editor opens", ed != nullptr && ed->getWidth() > 0);
    if (argc > 1)
    {
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::noteOn (10, 36, 1.0f), 0);
        a.processBlock (buf, m);
        for (int i = 0; i < 4; ++i) a.processBlock (buf, none);
        juce::Thread::sleep (60);  // 画面のタイマー (40 Hz) が回る時刻まで待つ
        juce::Timer::callPendingTimersSynchronously();
        auto file = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getChildFile ("editor.png");
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds()), out);
    }
    std::printf ("%s\n", ok ? "all ok" : "FAILED");
    return ok ? 0 : 1;
}
