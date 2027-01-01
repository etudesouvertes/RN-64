#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "KitFile.h"

using rn64::PadParams;

const std::array<PadParamDef, kPadKnobs>& padParamDefs()
{
    static const std::array<PadParamDef, kPadKnobs> defs { {
        { "tune",     "Tune",     &PadParams::tune,     25.0f, 2000.0f, 200.0f, "Hz" },
        { "material", "Material", &PadParams::material, 0.0f,  1.0f,    0.5f,   "%" },
        { "decay",    "Decay",    &PadParams::decay,    0.05f, 8.0f,    1.0f,   "s" },
        { "tone",     "Tone",     &PadParams::tone,     0.0f,  1.0f,    0.5f,   "%" },
        { "hardness", "Hardness", &PadParams::hardness, 0.0f,  1.0f,    0.5f,   "%" },
        { "position", "Position", &PadParams::position, 0.0f,  1.0f,    0.5f,   "%" },
        { "bend",     "Bend",     &PadParams::bend,     0.0f,  24.0f,   8.0f,   "st" },
        { "wires",    "Wires",    &PadParams::wires,    0.0f,  1.0f,    0.5f,   "%" },
        { "density",  "Density",  &PadParams::density,  0.0f,  1.0f,    0.5f,   "%" },
        { "shimmer",  "Shimmer",  &PadParams::shimmer,  0.0f,  1.0f,    0.4f,   "%" },
        { "tube",     "Tube",     &PadParams::tube,     0.0f,  1.0f,    0.5f,   "%" },
        { "send",     "Send",     &PadParams::send,     0.0f,  1.0f,    0.5f,   "%" },
        { "mass",     "Mass",     &PadParams::mass,     0.1f,  10.0f,   1.0f,   "x" },
        { "react",    "React",    &PadParams::react,    0.0f,  1.0f,    0.5f,   "%" },
        { "level",    "Level",    &PadParams::level,    0.0f,  4.0f,    1.0f,   "x" },
        { "pan",      "Pan",      &PadParams::pan,      -1.0f, 1.0f,    0.0f,   "pan" },
        { "room",     "Room Send", &PadParams::room,    0.0f,  1.0f,    0.5f,   "%" },
        { "gate",     "Gate Send", &PadParams::gate,    0.0f,  1.0f,    0.5f,   "%" },
        { "cut",      "Gate Cut", &PadParams::cut,      0.0f,  1.0f,    0.5f,   "%" },
        { "pedal",    "Pedal",    &PadParams::pedal,    0.0f,  1.0f,    0.5f,   "%" },
        { "hits",     "Hits",     &PadParams::hits,     1.0f,  16.0f,   8.5f,   "hits" },
        { "spread",   "Spread",   &PadParams::spread,   2.0f,  100.0f,  25.0f,  "ms" },
        { "air",      "Air",      &PadParams::air,      0.0f,  1.0f,    0.5f,   "%" },
    } };
    return defs;
}

juce::String padParamId (int pad, const char* id)
{
    return "p" + juce::String (pad + 1).paddedLeft ('0', 2) + "_" + id;
}

// あとから加えたつまみ。それを知らない古いファイルや DAW の状態では、同梱の音の値ではなく、効かない値 (0) で読む。
// 同梱の値で読むと、前に作った音に、入れていない効果が加わってしまう
static bool addedLater (const juce::String& id) { return id == "tube" || id == "roomamount" || id == "human"; }

juce::String padLabel (int pad)
{
    return juce::String::charToString ((juce::juce_wchar) ('A' + pad / rn64::kBank)) + juce::String (pad % rn64::kBank + 1).paddedLeft ('0', 2);
}

static juce::String valueText (float v, const juce::String& unit)
{
    if (unit == "%") return juce::String (juce::roundToInt (v * 100)) + " %";
    if (unit == "pan") { const int p = juce::roundToInt (v * 100); return p == 0 ? "C" : (p < 0 ? "L " : "R ") + juce::String (std::abs (p)); }
    if (unit == "Hz") return (v < 100 ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " Hz";
    if (unit == "hits") return juce::String (juce::roundToInt (v)) + (juce::roundToInt (v) == 1 ? " hit" : " hits");
    if (unit == "ms") return juce::String (v, 1) + " ms";
    return juce::String (v, 2) + " " + unit;
}

static float textValue (const juce::String& t, const juce::String& unit)
{
    const float x = t.retainCharacters ("0123456789.-").getFloatValue();
    if (unit == "%") return x / 100;
    if (unit == "pan") return (t.trim().startsWithIgnoreCase ("L") ? -std::abs (x) : x) / 100;
    return x;
}

static std::unique_ptr<juce::AudioParameterFloat> makeParam (const juce::String& id, const juce::String& name, float lo, float hi, float centre, float def, const juce::String& unit)
{
    juce::NormalisableRange<float> range (lo, hi);
    range.setSkewForCentre (centre);
    if (unit == "hits") range.interval = 1;
    return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, def,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([unit] (float v, int) { return valueText (v, unit); })
            .withValueFromStringFunction ([unit] (const juce::String& t) { return textValue (t, unit); }));
}

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (makeParam ("coupling", "Resonance", 0, 1, 0.5f, 0.5f, "%"));
    layout.add (makeParam ("react", "React", 0, 1, 0.5f, 0.5f, "%"));
    layout.add (makeParam ("link", "Bank Link", 0, 1, 0.5f, 0.3f, "%"));
    layout.add (makeParam ("output", "Output", 0, 2, 1, 0.8f, "x"));
    juce::StringArray rooms;
    for (auto& r : rn64::kRoomSpecs) rooms.add (r.name);
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "roomtype", 1 }, "Room Type", rooms, 0));
    layout.add (makeParam ("roomamount", "Room", 0, 1, 0.5f, 0.5f, "%"));
    juce::StringArray gates;
    for (auto* g : rn64::kGateNames) gates.add (g);
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "gatetype", 1 }, "Gate Type", gates, 0));
    layout.add (makeParam ("gatetime", "Gate Time", rn64::kGateMin, rn64::kGateMax, 0.28f, 0.28f, "s"));
    layout.add (makeParam ("human", "Human", 0, 1, 0.5f, 0, "%"));
    for (int p = 0; p < RN64Processor::kPads; ++p)
    {
        const auto& kit = rn64::factoryKit()[(size_t) p];
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("pad" + juce::String (p + 1), padLabel (p), " | ");
        for (auto& d : padParamDefs())
            group->addChild (makeParam (padParamId (p, d.id), padLabel (p) + " " + d.name, d.lo, d.hi, d.centre, kit.p.*d.field, d.unit));
        // ミュートしたパッドは音だけが消え、叩けばほかのパッドを揺らす (共鳴だけを聴くため)
        // AudioParameterBool は DAW から来た 0.8 のような値を丸めずに持ち、保存して読み戻すと値が変わって見えるので、選択肢にする
        group->addChild (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { padParamId (p, "mute"), 1 }, padLabel (p) + " Mute", juce::StringArray { "Off", "On" }, 0));
        layout.add (std::move (group));
    }
    return layout;
}

static const juce::String kFactoryName { "Factory Kit" };

static std::array<juce::String, RN64Processor::kPads> factoryNames()
{
    std::array<juce::String, RN64Processor::kPads> n;
    for (size_t p = 0; p < n.size(); ++p) n[p] = rn64::factoryKit()[p].name;
    return n;
}

RN64Processor::RN64Processor()
    : AudioProcessor ([] {
          auto buses = BusesProperties().withOutput ("Main", juce::AudioChannelSet::stereo(), true);
          for (int i = 1; i <= kOuts; ++i) buses.addBus (false, "Out " + juce::String (i), juce::AudioChannelSet::stereo(), true);
          return buses; }()),
      apvts (*this, nullptr, "RN64", makeLayout())
{
    kit = kFactoryName;
    names = factoryNames();
    setFactoryMapping();
    rawCoupling = apvts.getRawParameterValue ("coupling");
    rawReact = apvts.getRawParameterValue ("react");
    rawLink = apvts.getRawParameterValue ("link");
    rawOutput = apvts.getRawParameterValue ("output");
    rawRoomType = apvts.getRawParameterValue ("roomtype");
    rawRoomAmount = apvts.getRawParameterValue ("roomamount");
    rawGateType = apvts.getRawParameterValue ("gatetype");
    rawGateTime = apvts.getRawParameterValue ("gatetime");
    rawHuman = apvts.getRawParameterValue ("human");
    for (int p = 0; p < kPads; ++p)
    {
        for (size_t i = 0; i < kPadKnobs; ++i) raw[(size_t) p][i] = apvts.getRawParameterValue (padParamId (p, padParamDefs()[i].id));
        rawMute[(size_t) p] = apvts.getRawParameterValue (padParamId (p, "mute"));
        uiStrike[(size_t) p] = -1.0f;
    }
}

bool RN64Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    // 個別出力は、DAW が使わなければ切ってよい
    for (int i = 1; i < l.outputBuses.size(); ++i)
        if (! l.outputBuses[i].isDisabled() && l.outputBuses[i] != juce::AudioChannelSet::stereo()) return false;
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void RN64Processor::pushParams()
{
    engine.setCoupling (rawCoupling->load());
    engine.setReact (rawReact->load());
    engine.setLink (rawLink->load());
    engine.setRoom (juce::roundToInt (rawRoomType->load()), rawRoomAmount->load());
    engine.setGate (juce::roundToInt (rawGateType->load()), rawGateTime->load());
    engine.setHuman (rawHuman->load());
    engine.setPedal (hatPedal.load());
    outGain.setTargetValue (rawOutput->load());
    for (int p = 0; p < kPads; ++p)
    {
        PadParams pp;
        for (size_t i = 0; i < kPadKnobs; ++i) pp.*padParamDefs()[i].field = raw[(size_t) p][i]->load();
        if (rawMute[(size_t) p]->load() > 0.5f) pp.level = 0;
        engine.setPad (p, pp);
        engine.setOut (p, padOut (p));
    }
}

void RN64Processor::prepareToPlay (double sampleRate, int)
{
    fs = sampleRate;
    repeat.reset();
    outGain.reset (sampleRate, 0.02);
    pushParams();
    outGain.setCurrentAndTargetValue (rawOutput->load());
    engine.prepare (sampleRate);
}

void RN64Processor::strike (int pad, float velocity)
{
    // 同じ番号のパッドを止める (閉じたハイハットが、開いたハイハットを止める)
    if (const int group = padChoke (pad); group > 0)
        for (int p = 0; p < kPads; ++p) if (p != pad && padChoke (p) == group) engine.choke (p);
    engine.strike (pad, velocity);
}

void RN64Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    pushParams();
    for (int p = 0; p < kPads; ++p)
        if (const float v = uiStrike[(size_t) p].exchange (-1.0f); v > 0) strike (p, v);

    const int n = buffer.getNumSamples();
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);
    int pos = 0;
    // 使える個別出力。DAW が切っている出口や、スタンドアロンのようにない出口の分は、Main から出る
    std::array<rn64::Engine::Out, kOuts> extra {};
    for (int i = 0; i < kOuts; ++i)
        if (const auto* bus = getBus (false, i + 1); bus != nullptr && bus->isEnabled())
            if (const int ch = getChannelIndexInProcessBlockBuffer (false, i + 1, 0); ch + 1 < buffer.getNumChannels())
                extra[(size_t) i] = { buffer.getWritePointer (ch), buffer.getWritePointer (ch + 1) };
    auto renderTo = [&] (int at)
    {
        auto from = extra;
        for (auto& o : from) if (o[0] != nullptr) { o[0] += pos; o[1] += pos; }
        engine.render (L + pos, R + pos, at - pos, from);
        pos = at;
    };

    // 音作りの補助。書き出し (実時間でない処理) では鳴らさない
    double bpm = 0, songBeat = -std::numeric_limits<double>::infinity();
    if (auto* head = getPlayHead())
        if (const auto info = head->getPosition())
        {
            bpm = info->getBpm().orFallback (0.0);
            if (info->getIsPlaying() && bpm > 0) songBeat = info->getPpqPosition().orFallback (songBeat);
        }
    hostBpm = (float) bpm;
    std::array<int, 64> hits;
    size_t hitCount = 0, nextHit = 0;
    if (repeatOn.load() && ! isNonRealtime() && n > 0)
        repeat.run (n, fs * 60 / juce::jlimit (20.0, 999.0, bpm > 0 ? bpm : (double) repeatBpm.load()),
                    RepeatClock::kRates[(size_t) juce::jlimit (0, (int) RepeatClock::kRates.size() - 1, repeatRate.load())].beats, songBeat,
                    [&] (int at) { if (hitCount < hits.size()) hits[hitCount++] = at; });
    else repeat.reset();
    auto repeatUntil = [&] (int end)
    {
        while (nextHit < hitCount && hits[nextHit] <= end)
        {
            renderTo (hits[nextHit++]);
            strike (juce::jlimit (0, kPads - 1, repeatPad.load()), kRepeatVelocity);
        }
    };

    for (const auto meta : midi)
    {
        if (meta.numBytes > 3) continue;  // SysEx などは使わない。getMessage は長いメッセージを写すときにメモリを確保するので、その前に飛ばす
        const auto m = meta.getMessage();
        const int at = juce::jlimit (pos, n, meta.samplePosition);
        repeatUntil (at);
        renderTo (at);
        if (m.isNoteOn())
        {
            for (int p = 0; p < kPads; ++p)
                if (padNote (p) == m.getNoteNumber()) strike (p, m.getFloatVelocity());
        }
        else if (m.isController() && m.getControllerNumber() == 4) { hatPedal = (float) m.getControllerValue() / 127; engine.setPedal (hatPedal.load()); }
        else if (m.isResetAllControllers()) { hatPedal = 0.0f; engine.setPedal (0); }
        else if (m.isAllSoundOff()) engine.reset();
    }
    repeatUntil (n);
    renderTo (n);
    outGain.applyGain (buffer, n);

    // 画面に出すだけなので、小さいバッファーでは毎回は測らない
    if ((sinceMotion += n) < fs * 0.005) return;
    sinceMotion = 0;
    for (int p = 0; p < kPads; ++p)
    {
        auto& pd = engine.pad (p);
        motion[(size_t) p].store ((float) std::sqrt (pd.energy() * pd.params().mass));
    }
}

void RN64Processor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    {
        const juce::ScopedLock l (nameLock);
        state.setProperty ("kitName", kit, nullptr);
        for (int p = 0; p < kPads; ++p) state.setProperty (juce::Identifier (padParamId (p, "name")), names[(size_t) p], nullptr);
        for (int p = 0; p < kPads; ++p)
        {
            state.setProperty (juce::Identifier (padParamId (p, "note")), padNote (p), nullptr);
            state.setProperty (juce::Identifier (padParamId (p, "choke")), padChoke (p), nullptr);
            state.setProperty (juce::Identifier (padParamId (p, "out")), padOut (p), nullptr);
        }
    }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void RN64Processor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    auto fillOld = [&state] (const juce::String& id, const juce::String& neighbour)
    {
        if (! addedLater (id.fromLastOccurrenceOf ("_", false, false)) || ! state.getChildWithProperty ("id", neighbour).isValid() || state.getChildWithProperty ("id", id).isValid()) return;
        juce::ValueTree v ("PARAM");
        v.setProperty ("id", id, nullptr);
        v.setProperty ("value", 0.0f, nullptr);
        state.appendChild (v, nullptr);
    };
    fillOld ("roomamount", "coupling");
    fillOld ("human", "coupling");
    for (int p = 0; p < kPads; ++p)
        for (auto& d : padParamDefs()) fillOld (padParamId (p, d.id), padParamId (p, "tune"));
    apvts.replaceState (state);
    // 名前を保存していなかったころの状態では、同梱のキットの名前にする
    auto n = factoryNames();
    for (int p = 0; p < kPads; ++p) n[(size_t) p] = KitFile::cleanName (state.getProperty (juce::Identifier (padParamId (p, "name"))).toString(), n[(size_t) p]);
    for (int p = 0; p < kPads; ++p)
    {
        const auto& f = rn64::factoryKit()[(size_t) p];
        setPadNote (p, state.getProperty (juce::Identifier (padParamId (p, "note")), f.note));
        setPadChoke (p, state.getProperty (juce::Identifier (padParamId (p, "choke")), f.choke));
        setPadOut (p, state.getProperty (juce::Identifier (padParamId (p, "out")), 0));
    }
    setNames (KitFile::cleanName (state.getProperty ("kitName").toString(), kFactoryName), n);
}

void RN64Processor::setNames (const juce::String& kitName, const std::array<juce::String, kPads>& n)
{
    {
        const juce::ScopedLock l (nameLock);
        kit = kitName;
        names = n;
    }
    ++nameVersion;
}

void RN64Processor::setPadNote (int pad, int note) { notes[(size_t) pad] = juce::jlimit (0, 127, note); ++nameVersion; }
void RN64Processor::setPadChoke (int pad, int group) { chokes[(size_t) pad] = juce::jlimit (0, kChokeGroups, group); ++nameVersion; }
void RN64Processor::setPadOut (int pad, int out) { outs[(size_t) pad] = juce::jlimit (0, kOuts, out); ++nameVersion; }

void RN64Processor::setFactoryMapping()
{
    for (int p = 0; p < kPads; ++p)
    {
        setPadNote (p, rn64::factoryKit()[(size_t) p].note);
        setPadChoke (p, rn64::factoryKit()[(size_t) p].choke);
        setPadOut (p, 0);
    }
}

void RN64Processor::setPadName (int pad, const juce::String& name)
{
    {
        const juce::ScopedLock l (nameLock);
        names[(size_t) pad] = name;
    }
    ++nameVersion;
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

static const char* const kGlobalIds[] { "coupling", "react", "link", "output", "roomtype", "roomamount", "gatetype", "gatetime", "human" };

juce::String RN64Processor::saveKit (const juce::File& file)
{
    const auto name = KitFile::cleanName (file.getFileNameWithoutExtension(), "Untitled");
    const juce::var root (KitFile::newRoot (KitFile::kKitFormat, name));
    auto* globals = new juce::DynamicObject();
    for (auto* id : kGlobalIds) globals->setProperty (id, KitFile::toVar (*apvts.getParameter (id)));
    root.getDynamicObject()->setProperty ("params", juce::var (globals));
    juce::Array<juce::var> list;
    for (int p = 0; p < kPads; ++p)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", padName (p));
        o->setProperty ("note", padNote (p));
        o->setProperty ("choke", padChoke (p));
        o->setProperty ("out", padOut (p));
        o->setProperty ("mute", padParam (p, "mute")->getValue() > 0.5f);
        auto* v = new juce::DynamicObject();
        for (auto& d : padParamDefs()) v->setProperty (d.id, KitFile::toVar (*padParam (p, d.id)));
        o->setProperty ("params", juce::var (v));
        list.add (juce::var (o));
    }
    root.getDynamicObject()->setProperty ("pads", list);
    const auto error = KitFile::write (file, root);
    if (error.isEmpty())
    {
        std::array<juce::String, kPads> n;
        for (int p = 0; p < kPads; ++p) n[(size_t) p] = padName (p);
        setNames (name, n);
        updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
    }
    return error;
}

juce::String RN64Processor::loadKit (const juce::File& file, juce::String& notice)
{
    juce::var root;
    if (const auto error = KitFile::read (file, KitFile::kKitFormat, root); error.isNotEmpty()) return error;
    const auto* list = root.getProperty ("pads", {}).getArray();
    if (list == nullptr || list->isEmpty()) return "This kit file has no pads:\n" + file.getFullPathName();

    KitFile::Values values;
    const auto globals = root.getProperty ("params", {});
    for (auto* id : kGlobalIds)
    {
        auto* prm = apvts.getParameter (id);
        values.add (prm, globals.getProperty (id, {}), globals.isObject() && addedLater (id) ? 0.0f : prm->getDefaultValue());
    }
    auto n = factoryNames();
    std::array<int, kPads> note {}, choke {}, out {};
    auto whole = [] (const juce::var& v, int fallback) { return v.isInt() ? (int) v : fallback; };
    for (int p = 0; p < kPads; ++p)
    {
        const auto pad = p < list->size() ? (*list)[p] : juce::var();
        const auto params = pad.getProperty ("params", {});
        n[(size_t) p] = KitFile::cleanName (pad.getProperty ("name", {}).toString(), n[(size_t) p]);
        note[(size_t) p] = whole (pad.getProperty ("note", {}), rn64::factoryKit()[(size_t) p].note);
        choke[(size_t) p] = whole (pad.getProperty ("choke", {}), rn64::factoryKit()[(size_t) p].choke);
        out[(size_t) p] = whole (pad.getProperty ("out", {}), 0);
        values.add (padParam (p, "mute"), pad.getProperty ("mute", {}), 0.0f);
        for (auto& d : padParamDefs())
        {
            auto* prm = padParam (p, d.id);
            values.add (prm, params.getProperty (d.id, {}), params.isObject() && addedLater (d.id) ? 0.0f : prm->getDefaultValue());
        }
    }
    keepForUndo();
    values.apply();
    for (int p = 0; p < kPads; ++p) { setPadNote (p, note[(size_t) p]); setPadChoke (p, choke[(size_t) p]); setPadOut (p, out[(size_t) p]); }
    setNames (KitFile::cleanName (file.getFileNameWithoutExtension(), "Untitled"), n);
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
    notice = values.notice (root);
    return {};
}

juce::String RN64Processor::savePad (int pad, const juce::File& file)
{
    const auto name = KitFile::cleanName (file.getFileNameWithoutExtension(), "Untitled");
    const juce::var root (KitFile::newRoot (KitFile::kPadFormat, name));
    auto* v = new juce::DynamicObject();
    for (auto& d : padParamDefs()) v->setProperty (d.id, KitFile::toVar (*padParam (pad, d.id)));
    root.getDynamicObject()->setProperty ("params", juce::var (v));
    const auto error = KitFile::write (file, root);
    if (error.isEmpty()) setPadName (pad, name);
    return error;
}

juce::String RN64Processor::loadPad (int pad, const juce::File& file, juce::String& notice)
{
    juce::var root;
    if (const auto error = KitFile::read (file, KitFile::kPadFormat, root); error.isNotEmpty()) return error;
    const auto params = root.getProperty ("params", {});
    if (! params.isObject()) return "This pad file has no settings:\n" + file.getFullPathName();
    KitFile::Values values;
    const PadParams def;  // 足りない値は、どのパッドに読んでも同じになるように、音源の初期値にする
    for (auto& d : padParamDefs())
    {
        auto* prm = padParam (pad, d.id);
        values.add (prm, params.getProperty (d.id, {}), prm->convertTo0to1 (def.*d.field));
    }
    keepForUndo();
    values.apply();
    setPadName (pad, KitFile::cleanName (file.getFileNameWithoutExtension(), "Untitled"));
    notice = values.notice (root);
    return {};
}

void RN64Processor::loadFactoryKit()
{
    keepForUndo();
    for (auto* p : getParameters()) if (p->getValue() != p->getDefaultValue()) p->setValueNotifyingHost (p->getDefaultValue());
    setFactoryMapping();
    setNames (kFactoryName, factoryNames());
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

// 面 A と全体のつまみだけが Factory Kit と違う。DAW に無駄な変化を知らせないように、行き先の値を決めてから 1 度だけ動かす
void RN64Processor::loadExtraKit (int index)
{
    keepForUndo();
    const auto& k = rn64::extraKits()[(size_t) index];
    std::map<juce::RangedAudioParameter*, float> special;
    auto set = [&special] (juce::RangedAudioParameter* p, float v) { special[p] = p->convertTo0to1 (v); };
    auto global = [&] (const char* id, float v) { set (apvts.getParameter (id), v); };
    global ("coupling", k.coupling);
    global ("react", k.react);
    global ("link", k.link);
    global ("roomtype", (float) k.roomType);
    global ("roomamount", k.roomAmount);
    global ("gatetype", (float) k.gateType);
    global ("gatetime", k.gateTime);
    global ("human", k.human);
    auto n = factoryNames();
    for (int p = 0; p < rn64::kBank; ++p)
    {
        n[(size_t) p] = k.bankA[(size_t) p].name;
        for (auto& d : padParamDefs()) set (padParam (p, d.id), k.bankA[(size_t) p].p.*d.field);
    }
    for (auto* p : getParameters())
    {
        const auto it = special.find (dynamic_cast<juce::RangedAudioParameter*> (p));
        const float v = it != special.end() ? it->second : p->getDefaultValue();
        if (p->getValue() != v) p->setValueNotifyingHost (v);
    }
    setFactoryMapping();
    setNames (k.name, n);
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void RN64Processor::loadPreset (int pad, const rn64::PadPreset& from)
{
    keepForUndo();
    for (auto& d : padParamDefs())
    {
        auto* prm = padParam (pad, d.id);
        prm->setValueNotifyingHost (prm->convertTo0to1 (from.p.*d.field));
    }
    setPadName (pad, from.name);
}

RN64Processor::PadContent RN64Processor::snapshot (int pad) const
{
    PadContent c;
    for (size_t i = 0; i < kPadKnobs; ++i) c.value[i] = padParam (pad, padParamDefs()[i].id)->getValue();  // 範囲はどのパッドも同じ
    c.name = padName (pad);
    c.choke = padChoke (pad);
    c.out = padOut (pad);
    c.mute = padParam (pad, "mute")->getValue() > 0.5f;
    return c;
}

void RN64Processor::place (int pad, const PadContent& c, bool withMute)
{
    auto set = [] (juce::RangedAudioParameter* p, float v) { if (p->getValue() != v) p->setValueNotifyingHost (v); };
    for (size_t i = 0; i < kPadKnobs; ++i) set (padParam (pad, padParamDefs()[i].id), c.value[i]);
    if (withMute) set (padParam (pad, "mute"), c.mute ? 1.0f : 0.0f);
    setPadChoke (pad, c.choke);
    setPadOut (pad, c.out);
    setPadName (pad, c.name);
}

void RN64Processor::pastePad (int pad)
{
    if (copiedFrom < 0) return;
    keepForUndo();
    place (pad, copied, false);
}

void RN64Processor::swapPads (int a, int b)
{
    if (a == b) return;
    keepForUndo();
    const auto first = snapshot (a), second = snapshot (b);
    place (a, second, true);
    place (b, first, true);
}

void RN64Processor::undoLoad()
{
    if (! canUndoLoad()) return;
    const auto previous = undoState;
    keepForUndo();
    setStateInformation (previous.getData(), (int) previous.getSize());
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

juce::AudioProcessorEditor* RN64Processor::createEditor() { return new RN64Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RN64Processor(); }
