// プラグイン本体を DAW なしで動かす検査: MIDI・画面からの打撃・状態の保存。引数にフォルダーを渡すと、画面の PNG も書き出す
#include "Lang.h"
#include "PluginProcessor.h"
#include "KitFile.h"
#include <set>
#include <cstdio>

namespace kit = rn64::kit;

static bool report (const char* name, bool ok) { std::printf ("%-44s %s\n", name, ok ? "ok" : "FAIL"); return ok; }

int main (int argc, char** argv)
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);  // 途中で止まったとき、どこまで進んだか分かるように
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
    {
        // DAW が 0 と 1 の間の値を送っても、Mute は入か切のどちらか（保存して読み戻しても同じ値になるように）
        RN64Processor p;
        auto* mute = p.apvts.getParameter ("p01_mute");
        bool snapped = mute->getNumSteps() == 2 && mute->getText (0, 16) == "Off" && mute->getText (1, 16) == "On";
        for (float v : { 0.84f, 0.3f, 0.6f, 0.0f, 1.0f })
        {
            mute->setValueNotifyingHost (v);
            snapped &= mute->getValue() == (v < 0.5f ? 0.0f : 1.0f);
        }
        ok &= report ("Mute is only ever off or on", snapped);
    }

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

    // どの面のパッドも、自分のノートで鳴る。ノートと止め合いは変えられる
    {
        RN64Processor n;
        n.setPlayConfigDetails (0, 2, 48000, 512);
        n.apvts.getParameter ("coupling")->setValueNotifyingHost (0.0f);
        n.prepareToPlay (48000, 512);
        auto play = [&] (int note) { juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (10, note, 1.0f), 0); n.processBlock (buf, m); };
        bool own = true;
        for (int p = 0; p < RN64Processor::kPads; ++p)
        {
            n.processBlock (buf, off);
            play (36 + p);
            for (int q = 0; q < RN64Processor::kPads; ++q) own &= (n.motion[(size_t) q] > 0) == (q == p);
        }
        ok &= report ("notes 36-99 play the 64 pads", own);
        n.setPadNote (40, 20);
        n.setPadChoke (40, 3);
        n.setPadChoke (48, 3);
        n.processBlock (buf, off);
        play (20);
        const float ringing = n.motion[40];
        play (84);
        for (int i = 0; i < 15; ++i) n.processBlock (buf, none);
        ok &= report ("changed note and choke group", ringing > 0 && n.motion[40] < 0.01f * ringing && n.motion[48] > 0);
        juce::MemoryBlock st;
        n.getStateInformation (st);
        RN64Processor k;
        k.setStateInformation (st.getData(), (int) st.getSize());
        ok &= report ("note and choke are kept", k.padNote (40) == 20 && k.padChoke (40) == 3 && k.padNote (41) == 77 && k.padChoke (kit::OpenHat) == 1);

        // 16 パッドのころに DAW へ保存した状態: 前の 16 パッドはそのまま、残りは同梱の音
        n.apvts.getParameter ("p02_tune")->setValueNotifyingHost (0.25f);
        n.getStateInformation (st);
        auto xml = juce::AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize());
        for (int i = xml->getNumChildElements(); --i >= 0;)
        {
            auto* c = xml->getChildElement (i);
            const auto id = c->getStringAttribute ("id");
            if (id == "link" || (id.startsWithChar ('p') && id.substring (1, 3).getIntValue() > 16)) xml->removeChildElement (c, true);
        }
        for (int p = 0; p < RN64Processor::kPads; ++p) for (auto* a2 : { "note", "choke" }) xml->removeAttribute (juce::Identifier (padParamId (p, a2)));
        for (int p = 16; p < RN64Processor::kPads; ++p) xml->removeAttribute (juce::Identifier (padParamId (p, "name")));
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary (*xml, old);
        RN64Processor o;
        o.setStateInformation (old.getData(), (int) old.getSize());
        ok &= report ("a 16-pad project still opens", std::abs (o.apvts.getParameter ("p02_tune")->getValue() - 0.25f) < 1e-4f && o.padNote (40) == 76 && o.padChoke (kit::ClosedHat) == 1
                                                         && o.padName (63) == "Long Tube 4" && std::abs (o.apvts.getRawParameterValue ("p17_tune")->load() - 165) < 0.1f);
    }

    // 部屋: スネアが鳴り終わっても響きが残る。Room Send 0 % のパッドは送らない
    {
        auto tail = [&] (float amount, float send)
        {
            RN64Processor r;
            r.setPlayConfigDetails (0, 2, 48000, 512);
            auto put = [&] (const char* id, float v) { auto* q = r.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
            put ("coupling", 0); put ("roomtype", 3); put ("roomamount", amount); put ("p03_room", send);
            r.prepareToPlay (48000, 512);
            r.strikeFromUI (kit::Snare, 1.0f);
            for (int i = 0; i < 200; ++i) r.processBlock (buf, none);
            const float heard = buf.getMagnitude (0, 512);
            r.processBlock (buf, off);
            return std::pair (heard, buf.getMagnitude (0, 512));
        };
        const auto church = tail (1, 1), dry = tail (0, 1), unsent = tail (1, 0);
        ok &= report ("church rings on, all sound off stops it", church.first > 1e-3f && church.second == 0 && church.first > 100 * dry.first && unsent.first == dry.first);
    }

    // ゲートリバーブ: 送ったパッドだけに掛かる
    {
        auto play = [&] (float send, int type)
        {
            RN64Processor g;
            g.setPlayConfigDetails (0, 2, 48000, 512);
            auto put = [&] (const char* id, float v) { auto* q = g.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
            put ("coupling", 0); put ("roomamount", 0); put ("gatetype", (float) type); put ("p03_gate", send);
            g.prepareToPlay (48000, 512);
            std::array<std::vector<float>, 2> x;
            for (int pad : { kit::Rim, kit::Snare })
            {
                g.processBlock (buf, off);
                g.strikeFromUI (pad, 1.0f);
                for (int i = 0; i < 24; ++i) { g.processBlock (buf, none); x[pad == kit::Snare].push_back (buf.getRMSLevel (0, 0, 512)); }
            }
            return x;
        };
        const auto dry = play (0, 0), studio = play (1, 0), digital = play (1, 1);
        ok &= report ("gate only where it is sent", studio[0] == dry[0] && digital[0] == dry[0] && studio[1][20] > 1.5f * dry[1][20] && digital[1][20] > 1.5f * dry[1][20]);
    }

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
        a.setPadNote (50, 7);
        a.setPadChoke (50, 5);
        ok &= report ("save again with a new mapping", a.saveKit (kitFile).isEmpty());

        RN64Processor c;
        const auto before = values (c);
        ok &= report ("kit round trip with names", c.loadKit (kitFile, notice).isEmpty() && notice.isEmpty() && close (values (c), saved)
                                                       && c.padNote (50) == 7 && c.padChoke (50) == 5 && c.padName (3) == "My Pad" && c.padName (0) == "Kick" && c.kitName() == juce::String::fromUTF8 ("夜のキット v1.2"));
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

        // Tube を知らない古いキットと DAW の状態では、筒の音 (D05) でも Tube は 0。つまみの初期値は 0 ではない
        {
            RN64Processor t;
            const auto tubeId = padParamId (52, "tube");
            const bool factoryHasTube = t.apvts.getRawParameterValue (tubeId)->load() > 0.5f;
            const auto f = dir.getChildFile ("old.rn64kit");
            bool good = factoryHasTube && t.saveKit (f).isEmpty();
            auto root = juce::JSON::parse (f.loadFileAsString());
            for (auto& pad : *root.getProperty ("pads", {}).getArray()) pad.getProperty ("params", {}).getDynamicObject()->removeProperty ("tube");
            f.replaceWithText (juce::JSON::toString (root));
            good = good && t.loadKit (f, notice).isEmpty() && t.apvts.getRawParameterValue (tubeId)->load() == 0.0f;
            t.loadFactoryKit();
            t.getStateInformation (st);
            auto xml = juce::AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize());
            for (int i = xml->getNumChildElements(); --i >= 0;) if (xml->getChildElement (i)->getStringAttribute ("id").endsWith ("_tube")) xml->removeChildElement (xml->getChildElement (i), true);
            juce::AudioProcessor::copyXmlToBinary (*xml, st);
            t.setStateInformation (st.getData(), (int) st.getSize());
            ok &= report ("sounds from before Tube stay as they were", good && t.apvts.getRawParameterValue (tubeId)->load() == 0.0f);
        }

        // 部屋を知らない古いキットと DAW の状態では、部屋の量は 0
        {
            RN64Processor t;
            auto amount = [&] { return t.apvts.getRawParameterValue ("roomamount")->load(); };
            const auto f = dir.getChildFile ("before-room.rn64kit");
            bool good = amount() > 0.1f && t.saveKit (f).isEmpty() && t.loadKit (f, notice).isEmpty() && amount() > 0.1f;
            auto root = juce::JSON::parse (f.loadFileAsString());
            for (auto* id : { "roomtype", "roomamount" }) root.getProperty ("params", {}).getDynamicObject()->removeProperty (id);
            f.replaceWithText (juce::JSON::toString (root));
            good = good && t.loadKit (f, notice).isEmpty() && amount() == 0.0f;
            t.loadFactoryKit();
            t.getStateInformation (st);
            auto xml = juce::AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize());
            for (int i = xml->getNumChildElements(); --i >= 0;) if (xml->getChildElement (i)->getStringAttribute ("id").startsWith ("room")) xml->removeChildElement (xml->getChildElement (i), true);
            juce::AudioProcessor::copyXmlToBinary (*xml, st);
            t.setStateInformation (st.getData(), (int) st.getSize());
            ok &= report ("sounds from before the room stay dry", good && amount() == 0.0f);
        }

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
    // テンポに合わせて叩く補助: 同じ時刻に MIDI で叩いたときと、1 サンプルも違わないこと
    {
        struct Head : juce::AudioPlayHead
        {
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo i;
                i.setBpm (bpm); i.setIsPlaying (playing); i.setPpqPosition (beat);
                return i;
            }
            double bpm = 100, beat = 0;
            bool playing = false;
        };
        auto run = [&] (bool repeat, Head* head, bool offline, const std::vector<int>& notes)
        {
            RN64Processor p;
            p.prepareToPlay (48000, 512);
            p.setNonRealtime (offline);
            p.setPlayHead (head);
            p.repeatPad = 5;
            p.repeatRate = 3;  // 8 分音符
            p.repeatOn = repeat;
            juce::AudioBuffer<float> all (2, 512 * 200), b (2, 512);
            if (head != nullptr) head->beat = 0.3;
            for (int k = 0; k < 200; ++k)
            {
                juce::MidiBuffer m;
                for (int at : notes) if (at / 512 == k) m.addEvent (juce::MidiMessage::noteOn (10, p.padNote (5), (juce::uint8) 108), at % 512);
                p.processBlock (b, m);
                if (head != nullptr && head->playing) head->beat += 512 * head->bpm / 60 / 48000;
                for (int c = 0; c < 2; ++c) all.copyFrom (c, k * 512, b, c, 0, 512);
            }
            p.setPlayHead (nullptr);
            return all;
        };
        auto identical = [] (const juce::AudioBuffer<float>& x, const juce::AudioBuffer<float>& y)
        {
            for (int c = 0; c < 2; ++c) for (int i = 0; i < x.getNumSamples(); ++i) if (x.getSample (c, i) != y.getSample (c, i)) return false;
            return x.getMagnitude (0, x.getNumSamples()) > 0.01f;
        };
        auto times = [] (double first, double step) { std::vector<int> t; for (double x = first; x < 512 * 200; x += step) t.push_back ((int) std::floor (x + 1e-6)); return t; };
        Head stopped, playing;
        playing.playing = true;
        ok &= report ("repeat: own tempo (120)", identical (run (true, nullptr, false, {}), run (false, nullptr, false, times (0, 12000))));
        ok &= report ("repeat: host tempo while stopped", identical (run (true, &stopped, false, {}), run (false, nullptr, false, times (0, 14400))));
        ok &= report ("repeat: locked to the song position", identical (run (true, &playing, false, {}), run (false, nullptr, false, times (0.2 * 28800, 14400))));
        ok &= report ("repeat: silent in offline renders", run (true, nullptr, true, {}).getMagnitude (0, 512 * 200) == 0.0f);

        // 1 拍ちょうどのループでも、毎回叩く。きりの悪いテンポでも、抜けや二度打ちがない
        RepeatClock loop, odd;
        int loops = 0, odds = 0;
        for (int k = 0; k < 10 * 48; ++k) loop.run (500, 24000, 1, 4 + (k % 48) / 48.0, [&] (int) { ++loops; });
        double beat = 0;
        for (int k = 0; k < 100000; ++k) { odd.run (64, 48000 * 60 / 133.7, 1.0 / 6, beat, [&] (int) { ++odds; }); beat += 64 * 133.7 / 60 / 48000; }
        ok &= report ("repeat: no missed or doubled hits", loops == 10 && odds == (int) std::ceil (beat * 6 - 1e-6));

        RN64Processor p;
        juce::MemoryBlock before, after;
        p.getStateInformation (before);
        p.repeatOn = true; p.repeatPad = 9; p.repeatRate = 5; p.repeatBpm = 87;
        p.getStateInformation (after);
        ok &= report ("repeat: not part of the saved state", before == after);
        { std::unique_ptr<juce::AudioProcessorEditor> window (p.createEditor()); p.repeatOn = true; }
        ok &= report ("repeat: stops with the window", ! p.repeatOn.load());
    }

    // 個別出力: 選んだパッドだけがその出口から出て、全部を足すと、1 本で出したときと同じになる
    {
        auto play = [&] (int channels, std::vector<std::pair<int, int>> outs, float resonance, float room, std::vector<int> hits)
        {
            RN64Processor p;
            p.apvts.getParameter ("coupling")->setValueNotifyingHost (resonance);
            p.apvts.getParameter ("roomamount")->setValueNotifyingHost (room);
            for (auto [pad, out] : outs) p.setPadOut (pad, out);
            p.prepareToPlay (48000, 512);
            juce::AudioBuffer<float> all (channels, 512 * 40), b (channels, 512);
            juce::MidiBuffer m;
            for (int pad : hits) m.addEvent (juce::MidiMessage::noteOn (10, p.padNote (pad), 0.9f), 77);
            for (int k = 0; k < 40; ++k)
            {
                p.processBlock (b, m);
                m.clear();
                for (int c = 0; c < channels; ++c) all.copyFrom (c, k * 512, b, c, 0, 512);
            }
            return all;
        };
        const std::vector<std::pair<int, int>> split { { kit::Snare, 1 }, { kit::Kick, 2 }, { kit::Ride, 8 } };
        const std::vector<int> three { kit::Kick, kit::Snare, kit::Ride, kit::LowTom };
        const int all = 2 + 2 * RN64Processor::kOuts, n = 512 * 40;
        const auto whole = play (all, {}, 0.5f, 0.5f, three), parts = play (all, split, 0.5f, 0.5f, three);
        float worst = 0, unused = 0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                float sum = 0;
                for (int o = c; o < all; o += 2) sum += parts.getSample (o, i);
                worst = juce::jmax (worst, std::abs (sum - whole.getSample (c, i)));
            }
        for (int c = 2; c < all; ++c) if (c / 2 != 1 && c / 2 != 2 && c / 2 != 8) unused = juce::jmax (unused, parts.getMagnitude (c, 0, n));
        std::printf ("  sum of the outputs vs one output: differs by %.1f dB\n", juce::Decibels::gainToDecibels (worst, -200.0f));
        ok &= report ("outputs add up to the same sound", worst < 1e-4f && unused == 0 && parts.getMagnitude (2, 0, n) > 0.01f && parts.getMagnitude (4, 0, n) > 0.01f && parts.getMagnitude (16, 0, n) > 0.001f);

        // キックだけを叩く。スネアの出口には、共鳴の分だけが出る。部屋の響きは Main に残る
        const auto shaken = play (all, split, 0.5f, 0, { kit::Kick }), alone = play (all, split, 0, 0, { kit::Kick }), room = play (all, split, 0, 1, { kit::Kick });
        ok &= report ("an output carries its own resonance", shaken.getMagnitude (2, 0, n) > 1e-4f && alone.getMagnitude (2, 0, n) == 0 && alone.getMagnitude (0, 0, n) == 0);
        ok &= report ("the room stays on Main", room.getMagnitude (0, 0, n) > 0.01f);

        // 出口が 1 つしかないとき (スタンドアロンなど) は、何も消えず、選ぶ前と同じ音
        const auto stereo = play (2, split, 0.5f, 0.5f, three);
        bool unchanged = true;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) unchanged &= stereo.getSample (c, i) == whole.getSample (c, i);
        RN64Processor p;
        auto layout = p.getBusesLayout();
        for (int i = 1; i < layout.outputBuses.size(); ++i) layout.outputBuses.getReference (i) = juce::AudioChannelSet::disabled();
        ok &= report ("nothing is lost without the outputs", unchanged && p.setBusesLayout (layout) && p.getTotalNumOutputChannels() == 2);

        RN64Processor q, r;
        juce::MemoryBlock st;
        juce::String note;
        const auto f = juce::File::createTempFile (".rn64kit");
        p.setPadOut (5, 3);
        p.setPadOut (60, 8);
        p.getStateInformation (st);
        q.setStateInformation (st.getData(), (int) st.getSize());
        const bool kept = p.saveKit (f).isEmpty() && r.loadKit (f, note).isEmpty() && r.padOut (5) == 3 && r.padOut (60) == 8 && r.padOut (0) == 0;
        f.deleteFile();
        r.loadFactoryKit();
        ok &= report ("outputs are kept in kits and projects", kept && q.padOut (5) == 3 && q.padOut (60) == 8 && r.padOut (5) == 0);
    }

    // 揺らぎ: 0 % では毎回同じ、上げると 1 打ごとに違う。キットに残り、値のない古い状態では 0 %
    {
        auto two = [] (float human)
        {
            RN64Processor p;
            for (auto* id : { "coupling", "roomamount" }) p.apvts.getParameter (id)->setValueNotifyingHost (0);
            p.apvts.getParameter ("human")->setValueNotifyingHost (human);
            p.prepareToPlay (48000, 512);
            float level[2] {};
            for (auto& l : level)
            {
                juce::AudioBuffer<float> b (2, 512);
                juce::MidiBuffer m;
                m.addEvent (juce::MidiMessage::allSoundOff (10), 0);
                m.addEvent (juce::MidiMessage::noteOn (10, p.padNote (kit::ClosedHat), 0.8f), 0);
                for (int k = 0; k < 12; ++k) { p.processBlock (b, m); m.clear(); l += b.getRMSLevel (0, 0, 512); }
            }
            return std::abs (level[0] / level[1] - 1);
        };
        ok &= report ("Human makes each hit different", two (0) < 1e-4f && two (1) > 1e-3f);
        RN64Processor p, q;
        auto amount = [] (RN64Processor& x) { return x.apvts.getRawParameterValue ("human")->load(); };
        bool good = amount (p) == 0.0f;
        p.apvts.getParameter ("human")->setValueNotifyingHost (0.5f);
        juce::MemoryBlock st;
        juce::String notice;
        p.getStateInformation (st);
        const auto f = juce::File::createTempFile (".rn64kit");
        good = good && p.saveKit (f).isEmpty() && q.loadKit (f, notice).isEmpty() && std::abs (amount (q) - 0.5f) < 1e-3f;
        f.deleteFile();
        auto xml = juce::AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize());
        for (int i = xml->getNumChildElements(); --i >= 0;) if (xml->getChildElement (i)->getStringAttribute ("id") == "human") xml->removeChildElement (xml->getChildElement (i), true);
        juce::AudioProcessor::copyXmlToBinary (*xml, st);
        q.setStateInformation (st.getData(), (int) st.getSize());
        ok &= report ("Human is kept, and off in old projects", good && amount (q) == 0.0f);
    }

    // 内蔵のキット: 定義どおりの値と名前になり、面 B〜D は変わらず、元に戻せる。強く重ねて叩いても、音が大きすぎない
    {
        bool values = true, others = true, back = true, sound = true;
        for (int i = 0; i < (int) rn64::extraKits().size(); ++i)
        {
            const auto& k = rn64::extraKits()[(size_t) i];
            RN64Processor p;
            p.loadFactoryPad (2, kit::Ride);
            p.apvts.getParameter (padParamId (40, "mute"))->setValueNotifyingHost (1);
            p.loadExtraKit (i);
            auto is = [&] (const juce::String& id, float want) { const float v = p.apvts.getRawParameterValue (id)->load(); const bool fits = std::abs (v - want) < 1e-3f * (1 + std::abs (want)); if (! fits) std::printf ("  %s %s: %g, wanted %g\n", k.name, id.toRawUTF8(), v, want); return fits; };
            values &= p.kitName() == k.name && is ("coupling", k.coupling) && is ("react", k.react) && is ("link", k.link) && is ("roomtype", (float) k.roomType) && is ("roomamount", k.roomAmount)
                   && is ("gatetype", (float) k.gateType) && is ("gatetime", k.gateTime) && is ("human", k.human) && is ("output", 0.8f);
            for (int q = 0; q < RN64Processor::kPads; ++q)
            {
                const auto& want = q < rn64::kBank ? k.bankA[(size_t) q] : rn64::factoryKit()[(size_t) q];
                bool match = p.padName (q) == want.name && p.padNote (q) == rn64::factoryKit()[(size_t) q].note && p.padChoke (q) == rn64::factoryKit()[(size_t) q].choke && is (padParamId (q, "mute"), 0);
                for (auto& d : padParamDefs()) match &= is (padParamId (q, d.id), want.p.*d.field);
                (q < rn64::kBank ? values : others) &= match;
            }
            p.prepareToPlay (48000, 512);
            float top = 0;
            juce::AudioBuffer<float> audio (2, 512);
            for (int n = 0; n < 300; ++n)
            {
                juce::MidiBuffer m;
                if (n % 25 == 0) for (int pad : { (int) kit::Kick, (int) kit::Snare, (int) kit::Crash, n % 50 ? (int) kit::FloorTom : (int) kit::Ride }) m.addEvent (juce::MidiMessage::noteOn (10, p.padNote (pad), 0.9f), 0);
                p.processBlock (audio, m);
                top = juce::jmax (top, audio.getMagnitude (0, 512));
            }
            std::printf ("  %s: loudest %.1f dB\n", k.name, juce::Decibels::gainToDecibels (top));
            sound &= std::isfinite (top) && top > 0.1f && top < 2.0f;
            p.undoLoad();
            back &= p.padName (2) == "Ride" && p.kitName() == "Factory Kit" && p.apvts.getRawParameterValue (padParamId (40, "mute"))->load() > 0.5f && std::abs (p.apvts.getRawParameterValue ("p01_tune")->load() - 52) < 0.1f;
        }
        ok &= report ("built-in kits load as designed", values);
        ok &= report ("built-in kits share banks B to D", others);
        ok &= report ("a built-in kit can be undone", back);
        ok &= report ("built-in kits have a sane level", sound);
    }

    // 何度も鳴る音: 読み込めて、鳴って、割れない
    {
        bool fine = true;
        for (auto& from : rn64::extraPads())
        {
            RN64Processor p;
            p.loadPreset (3, from);
            fine &= p.padName (3) == from.name;
            for (auto& d : padParamDefs()) fine &= std::abs (p.apvts.getRawParameterValue (padParamId (3, d.id))->load() - from.p.*d.field) < 2e-3f * (1 + std::abs (from.p.*d.field));
            p.setRateAndBufferSizeDetails (48000, 512);
            p.prepareToPlay (48000, 512);
            juce::AudioBuffer<float> buf (juce::jmax (2, p.getTotalNumOutputChannels()), 512);
            float top = 0;
            for (int i = 0; i < 40; ++i)
            {
                juce::MidiBuffer m;
                if (i == 0) m.addEvent (juce::MidiMessage::noteOn (1, 39, (juce::uint8) 127), 0);
                buf.clear();
                p.processBlock (buf, m);
                top = juce::jmax (top, buf.getMagnitude (0, 0, 512), buf.getMagnitude (1, 0, 512));
            }
            std::printf ("%s peak %.1f dB\n", from.name, juce::Decibels::gainToDecibels (top));
            fine &= top > 0.03f && top < 1.0f;
        }
        ok &= report ("claps and flams load and sound", fine);

        // Hits・Spread・Air のない古い状態は、1 回・雑音なしと読む
        RN64Processor old, target;
        juce::MemoryBlock state;
        old.getStateInformation (state);
        auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
        int removed = 0;
        for (int i = xml->getNumChildElements(); --i >= 0;)
        {
            const auto id = xml->getChildElement (i)->getStringAttribute ("id");
            if (id.endsWith ("_hits") || id.endsWith ("_spread") || id.endsWith ("_air")) { xml->removeChildElement (xml->getChildElement (i), true); ++removed; }
        }
        juce::AudioProcessor::copyXmlToBinary (*xml, state);
        target.loadPreset (3, rn64::extraPads()[0]);
        target.setStateInformation (state.getData(), (int) state.getSize());
        auto now = [&target] (const char* id) { return target.apvts.getRawParameterValue (padParamId (3, id))->load(); };
        ok &= report ("states from before Hits are single hits", removed == 3 * RN64Processor::kPads && now ("hits") == 1.0f && now ("air") == 0.0f);
    }

    // パッドのコピーと入れ替え
    {
        RN64Processor p;
        auto sounds = [&p] (int pad, const rn64::PadPreset& want)
        {
            bool match = p.padName (pad) == want.name && p.padChoke (pad) == want.choke;
            for (auto& d : padParamDefs()) match &= std::abs (p.apvts.getRawParameterValue (padParamId (pad, d.id))->load() - want.p.*d.field) < 1e-3f * (1 + std::abs (want.p.*d.field));
            return match;
        };
        const auto& f = rn64::factoryKit();
        const int hat = kit::OpenHat, far = 40;  // 別の面へ
        auto* mute = p.apvts.getParameter (padParamId (hat, "mute"));
        mute->setValueNotifyingHost (1);
        p.setPadOut (hat, 4);
        p.pastePad (far);  // 写す前は、何もしない
        bool good = p.copiedPad() == -1 && sounds (far, f[(size_t) far]);
        p.copyPad (hat);
        p.loadFactoryPad (hat, kit::Kick);  // 写したあとで元を変えても、写した時点の音が入る
        p.pastePad (far);
        good &= sounds (far, f[(size_t) hat]) && p.padNote (far) == f[(size_t) far].note && p.padOut (far) == 4 && p.apvts.getRawParameterValue (padParamId (far, "mute"))->load() == 0.0f;
        p.undoLoad();
        good &= sounds (far, f[(size_t) far]) && p.padOut (far) == 0;
        ok &= report ("a pad can be copied to another bank", good);

        p.loadFactoryPad (hat, hat);
        p.swapPads (hat, far);
        const bool moved = sounds (far, f[(size_t) hat]) && sounds (hat, f[(size_t) far]) && p.padNote (hat) == f[(size_t) hat].note && p.padNote (far) == f[(size_t) far].note
                        && p.padOut (far) == 4 && p.padOut (hat) == 0 && mute->getValue() < 0.5f && p.apvts.getRawParameterValue (padParamId (far, "mute"))->load() > 0.5f;
        p.swapPads (hat, far);
        p.swapPads (hat, hat);
        ok &= report ("two pads can be swapped and swapped back", moved && sounds (hat, f[(size_t) hat]) && sounds (far, f[(size_t) far]) && p.padOut (hat) == 4 && p.padOut (far) == 0 && mute->getValue() > 0.5f);
    }

    // ハイハットのペダル: CC4 で閉じると余韻が縮む。演奏の操作なので、保存しない
    {
        auto tail = [&] (int cc, int pad)
        {
            RN64Processor p;
            for (auto* id : { "coupling", "roomamount" }) p.apvts.getParameter (id)->setValueNotifyingHost (0);  // ペダルの効きだけを見る
            p.prepareToPlay (48000, 512);
            juce::AudioBuffer<float> b (2, 512);
            juce::MidiBuffer m;
            m.addEvent (juce::MidiMessage::controllerEvent (10, 4, cc), 0);
            m.addEvent (juce::MidiMessage::noteOn (10, p.padNote (pad), 0.9f), 0);
            double late = 0;
            for (int k = 0; k < 40; ++k) { p.processBlock (b, m); m.clear(); if (k > 15) late += b.getRMSLevel (0, 0, 512); }
            return late;
        };
        for (int pad : { (int) kit::OpenHat, (int) kit::Ride }) std::printf ("  late level at CC4 0/64/127: %.4f %.4f %.4f\n", tail (0, pad), tail (64, pad), tail (127, pad));
        ok &= report ("CC4 closes the hat, and only the hat", tail (127, kit::OpenHat) < 0.3 * tail (64, kit::OpenHat) && tail (64, kit::OpenHat) < 0.8 * tail (0, kit::OpenHat) && tail (127, kit::Ride) == tail (0, kit::Ride));
        RN64Processor p;
        juce::MemoryBlock before, after;
        p.getStateInformation (before);
        p.hatPedal = 0.7f;
        p.getStateInformation (after);
        ok &= report ("the pedal position is not saved", before == after);
    }

    // 言語の設定は、試験用のファイルに書いて読み戻す (使っている人の設定には触らない)
    const auto settings = juce::File::createTempFile (".json");
    AppSettings::fileOverride() = settings;
    Lang::set (Lang::Id::ja);
    bool language = AppSettings::getString ("language") == "ja";
    Lang::set (Lang::Id::en);
    ok &= report ("the language is remembered", language && AppSettings::getString ("language") == "en");

    std::unique_ptr<juce::AudioProcessorEditor> ed (a.createEditor());
    ok &= report ("editor opens", ed != nullptr && ed->getWidth() > 0);

    // 説明文: 触れる物すべてに、日英の両方があること。切り替えは、画面のタイマーで届く
    juce::TooltipWindow* window = nullptr;
    auto tips = [&]
    {
        for (int i = 0; i < 12; ++i) { juce::Thread::sleep (25); juce::Timer::callPendingTimersSynchronously(); }  // 1 回では、タイマーの知らせが間に合わないことがある
        std::vector<std::pair<juce::Component*, juce::String>> found;
        std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
        {
            for (auto* child : c.getChildren())
            {
                if (auto* w = dynamic_cast<juce::TooltipWindow*> (child)) { window = w; continue; }
                if (auto* t = dynamic_cast<juce::TooltipClient*> (child)) found.emplace_back (child, t->getTooltip());
                walk (*child);
            }
        };
        walk (*ed);
        return found;
    };
    auto japanese = [] (const juce::String& s) { for (auto p = s.getCharPointer(); ! p.isEmpty(); ++p) if (*p >= 0x3000) return true; return false; };
    const auto en = tips();
    Lang::set (Lang::Id::ja);
    const auto ja = tips();
    bool complete = window != nullptr && en.size() == ja.size() && en.size() > 200;
    juce::StringArray different;
    for (size_t i = 0; complete && i < en.size(); ++i)
    {
        const bool switcher = en[i].second.startsWith ("Language");  // 切り替えの説明だけは、いつも両方で書く
        const bool good = en[i].second.containsChar ('\n') && ja[i].second.containsChar ('\n') && japanese (ja[i].second) && (switcher || ! japanese (en[i].second));
        if (! good) std::printf ("  no description: %s | %s\n", typeid (*en[i].first).name(), en[i].second.toRawUTF8());
        complete &= good;
        different.addIfNotAlreadyThere (en[i].second);
    }
    std::printf ("  %d places, %d descriptions\n", (int) en.size(), different.size());
    ok &= report ("everything is described in both languages", complete);
    // About: ボタンで開き、Esc で閉じる
    juce::Component* aboutBox = nullptr;
    {
        juce::TextButton* button = nullptr;
        std::set<juce::Component*> before;
        for (auto* c : ed->getChildren())
        {
            if (c->isVisible()) before.insert (c);
            if (auto* t = dynamic_cast<juce::TextButton*> (c); t != nullptr && t->getButtonText() == "About") button = t;
        }
        if (button != nullptr) button->onClick();
        for (auto* c : ed->getChildren()) if (c->isVisible() && before.count (c) == 0) aboutBox = c;
        const bool opened = aboutBox != nullptr && aboutBox->getBounds() == ed->getLocalBounds();
        ed->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
        ok &= report ("About opens, and Esc closes it", opened && ! aboutBox->isVisible());
    }
    if (argc > 1)
    {
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::noteOn (10, 36, 1.0f), 0);
        a.processBlock (buf, m);
        for (int i = 0; i < 4; ++i) a.processBlock (buf, none);
        juce::Thread::sleep (60);  // 画面のタイマー (40 Hz) が回る時刻まで待つ
        juce::Timer::callPendingTimersSynchronously();
        auto file = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getChildFile ("editor.png");
        auto snap = [&] (const juce::File& f) { f.deleteFile(); juce::FileOutputStream out (f); juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds()), out); };
        snap (file);
        ed->keyPressed (juce::KeyPress (juce::KeyPress::rightKey));
        ed->keyPressed (juce::KeyPress (juce::KeyPress::rightKey));
        snap (file.getSiblingFile ("editor_bank_c.png"));
        ed->keyPressed (juce::KeyPress (juce::KeyPress::rightKey));
        ed->keyPressed (juce::KeyPress ('S'));
        snap (file.getSiblingFile ("editor_bank_d.png"));
        // 説明文の見た目: 長いもの・端にあるものを、両方の言語で
        for (auto id : { Lang::Id::ja, Lang::Id::en })
        {
            Lang::set (id);
            int n = 0;
            for (auto& [c, tip] : tips())
            {
                if (! c->isVisible() || ! (tip.startsWith ("Material") || tip.startsWith ("React") || tip.startsWith ("D06") || tip.startsWith ("Choke") || tip.startsWith ("Gate Type") || tip.startsWith ("Repeat\n") || tip.startsWith ("Hat Pedal") || tip.startsWith ("Out\n") || tip.startsWith ("Human")) || dynamic_cast<juce::Label*> (c) != nullptr) continue;
                window->displayTip (ed->localPointToGlobal (ed->getLocalArea (c, c->getLocalBounds()).getCentre()), tip);
                snap (file.getSiblingFile (juce::String ("tip_") + (id == Lang::Id::ja ? "ja" : "en") + juce::String (++n) + ".png"));
            }
            window->hideTip();
            aboutBox->setVisible (true);
            snap (file.getSiblingFile (juce::String ("about_") + (id == Lang::Id::ja ? "ja" : "en") + ".png"));
            aboutBox->setVisible (false);
        }
    }
    settings.deleteFile();
    std::printf ("%s\n", ok ? "all ok" : "FAILED");
    return ok ? 0 : 1;
}
