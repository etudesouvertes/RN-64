// processBlock が、DAW の音のスレッドで安心して動くかどうかの検査（RN64RealtimeTest）。
// 1. processBlock の中でメモリを確保・解放しないこと（AD-6・DF-8 と同じ）。
//    確保と解放は、ほかのスレッドのロックを待ったり時間が読めなかったりするので、まれな音切れのもとになる。
//    DAW と同じように、音はメッセージスレッドとは別のスレッドで鳴らし、そのあいだメッセージスレッドも動かす。
// 2. --load を付けると、代わりに負荷を測る。バッファーの大きさごとに、1 ブロックの計算にかかった時間を、使える時間と比べる。
// 使い方: RN64RealtimeTest [--load] [作業フォルダー]（省略すると一時フォルダー）。全部通れば終了コード 0（--load は測るだけ）
#include "AllocationWatch.h"
#include "AppSettings.h"
#include "Lang.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include <chrono>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <numeric>
#include <thread>

namespace
{
using Midi = juce::MidiMessage;

struct Head final : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (133.0);
        p.setPpqPosition (ppq);
        p.setIsPlaying (true);
        return p;
    }
    double ppq = 0.0;
};

void set (RN64Processor& p, const juce::String& id, float value)
{
    auto* rp = p.apvts.getParameter (id);
    if (rp == nullptr)
    {
        std::cout << "NG  unknown parameter: " << id << "\n";
        std::exit (2);
    }
    rp->setValueNotifyingHost (rp->convertTo0to1 (value));
}

void mainOnly (RN64Processor& p)
{
    auto l = p.getBusesLayout();
    for (int i = 1; i < l.outputBuses.size(); ++i) l.outputBuses.getReference (i) = juce::AudioChannelSet::disabled();
    if (! p.setBusesLayout (l)) { std::cout << "NG  could not turn the extra outputs off\n"; std::exit (2); }
}

// でたらめな強さで叩く。ハイハットのペダルも動かす
void play (RN64Processor& p, int b, juce::MidiBuffer& midi, juce::Random& rng)
{
    for (int i = 0; i < 3; ++i)
        if (rng.nextInt (4) == 0)
            midi.addEvent (Midi::noteOn (10, p.padNote (rng.nextInt (RN64Processor::kPads)), (juce::uint8) (1 + rng.nextInt (127))), rng.nextInt (32));
    if (b % 6 == 4) midi.addEvent (Midi::noteOff (10, 36 + rng.nextInt (64)), rng.nextInt (32));
    if (b % 4 == 0) midi.addEvent (Midi::controllerEvent (10, 4, rng.nextInt (128)), rng.nextInt (32));
}

//==============================================================================
struct Case
{
    juce::String name;
    std::function<void (RN64Processor&)> setup = [] (auto&) {};
    std::function<void (RN64Processor&, int block, juce::MidiBuffer&, juce::Random&)> each {};  // ブロックごと（音のスレッド。数える範囲の外）
    std::function<void (RN64Processor&, int round)> onMessageThread {};                         // 鳴らしている間、くり返し
    double seconds = 2.0, sampleRate = 48000.0;
    int block = 256, prepared = 0;  // prepared: prepareToPlay で伝える大きさ（0 なら block と同じ）
    bool playing = false, editor = false, bypass = false;
};

bool run (const Case& c)
{
    const auto owned = std::make_unique<RN64Processor>();
    auto& p = *owned;
    Head head;
    if (c.playing) p.setPlayHead (&head);
    c.setup (p);
    const int announced = c.prepared > 0 ? c.prepared : c.block;
    p.setRateAndBufferSizeDetails (c.sampleRate, announced);
    p.prepareToPlay (c.sampleRate, announced);
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    if (c.editor) editor.reset (p.createEditorAndMakeActive());
    AllocationWatch::pumpMessages();

    AllocationWatch::Record record;
    float peak = 0.0f;
    std::atomic<bool> done { false };
    std::thread audio ([&]
    {
        juce::Random rng (1);
        juce::AudioBuffer<float> buffer (p.getTotalNumOutputChannels(), c.block);
        const int blocks = (int) (c.seconds * c.sampleRate / c.block);
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            midi.ensureSize (2048);  // JUCE の VST3 と同じ大きさを先に取っておく
            c.each (p, b, midi, rng);
            {
                const AllocationWatch::Scope watch (record);
                if (c.bypass && b % 40 >= 20) p.processBlockBypassed (buffer, midi);
                else                          p.processBlock (buffer, midi);
            }
            peak = juce::jmax (peak, buffer.getMagnitude (0, c.block));
            head.ppq += c.block / c.sampleRate * 133.0 / 60.0;
            if (b % 8 == 0) std::this_thread::yield();
        }
        done = true;
    });
    for (int round = 0; ! done; ++round)
    {
        if (c.onMessageThread) c.onMessageThread (p, round);
        AllocationWatch::pumpMessages();
        juce::Thread::sleep (1);
    }
    audio.join();
    AllocationWatch::pumpMessages();
    if (editor != nullptr) p.editorBeingDeleted (editor.get());
    editor.reset();
    p.setPlayHead (nullptr);

    // 音が出ていなければ、確かめたことにならない
    const bool sounded = peak > 1.0e-3f && std::isfinite (peak), clean = record.allocations == 0 && record.frees == 0;
    std::cout << (clean && sounded ? "OK  " : "NG  ") << c.name << ": " << record.allocations << " allocations, " << record.frees << " frees"
              << (sounded ? "" : "  (no sound)") << "\n";
    for (const auto& line : AllocationWatch::describe (record)) std::cout << "      " << line << "\n";
    return clean && sounded;
}

// 数える仕組みそのものの検査: malloc・new・JUCE の配列を見つけ、スコープの外とほかのスレッドは数えない
bool watchWorks()
{
    auto count = [] (const std::function<void()>& work)
    {
        AllocationWatch::Record r;
        {
            const AllocationWatch::Scope watch (r);
            work();
        }
        return std::pair { r.allocations, r.frees };
    };
    void* volatile p = nullptr;
    const bool heap = count ([&] { p = std::malloc (100); std::free (p); }) == std::pair { 1, 1 };
    const bool object = count ([&] { p = ::operator new (100); ::operator delete (p); }) == std::pair { 1, 1 };
    const bool buffer = count ([&] { juce::AudioBuffer<float> b (2, 512); p = b.getWritePointer (0); }).first >= 1;
    const bool nothing = count ([] {}) == std::pair { 0, 0 };
    bool otherThread = false;
    {
        std::atomic<int> step { 0 };
        std::thread other ([&] { while (step == 0) std::this_thread::yield(); void* volatile q = std::malloc (100); std::free (q); step = 2; });
        otherThread = count ([&] { step = 1; while (step != 2) std::this_thread::yield(); }) == std::pair { 0, 0 };
        other.join();
    }
    const bool ok = heap && object && buffer && nothing && otherThread;
    std::cout << (ok ? "OK  " : "NG  ") << "the watch itself: malloc " << heap << ", new " << object << ", AudioBuffer " << buffer
              << ", nothing " << nothing << ", other thread " << otherThread << "\n";
    return ok;
}

bool allocationTest()
{
    std::vector<Case> cases;
    auto add = [&cases] (Case c) { if (! c.each) c.each = play; cases.push_back (std::move (c)); };
    for (const double sr : { 44100.0, 96000.0 })
        for (const int block : { 32, 512 })
            add ({ .name = juce::String (sr, 0) + " Hz, block " + juce::String (block), .sampleRate = sr, .block = block });
    add ({ .name = "main output only", .setup = mainOnly });
    add ({ .name = "pads on separate outputs", .setup = [] (auto& p) { for (int i = 0; i < RN64Processor::kPads; ++i) p.setPadOut (i, i % 9); } });
    add ({ .name = "blocks larger than announced", .block = 2048, .prepared = 256 });
    // DAW のオートメーション: 毎ブロック、つまみをでたらめに動かす（音量は残す）
    add ({ .name = "every parameter automated", .each = [] (auto& p, int b, auto& midi, auto& rng)
           {
               const auto& all = p.getParameters();
               for (int i = 0; i < 16; ++i)
                   if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (all[rng.nextInt (all.size())]); rp->getParameterID() != "output")
                       rp->setValueNotifyingHost (rng.nextFloat());
               play (p, b, midi, rng);
           }, .seconds = 8.0, .playing = true });
    add ({ .name = "every room and gate type", .setup = [] (auto& p) { set (p, "roomamount", 1); }, .each = [] (auto& p, int b, auto& midi, auto& rng)
           {
               for (auto* id : { "roomtype", "gatetype" })
                   if (b % 20 == 0) { auto* rp = p.apvts.getParameter (id); rp->setValueNotifyingHost (rp->convertTo0to1 ((float) (b / 20 % rp->getNumSteps()))); }
               if (b % 50 == 0) set (p, "gatetime", 0.05f + 0.3f * rng.nextFloat());
               play (p, b, midi, rng);
           }, .seconds = 6.0 });
    add ({ .name = "all 64 pads at once, Human 100 %", .setup = [] (auto& p) { set (p, "human", 1); }, .each = [] (auto& p, int b, auto& midi, auto&)
           { if (b % 20 == 0) for (int i = 0; i < RN64Processor::kPads; ++i) midi.addEvent (Midi::noteOn (10, p.padNote (i), (juce::uint8) 120), 0); } });
    add ({ .name = "CC 120 / 121 / 123", .each = [] (auto& p, int b, auto& midi, auto& rng)
           {
               play (p, b, midi, rng);
               if (b % 20 == 15) midi.addEvent (Midi::controllerEvent (10, b / 20 % 3 == 0 ? 120 : b / 20 % 3 == 1 ? 121 : 123, 0), 40);
           } });
    add ({ .name = "DAW bypass on / off", .bypass = true });
    add ({ .name = "host stops processing (reset)", .each = [] (auto& p, int b, auto& midi, auto& rng) { if (b % 40 == 0) p.reset(); play (p, b, midi, rng); } });
    for (const bool song : { false, true })
        add ({ .name = juce::String ("Repeat, ") + (song ? "song playing" : "song stopped"), .setup = [] (auto& p) { p.repeatOn = true; p.repeatRate = 6; }, .playing = song });
    add ({ .name = "editor open", .editor = true });
    add ({ .name = "pads hit on the screen", .onMessageThread = [] (auto& p, int round) { p.strikeFromUI (round % RN64Processor::kPads, 0.8f); }, .editor = true });
    add ({ .name = "kits, pads and projects loaded while playing", .onMessageThread = [] (auto& p, int round)
           {
               if (round % 12 == 0) p.loadExtraKit (round / 12 % 4);
               if (round % 12 == 3) { p.copyPad (round % 64); p.pastePad ((round + 7) % 64); p.swapPads (1, round % 64); }
               if (round % 12 == 6) p.undoLoad();
               if (round % 12 == 9) { juce::MemoryBlock m; p.getStateInformation (m); p.setStateInformation (m.getData(), (int) m.getSize()); }
           }, .seconds = 6.0 });
    add ({ .name = "SysEx", .each = [] (auto& p, int b, auto& midi, auto& rng)
           {
               static const juce::uint8 data[24] { 0x43 };
               if (b % 10 == 0) midi.addEvent (Midi::createSysExMessage (data, (int) sizeof data), 0);
               play (p, b, midi, rng);
           } });
    bool ok = true;
    for (const auto& c : cases) ok &= run (c);
    return ok;
}

//==============================================================================
// 負荷。同じ演奏を何度かくり返し、ブロックごとに一番速かった回を取る（ほかの仕事に割り込まれた時間を除き、計算そのものの時間を見るため）
struct Load
{
    const char* name;
    std::function<void (RN64Processor&)> setup;
    std::function<void (RN64Processor&, int at, int block, double fs, juce::MidiBuffer&)> each;  // at: 始めからのサンプル数
};

void note (RN64Processor& p, int pad, int when, int at, int block, juce::MidiBuffer& midi)
{
    if (when >= at && when < at + block) midi.addEvent (Midi::noteOn (10, p.padNote (pad), (juce::uint8) 115), when - at);
}

void loadTest()
{
    juce::Process::setPriority (juce::Process::HighPriority);
    const auto beat = [] (RN64Processor& p, int at, int block, double fs, juce::MidiBuffer& midi)
    {
        for (int i = 0; i < 64; ++i)
        {
            const int when = (int) (i * 0.11 * fs);
            note (p, rn64::kit::ClosedHat, when, at, block, midi);
            if (i % 8 == 0) note (p, rn64::kit::Kick, when, at, block, midi);
            if (i % 8 == 4) note (p, rn64::kit::Snare, when, at, block, midi);
            if (i % 16 == 0) note (p, rn64::kit::Crash, when, at, block, midi);
        }
    };
    const auto everyPad = [] (double apart, bool together) { return [apart, together] (RN64Processor& p, int at, int block, double fs, juce::MidiBuffer& midi)
    {
        for (int round = 0; round < 8; ++round)
            for (int i = 0; i < RN64Processor::kPads; ++i)
                note (p, i, (int) ((round * apart + (together ? 0.0 : i * apart / 64)) * fs), at, block, midi);
    }; };
    const std::vector<Load> loads {
        { "silent", [] (auto&) {}, [] (auto&, int, int, double, auto&) {} },
        { "drum beat", [] (auto&) {}, beat },
        { "64 pads, one after another", [] (auto&) {}, everyPad (0.5, false) },
        { "64 pads at the same instant", [] (auto&) {}, everyPad (0.5, true) },
        { "the same, Resonance/Link/React max", [] (auto& p) { for (auto* id : { "coupling", "link", "react", "roomamount" }) set (p, id, 1); }, everyPad (0.5, true) },
        { "beat, a kit loaded every 0.25 s", [] (auto&) {}, [beat] (RN64Processor& p, int at, int block, double fs, juce::MidiBuffer& midi)
          {
              const int every = (int) (0.25 * fs);
              if (at / every != (at - block) / every) p.loadExtraKit (at / every % 4);  // 測る範囲の外。効くのは次の processBlock
              beat (p, at, block, fs, midi);
          } },
    };
    std::cout << "load: time to compute one block / time available (100 % = dropout). late = blocks over 100 %, over 50 %\n";
    std::cout << juce::String ("case").paddedRight (' ', 38) << "  rate  block  average   99.9%    worst   late  >50%   first\n";
    for (const double fs : { 48000.0, 96000.0 })
        for (const auto& l : loads)
            for (const int block : { 32, 128, 512 })
            {
                const int blocks = (int) (1.0 * fs / block);
                std::vector<double> best ((size_t) blocks, 1e9);
                for (int pass = 0; pass < 3; ++pass)
                {
                    const auto p = std::make_unique<RN64Processor>();
                    mainOnly (*p);
                    l.setup (*p);
                    p->setRateAndBufferSizeDetails (fs, block);
                    p->prepareToPlay (fs, block);
                    juce::AudioBuffer<float> buffer (2, block);
                    juce::MidiBuffer midi;
                    for (int b = 0; b < blocks; ++b)
                    {
                        midi.clear();
                        l.each (*p, b * block, block, fs, midi);
                        const auto t0 = std::chrono::steady_clock::now();
                        p->processBlock (buffer, midi);
                        best[(size_t) b] = std::min (best[(size_t) b], std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * fs / block * 100);
                    }
                }
                const double first = best[0];  // 始めのブロックは、メモリを初めて読むぶん重い。ほかとは分けて見る
                best.erase (best.begin());
                const double average = std::accumulate (best.begin(), best.end(), 0.0) / (double) best.size();
                const auto over = [&] (double limit) { return (int) std::count_if (best.begin(), best.end(), [limit] (double x) { return x > limit; }); };
                const int late = over (100), half = over (50);
                std::sort (best.begin(), best.end());
                char s[200];
                std::snprintf (s, sizeof s, "%-38s  %4.0fk  %5d  %6.1f%%  %6.1f%%  %6.1f%%  %5d %5d  %5.0f%%\n", l.name, fs / 1000, block, average,
                               best[(size_t) ((double) (best.size() - 1) * 0.999)], best.back(), late, half, first);
                std::cout << s;
            }
}
}

int main (int argc, char** argv)
{
    std::cout << std::unitbuf;
    juce::ScopedJuceInitialiser_GUI juceInit;
    Lang::set (Lang::Id::en, false);
    const bool load = argc > 1 && juce::String (argv[1]) == "--load";
    const int at = load ? 2 : 1;
    const auto work = argc > at ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[at])
                                : juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("RN64RealtimeTest");
    work.createDirectory();
    AppSettings::fileOverride() = work.getChildFile ("settings.json");
    if (load)
    {
        loadTest();
        return 0;
    }
    if (! AllocationWatch::install())
    {
        std::cout << "NG  could not watch memory allocation\n";
        return 1;
    }
    bool ok = watchWorks();
    ok = ok && allocationTest();
    std::cout << "\n" << (ok ? "All passed" : "FAILED") << "\n";
    return ok ? 0 : 1;
}
