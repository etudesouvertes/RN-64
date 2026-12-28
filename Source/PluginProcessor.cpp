#include "PluginProcessor.h"
#include "PluginEditor.h"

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
        { "send",     "Send",     &PadParams::send,     0.0f,  1.0f,    0.5f,   "%" },
        { "mass",     "Mass",     &PadParams::mass,     0.1f,  10.0f,   1.0f,   "x" },
        { "react",    "React",    &PadParams::react,    0.0f,  1.0f,    0.5f,   "%" },
        { "level",    "Level",    &PadParams::level,    0.0f,  4.0f,    1.0f,   "x" },
        { "pan",      "Pan",      &PadParams::pan,      -1.0f, 1.0f,    0.0f,   "pan" },
    } };
    return defs;
}

juce::String padParamId (int pad, const char* id)
{
    return "p" + juce::String (pad + 1).paddedLeft ('0', 2) + "_" + id;
}

static juce::String valueText (float v, const juce::String& unit)
{
    if (unit == "%") return juce::String (juce::roundToInt (v * 100)) + " %";
    if (unit == "pan") { const int p = juce::roundToInt (v * 100); return p == 0 ? "C" : (p < 0 ? "L " : "R ") + juce::String (std::abs (p)); }
    if (unit == "Hz") return (v < 100 ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " Hz";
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
    layout.add (makeParam ("output", "Output", 0, 2, 1, 0.8f, "x"));
    for (int p = 0; p < RN64Processor::kPads; ++p)
    {
        const auto& kit = rn64::factoryKit()[(size_t) p];
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("pad" + juce::String (p + 1), kit.name, " | ");
        for (auto& d : padParamDefs())
            group->addChild (makeParam (padParamId (p, d.id), juce::String (kit.name) + " " + d.name, d.lo, d.hi, d.centre, kit.p.*d.field, d.unit));
        // ミュートしたパッドは音だけが消え、叩けばほかのパッドを揺らす (共鳴だけを聴くため)
        group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { padParamId (p, "mute"), 1 }, juce::String (kit.name) + " Mute", false));
        layout.add (std::move (group));
    }
    return layout;
}

RN64Processor::RN64Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RN64", makeLayout())
{
    rawCoupling = apvts.getRawParameterValue ("coupling");
    rawReact = apvts.getRawParameterValue ("react");
    rawOutput = apvts.getRawParameterValue ("output");
    for (int p = 0; p < kPads; ++p)
    {
        for (size_t i = 0; i < kPadKnobs; ++i) raw[(size_t) p][i] = apvts.getRawParameterValue (padParamId (p, padParamDefs()[i].id));
        rawMute[(size_t) p] = apvts.getRawParameterValue (padParamId (p, "mute"));
        uiStrike[(size_t) p] = -1.0f;
    }
}

bool RN64Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void RN64Processor::pushParams()
{
    engine.setCoupling (rawCoupling->load());
    engine.setReact (rawReact->load());
    outGain.setTargetValue (rawOutput->load());
    for (int p = 0; p < kPads; ++p)
    {
        PadParams pp;
        for (size_t i = 0; i < kPadKnobs; ++i) pp.*padParamDefs()[i].field = raw[(size_t) p][i]->load();
        if (rawMute[(size_t) p]->load() > 0.5f) pp.level = 0;
        engine.setPad (p, pp);
    }
}

void RN64Processor::prepareToPlay (double sampleRate, int)
{
    outGain.reset (sampleRate, 0.02);
    pushParams();
    outGain.setCurrentAndTargetValue (rawOutput->load());
    engine.prepare (sampleRate);
}

void RN64Processor::strike (int pad, float velocity)
{
    engine.choke (rn64::factoryKit()[(size_t) pad].chokes);  // 閉じたハイハットが、開いたハイハットを止める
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
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int at = juce::jlimit (pos, n, meta.samplePosition);
        engine.render (L + pos, R + pos, at - pos);
        pos = at;
        if (m.isNoteOn())
        {
            for (int p = 0; p < kPads; ++p)
                if (rn64::factoryKit()[(size_t) p].note == m.getNoteNumber()) strike (p, m.getFloatVelocity());
        }
        else if (m.isAllSoundOff()) engine.reset();
    }
    engine.render (L + pos, R + pos, n - pos);
    outGain.applyGain (buffer, n);

    for (int p = 0; p < kPads; ++p)
    {
        auto& pd = engine.pad (p);
        motion[(size_t) p].store ((float) std::sqrt (pd.energy() * pd.params().mass));
    }
}

void RN64Processor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void RN64Processor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* RN64Processor::createEditor() { return new RN64Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RN64Processor(); }
