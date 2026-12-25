#pragma once
#include <deque>
#include "PluginProcessor.h"

// Perilla metálica con arco de color y caja de valor, dibujada a mano.
class Knob : public juce::Slider
{
public:
    Knob (juce::Colour c, juce::String u, int d);
    void paint (juce::Graphics&) override;
private:
    juce::Colour colour; juce::String unit; int decimals;
};

// Todo se dibuja en las coordenadas de la imagen original (1586 x 992).
class Panel : public juce::Component, private juce::Timer
{
public:
    explicit Panel (GatePercProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override;
    void drawScope (juce::Graphics&);
    void drawMeter (juce::Graphics&);
    void showSettings();
    void choosePreset (bool saving);
    const char* filterId() const { return editingLpf ? "lpf" : "hpf"; }

    GatePercProcessor& proc;
    juce::Image background, rows;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> attachments;
    std::unique_ptr<juce::FileChooser> chooser;

    std::deque<ScopePoint> history;
    std::vector<ScopePoint> frame;
    int afterTrigger = -1, sinceTrigger = 1000;
    bool wasOpen = false, gateOpen = false, editingLpf = false, draggingFreq = false;
    float levelL = -60, levelR = -60, dragStart = 0;
    juce::String lastState;
};

class GatePercEditor : public juce::AudioProcessorEditor
{
public:
    explicit GatePercEditor (GatePercProcessor&);
    void resized() override;
private:
    GatePercProcessor& proc;
    Panel panel;
};
