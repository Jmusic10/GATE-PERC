#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include "GateDSP.h"

struct ScopePoint { float inDb, gainDb; bool open; };

class GatePercProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    GatePercProcessor();
    ~GatePercProcessor() override { stopTimer(); }

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Gate Perc"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    float value (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void setValue (const char* id, float v);

    void applyPreset (int index);
    int  presetIndex() const { return (int) apvts.state.getProperty ("preset", 0); }
    static juce::File presetFolder();
    bool savePreset (const juce::File&);
    bool loadPreset (const juce::File&);

    // audio -> interfaz (sin bloqueos)
    bool popScope (ScopePoint&);
    std::atomic<float> meterL { 0 }, meterR { 0 };

    juce::AudioProcessorValueTreeState apvts;

private:
    void timerCallback() override;
    gp::Params readParams() const;

    gp::Gate gate;
    juce::AbstractFifo fifo { 8192 };
    std::array<ScopePoint, 8192> scope {};
    int binSize = 5, binCount = 0;
    float binPeak = 0;
};
