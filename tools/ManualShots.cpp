// マニュアルの図 (images/*.png) と、一覧 (params.tsv・pads.tsv) を、本物の画面と音源から作る。
//   RN64ManualShots <出力先: docs/manual>
//   RN64ManualShots <出力先> --check   画面の確認用: 日本語と英語で、全体・説明文・About を撮る (マニュアルには使わない)
#include "PluginEditor.h"
#include "AppSettings.h"
#include <iostream>

namespace
{
constexpr float kScale = 1.5f;

struct Shots
{
    explicit Shots (juce::File docs) : images (docs.getChildFile ("images"))
    {
        images.createDirectory();
        p.setRateAndBufferSizeDetails (48000, 512);
        p.prepareToPlay (48000, 512);
        ed.reset (p.createEditor());
    }
    // notes を順に叩き、最後の一打から少し進めたところで止める (パッドが光っている)
    void play (std::initializer_list<int> notes)
    {
        juce::AudioBuffer<float> buf (juce::jmax (2, p.getTotalNumOutputChannels()), 512);
        for (int n : notes)
            for (int i = 0; i < 4; ++i)
            {
                juce::MidiBuffer m;
                if (i == 0) m.addEvent (juce::MidiMessage::noteOn (10, n, 0.9f), 0);
                buf.clear();
                p.processBlock (buf, m);
            }
        settle();
    }
    void settle() { for (int i = 0; i < 8; ++i) { juce::Thread::sleep (25); juce::Timer::callPendingTimersSynchronously(); } }
    juce::Image take (juce::Rectangle<int> area = {}) { return ed->createComponentSnapshot (area.isEmpty() ? ed->getLocalBounds() : area, true, kScale); }
    void write (const char* name, const juce::Image& img)
    {
        const auto file = images.getChildFile (juce::String (name) + ".png");
        file.deleteFile();
        auto os = file.createOutputStream();
        ok &= os != nullptr && juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << file.getFileName() << "\n";
    }
    juce::File images;
    RN64Processor p;
    std::unique_ptr<juce::AudioProcessorEditor> ed;
    bool ok = true;
};

// 図の上に、本文の番号を置く
void badge (juce::Image& img, int number, int x, int y)
{
    juce::Graphics g (img);
    g.addTransform (juce::AffineTransform::scale (kScale));
    const juce::Rectangle<float> r ((float) x - 11, (float) y - 11, 22, 22);
    g.setColour (juce::Colours::white);
    g.fillEllipse (r.expanded (2));
    g.setColour (juce::Colour (0xff1746a2));
    g.fillEllipse (r);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawText (juce::String (number), r, juce::Justification::centred);
}

// 初期値が音ごとに違うものは「*」と書く (表にするときに、言葉に直す)
bool writeTables (RN64Processor& p, const juce::File& docs)
{
    juce::String t;
    auto row = [&t] (const juce::String& name, juce::RangedAudioParameter* prm, bool varies)
    {
        juce::String range;
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (prm)) range = c->choices.joinIntoString (" / ");
        else range = prm->getText (0.0f, 0) + juce::String::fromUTF8 (" \xe2\x80\x93 ") + prm->getText (1.0f, 0);
        t << name << "\t" << range << "\t" << (varies ? juce::String ("*") : prm->getText (prm->getDefaultValue(), 0)) << "\n";
    };
    for (auto* id : { "coupling", "react", "link", "human", "roomtype", "roomamount", "gatetype", "gatetime", "output" })
        row (p.apvts.getParameter (id)->getName (64), p.apvts.getParameter (id), false);
    for (auto& d : padParamDefs())
    {
        bool same = true;
        for (int i = 1; i < RN64Processor::kPads; ++i)
            same &= p.apvts.getParameter (padParamId (i, d.id))->getDefaultValue() == p.apvts.getParameter (padParamId (0, d.id))->getDefaultValue();
        row (juce::String ("A01 ") + d.name, p.apvts.getParameter (padParamId (0, d.id)), ! same);
    }
    t << "A01 Mute\tOff / On\tOff\n";
    juce::String pads;
    for (auto& k : rn64::factoryKit()) pads << k.note << "\t" << k.name << "\n";
    return docs.getChildFile ("params.tsv").replaceWithText (t, false, false, "\n") && docs.getChildFile ("pads.tsv").replaceWithText (pads, false, false, "\n");
}
} // namespace

// 書体の確認用。About には保存用のフォルダーの場所が写るので、できた画像は配らない
bool checkShots (juce::File out)
{
    bool ok = true;
    for (const auto id : { Lang::Id::ja, Lang::Id::en })
    {
        Lang::set (id, false);
        const juce::String lang (id == Lang::Id::ja ? "ja" : "en");
        Shots s (out);
        s.play ({ 49, 45, 38, 36 });
        s.write (("window-" + lang).toRawUTF8(), s.take());
        juce::Image tips (juce::Image::ARGB, 1260, 1200, true);
        {
            juce::Graphics g (tips);
            g.fillAll (juce::Colours::white);
            g.addTransform (juce::AffineTransform::scale (kScale));
            int y = 10;
            for (auto* c : s.ed->getChildren())
                if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (c); t != nullptr && t->getTooltip().isNotEmpty() && y < 700)
                {
                    const auto r = s.ed->getLookAndFeel().getTooltipBounds (t->getTooltip(), {}, { 0, 0, 800, 800 });
                    juce::Graphics::ScopedSaveState save (g);
                    g.setOrigin (10, y);
                    s.ed->getLookAndFeel().drawTooltip (g, t->getTooltip(), r.getWidth(), r.getHeight());
                    y += r.getHeight() + 8;
                }
        }
        s.write (("tips-" + lang).toRawUTF8(), tips);
        for (auto* c : s.ed->getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->getButtonText() == "About") b->onClick();
        s.write (("about-" + lang).toRawUTF8(), s.take());
        ok &= s.ok;
    }
    return ok;
}

int main (int argc, char** argv)
{
    if (argc < 2) { std::cout << "usage: RN64ManualShots <docs/manual>\n"; return 1; }
    juce::ScopedJuceInitialiser_GUI juceInit;
    const auto settings = juce::File::createTempFile (".json");
    AppSettings::fileOverride() = settings;
    Lang::set (Lang::Id::en, false);  // 画面は英語で (OS の言語に左右されないように)
    const auto docs = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1]));
    bool ok = false;
    if (argc > 2 && juce::String (argv[2]) == "--check") ok = checkShots (docs);
    else
    {
        Shots s (docs);
        s.ok &= writeTables (s.p, docs);
        s.play ({ 49, 45, 38, 36 });
        const int panel = 516, side = 1068, h = s.ed->getHeight();
        s.write ("pad", s.take ({ panel - 6, 0, side - panel + 4, h }));
        s.write ("global", s.take ({ side - 4, 0, s.ed->getWidth() - side + 4, h }));
        auto img = s.take();
        const int at[][2] = { { 268, 40 }, { 420, 40 }, { 130, 150 }, { 1018, 40 }, { 612, 145 }, { 522, 452 }, { 1184, 40 }, { 1184, 150 }, { 1184, 258 }, { 1130, 415 }, { 1273, 406 } };
        int n = 0;
        for (auto& a : at) badge (img, ++n, a[0], a[1]);
        s.write ("main", img);
        // About の画面は撮らない。保存用のフォルダーの場所に、使っている人の名前が写るため
        ok = s.ok;
    }
    settings.deleteFile();
    return ok ? 0 : 1;
}
