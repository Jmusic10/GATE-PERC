#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
const char* soundIds[] = { "thr", "range", "hold", "hyst", "attack", "release", "hpf", "lpf", "sc" };

//                      thr  range hold hyst attack release  hpf    lpf   sc
const float factory[8][9] = {
    /* Drum Kit Tight  */ { -32, -15,  20,  6, 1.0f,  120,  120, 20000, 1 },
    /* Kick Gate       */ { -30, -40,  60,  4, 0.5f,  150,   20,   150, 1 },
    /* Toms Gate       */ { -34, -30, 100,  6, 1.0f,  300,   70,   800, 1 },
    /* Snare Gate      */ { -28, -24,  50,  5, 0.3f,  150,  150,  5000, 1 },
    /* Percusion Menor */ { -40, -18,  30,  4, 0.5f,  180,  300, 12000, 1 },
    /* Congas          */ { -36, -20,  60,  5, 1.0f,  220,  150,  4000, 1 },
    /* Shaker / Clap   */ { -38, -20,  25,  3, 0.2f,   90, 1000, 20000, 1 },
    /* Cymbals         */ { -45, -12, 250,  6, 5.0f, 1200, 3000, 20000, 1 } };

juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto f = [&l] (const char* id, const char* name, float lo, float hi, float def, float centre, const char* unit)
    {
        juce::NormalisableRange<float> r (lo, hi, 0.1f);
        if (centre > 0) r.setSkewForCentre (centre);
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def,
               juce::AudioParameterFloatAttributes().withLabel (unit)));
    };
    auto b = [&l] (const char* id, const char* name, bool def)
    { l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def)); };

    f ("thr",     "Threshold",     -80,    0,  -32,    0, "dB");
    f ("range",   "Range / Floor", -80,    0,  -15,    0, "dB");
    f ("hold",    "Hold",            0,  500,   20,  100, "ms");
    f ("hyst",    "Hysteresis",      0,   12,    6,    0, "dB");
    f ("attack",  "Attack",       0.1f,  100,    1,   10, "ms");
    f ("release", "Release",         5, 2000,  120,  200, "ms");
    f ("hpf",     "SC HPF",         20, 5000,  120,  300, "Hz");
    f ("lpf",     "SC LPF",        100, 20000, 20000, 2000, "Hz");
    b ("sc", "Sidechain Filter", true);
    b ("look", "Lookahead", false);
    b ("power", "Power", true);
    b ("analyzer", "Analyzer", true);
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "rta", 1 }, "RTA",
           juce::StringArray { "Fast", "Medium", "Slow" }, 0));
    return l;
}
}

GatePercProcessor::GatePercProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GatePerc", layout())
{
    startTimerHz (20);
}

gp::Params GatePercProcessor::readParams() const
{
    gp::Params p;
    p.thresholdDb = value ("thr");   p.rangeDb = value ("range");
    p.holdMs = value ("hold");       p.hysteresisDb = value ("hyst");
    p.attackMs = value ("attack");   p.releaseMs = value ("release");
    p.hpfHz = value ("hpf");         p.lpfHz = value ("lpf");
    p.sidechain = value ("sc") > 0.5f;
    p.lookahead = value ("look") > 0.5f;
    p.active = value ("power") > 0.5f;
    return p;
}

void GatePercProcessor::prepareToPlay (double sr, int)
{
    gate.setParams (readParams());
    gate.prepare (sr);
    binSize = juce::jmax (1, juce::roundToInt (sr * 0.0001));   // 0,1 ms por punto
    binCount = 0; binPeak = 0;
    setLatencySamples (gate.latencySamples());
}

void GatePercProcessor::timerCallback()
{
    const double sr = getSampleRate();
    if (sr > 0)
        setLatencySamples (value ("look") > 0.5f ? juce::roundToInt (sr * gp::kLookaheadMs / 1000.0) : 0);
}

bool GatePercProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == l.getMainInputChannelSet()
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void GatePercProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() == 0) return;

    gate.setParams (readParams());
    auto* l = buffer.getWritePointer (0);
    auto* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    float peakL = 0, peakR = 0;

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const auto f = gate.process (l[i], r != nullptr ? r + i : nullptr);
        peakL = juce::jmax (peakL, std::abs (l[i]));
        peakR = juce::jmax (peakR, std::abs (r != nullptr ? r[i] : l[i]));
        binPeak = juce::jmax (binPeak, f.inPeak);

        if (++binCount >= binSize)
        {
            const auto w = fifo.write (1);   // si está lleno (GUI cerrada) se descarta
            if (w.blockSize1 > 0)
                scope[(size_t) w.startIndex1] = { gp::gainToDb (binPeak), gp::gainToDb (f.gain), f.open };
            binCount = 0; binPeak = 0;
        }
    }
    meterL.store (juce::jmax (meterL.load(), peakL));
    meterR.store (juce::jmax (meterR.load(), peakR));
}

bool GatePercProcessor::popScope (ScopePoint& out)
{
    const auto r = fifo.read (1);
    if (r.blockSize1 == 0) return false;
    out = scope[(size_t) r.startIndex1];
    return true;
}

void GatePercProcessor::setValue (const char* id, float v)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        p->endChangeGesture();
    }
}

juce::File GatePercProcessor::presetFolder()
{
    auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                 .getChildFile ("GatePerc");
    d.createDirectory();
    return d;
}

void GatePercProcessor::applyPreset (int index)
{
    if (index >= 0 && index < 8)
    {
        for (int i = 0; i < 9; ++i) setValue (soundIds[i], factory[index][i]);
    }
    else if (! loadPreset (presetFolder().getChildFile ("UserPreset.gateperc")))
        return;
    apvts.state.setProperty ("preset", index, nullptr);
}

bool GatePercProcessor::savePreset (const juce::File& file)
{
    juce::XmlElement xml ("GatePercPreset");
    for (auto* id : soundIds) xml.setAttribute (id, (double) value (id));
    const bool ok = xml.writeTo (file)
                 && xml.writeTo (presetFolder().getChildFile ("UserPreset.gateperc"));
    if (ok) apvts.state.setProperty ("preset", 8, nullptr);
    return ok;
}

bool GatePercProcessor::loadPreset (const juce::File& file)
{
    const auto xml = juce::parseXML (file);
    if (xml == nullptr || ! xml->hasTagName ("GatePercPreset")) return false;
    for (auto* id : soundIds)
        if (xml->hasAttribute (id)) setValue (id, (float) xml->getDoubleAttribute (id));
    apvts.state.setProperty ("preset", 8, nullptr);
    return true;
}

void GatePercProcessor::getStateInformation (juce::MemoryBlock& data)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, data);
}

void GatePercProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* GatePercProcessor::createEditor() { return new GatePercEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GatePercProcessor(); }
