// プラグイン本体を DAW なしで動かす検査: MIDI・画面からの打撃・状態の保存。引数にフォルダーを渡すと、画面の PNG も書き出す
#include "PluginProcessor.h"
#include "KitFile.h"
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

    // キットとパッドのファイル
    {
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("rn64-test-" + juce::Uuid().toString());
        auto values = [] (RN64Processor& p) { std::vector<float> v; for (auto* q : p.getParameters()) v.push_back (q->getValue()); return v; };
        auto close = [] (const std::vector<float>& x, const std::vector<float>& y) { for (size_t i = 0; i < x.size(); ++i) if (std::abs (x[i] - y[i]) > 1e-4f) { std::printf ("  parameter %d: %g / %g\n", (int) i, x[i], y[i]); return false; } return x.size() == y.size(); };
        juce::Random rnd (3);
        for (auto* q : a.getParameters()) q->setValueNotifyingHost (q->isBoolean() ? (float) rnd.nextInt (2) : rnd.nextFloat());
        const auto kitFile = dir.getChildFile (juce::String::fromUTF8 ("夜のキット v1.2.rn64kit")), padFile = dir.getChildFile ("My Pad.rn64pad");
        juce::String notice;
        ok &= report ("save a pad and a kit", a.savePad (3, padFile).isEmpty() && a.saveKit (kitFile).isEmpty());
        const auto saved = values (a);

        RN64Processor c;
        const auto before = values (c);
        ok &= report ("kit round trip with names", c.loadKit (kitFile, notice).isEmpty() && notice.isEmpty() && close (values (c), saved)
                                                       && c.padName (3) == "My Pad" && c.padName (0) == "Kick" && c.kitName() == juce::String::fromUTF8 ("夜のキット v1.2"));
        juce::MemoryBlock st;
        c.getStateInformation (st);
        RN64Processor d;
        d.setStateInformation (st.getData(), (int) st.getSize());
        ok &= report ("names are kept in the DAW project", d.padName (3) == "My Pad" && d.kitName() == c.kitName());
        c.undoLoad();
        ok &= report ("undo goes back to before the load", close (values (c), before) && c.kitName() == "Factory Kit" && c.padName (3) == "Block");
        c.undoLoad();
        ok &= report ("undo again returns to the load", close (values (c), saved) && c.padName (3) == "My Pad");
        c.loadFactoryKit();
        ok &= report ("factory kit", close (values (c), before) && c.padName (3) == "Block");

        // パッドの音を別のパッドへ。ほかのパッドは変わらない
        bool only = c.loadPad (7, padFile, notice).isEmpty() && c.padName (7) == "My Pad";
        for (int p = 0; p < RN64Processor::kPads; ++p)
            for (auto& def : padParamDefs())
            {
                const float got = c.apvts.getParameter (padParamId (p, def.id))->getValue();
                const auto want = p == 7 ? a.apvts.getParameter (padParamId (3, def.id))->getValue() : d.apvts.getParameter (padParamId (p, def.id))->getDefaultValue();
                only &= std::abs (got - want) < 1e-4f;
            }
        ok &= report ("a pad loads into another pad only", only);
        c.loadFactoryPad (7, kit::Snare);
        ok &= report ("factory sound into a pad", c.padName (7) == "Snare" && std::abs (c.apvts.getRawParameterValue ("p08_tune")->load() - 194) < 0.1f);

        // 壊れたファイル・別の種類のファイルでは、何も変わらない
        const auto now = values (c);
        auto put = [&] (const char* name, const juce::String& t) { auto f = dir.getChildFile (name); f.replaceWithText (t); return f; };
        bool refused = true;
        for (auto& f : { put ("empty.rn64kit", ""), put ("cut.rn64kit", kitFile.loadFileAsString().substring (0, 900)), put ("other.rn64kit", "{\"format\":\"DF-8 Voice\"}"),
                         put ("nopads.rn64kit", "{\"format\":\"RN-64 Kit\",\"version\":1}"), put ("list.rn64kit", "[1,2]"), padFile, dir.getChildFile ("missing.rn64kit") })
            refused &= c.loadKit (f, notice).isNotEmpty();
        refused &= c.loadPad (0, kitFile, notice).isNotEmpty();
        ok &= report ("broken files change nothing", refused && close (values (c), now) && c.padName (7) == "Snare");

        // 足りない値は初期値、範囲外は範囲内、数でない値は初期値にして知らせる
        const auto odd = put ("odd.rn64kit", "{\"format\":\"RN-64 Kit\",\"version\":9,\"params\":{\"coupling\":7},\"pads\":[{\"params\":{\"tune\":-5,\"decay\":\"x\",\"mass\":1e999,\"new\":1}}]}");
        const bool read = c.loadKit (odd, notice).isEmpty();
        auto raw = [&] (const char* id) { return c.apvts.getRawParameterValue (id)->load(); };
        ok &= report ("odd values are made safe", read && notice.contains ("newer") && notice.contains ("unreadable") && raw ("coupling") == 1.0f && std::abs (raw ("p01_tune") - 25) < 0.01f
                                                      && std::abs (raw ("p01_decay") - 0.9f) < 0.01f && std::isfinite (raw ("p01_mass")) && raw ("p01_mass") <= 10.01f && std::abs (raw ("p03_tune") - 194) < 0.1f);
        dir.deleteRecursively();
    }

    bool texts = true;
    for (auto* p : b.getParameters())
        texts &= std::abs (p->getValueForText (p->getText (p->getValue(), 64)) - p->getValue()) < 0.01f;
    ok &= report ("values can be typed back", texts);

    a.loadFactoryKit();
    a.loadFactoryPad (3, kit::Bell);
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
