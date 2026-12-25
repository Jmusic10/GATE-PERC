#include "PluginEditor.h"
#include <BinaryData.h>

namespace
{
using R = juce::Rectangle<int>;
const juce::Colour red (0xfff01018), amber (0xffffb414), dark (0xff0b0909);
const char* names[] = { "Drum Kit Tight", "Kick Gate", "Toms Gate", "Snare Gate",
    "Percusi\xc3\xb3n Menor", "Congas", "Shaker / Clap", "Cymbals", "User Preset" };
const int rowY[] = { 252, 293, 333, 373, 411, 444, 476, 509, 543 };

const R saveBox (1296, 16, 52, 66), loadBox (1362, 16, 52, 66), settingsBox (1426, 16, 70, 66),
        powerBox (1506, 20, 56, 56), prevBox (672, 42, 40, 42), nextBox (956, 42, 40, 42),
        nameBox (714, 43, 240, 40), scBox (1490, 574, 62, 32), typeBox (1327, 612, 93, 36),
        freqBox (1448, 612, 94, 36), analyzerBox (167, 687, 87, 46), lookBox (169, 751, 93, 44),
        rtaBox (156, 815, 112, 46), meterBox (1440, 706, 84, 126);

juce::Font font (float h, bool bold = true)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}

void text (juce::Graphics& g, const juce::String& s, R r, float h, juce::Colour c = juce::Colours::white)
{
    g.setColour (c); g.setFont (font (h));
    g.drawText (s, r, juce::Justification::centred, false);
}

void pill (juce::Graphics& g, R r, juce::Colour fill = dark)
{
    const auto f = r.toFloat().reduced (1.0f);
    g.setColour (fill);                 g.fillRoundedRectangle (f, f.getHeight() * 0.5f);
    g.setColour (juce::Colour (0xff6d6466)); g.drawRoundedRectangle (f, f.getHeight() * 0.5f, 1.6f);
}

void toggle (juce::Graphics& g, R r, bool on)
{
    pill (g, r);
    auto in = r.reduced (6, 6).toFloat();
    if (on)
    {
        g.setColour (red); g.fillRoundedRectangle (in, in.getHeight() * 0.5f);
        text (g, "ON", r, r.getHeight() * 0.46f);
    }
    else
    {
        g.setColour (juce::Colour (0xffc9c6c6));
        g.fillEllipse (in.removeFromLeft (in.getHeight()).reduced (2));
        text (g, "OFF", r.withTrimmedLeft (r.getWidth() / 3), r.getHeight() * 0.44f);
    }
}
}

Knob::Knob (juce::Colour c, juce::String u, int d) : colour (c), unit (u), decimals (d)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    setVelocityModeParameters (1.0, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
}

void Knob::paint (juce::Graphics& g)
{
    // componente de 124 x 154: centro de la perilla en (62, 62)
    const juce::Point<float> c (62.0f, 62.0f);
    const float from = juce::MathConstants<float>::pi * 1.25f, to = juce::MathConstants<float>::pi * 2.75f;
    const float angle = from + (float) valueToProportionOfLength (getValue()) * (to - from);

    auto arc = [&] (float end, juce::Colour col, float width)
    {
        juce::Path p; p.addCentredArc (c.x, c.y, 52, 52, 0, from, end, true);
        g.setColour (col);
        g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    arc (to, juce::Colour (0xff2b2627), 8);
    arc (angle, colour.withAlpha (0.25f), 15);   // halo
    arc (angle, colour, 8);

    g.setGradientFill (juce::ColourGradient { juce::Colour (0xff77767a), c.x, c.y - 44, juce::Colour (0xff050505), c.x, c.y + 44, false });
    g.fillEllipse (c.x - 44, c.y - 44, 88, 88);
    g.setGradientFill (juce::ColourGradient { juce::Colour (0xff4a494d), c.x - 20, c.y - 30, juce::Colour (0xff141315), c.x + 20, c.y + 32, false });
    g.fillEllipse (c.x - 35, c.y - 35, 70, 70);
    g.setColour (juce::Colours::black); g.drawEllipse (c.x - 44, c.y - 44, 88, 88, 2.0f);

    g.setColour (juce::Colours::white);
    g.drawLine ({ c.getPointOnCircumference (15, angle), c.getPointOnCircumference (34, angle) }, 4.5f);

    const R box (5, 113, 114, 38);
    pill (g, box);
    text (g, (decimals == 0 ? juce::String (juce::roundToInt (getValue()))
                        : juce::String (getValue(), decimals)) + " " + unit, box, 23);
}

Panel::Panel (GatePercProcessor& p) : proc (p)
{
    background = juce::ImageCache::getFromMemory (BinaryData::background_png, BinaryData::background_pngSize);
    rows       = juce::ImageCache::getFromMemory (BinaryData::rows_png, BinaryData::rows_pngSize);
    setOpaque (true);

    struct Spec { const char* id; int x; juce::uint32 colour; const char* unit; int decimals; double def; };
    const Spec specs[] = { { "thr", 398, 0xfff01018, "dB", 1, -32 }, { "range", 582, 0xffffb414, "dB", 1, -15 },
                           { "hold", 754, 0xff0a8cff, "ms", 0, 20 }, { "hyst", 922, 0xff18d018, "dB", 1, 6 },
                           { "attack", 1130, 0xffc414d8, "ms", 1, 1 }, { "release", 1296, 0xff10c0ff, "ms", 0, 120 } };
    for (auto& s : specs)
    {
        auto* k = knobs.add (new Knob (juce::Colour (s.colour), s.unit, s.decimals));
        addAndMakeVisible (k);
        k->setBounds (s.x - 62, 720, 124, 154);
        attachments.add (new juce::AudioProcessorValueTreeState::SliderAttachment (proc.apvts, s.id, *k));
        k->setDoubleClickReturnValue (true, s.def);
    }
    history.assign (540, { -60, 0, false });
    frame.assign (history.begin(), history.end());
    startTimerHz (30);
}

void Panel::timerCallback()
{
    const int rta = (int) proc.value ("rta");
    ScopePoint pt;
    while (proc.popScope (pt))
    {
        history.pop_front(); history.push_back (pt);
        ++sinceTrigger;
        // disparo tipo osciloscopio: el golpe queda en la marca de 10 ms
        if (pt.open && ! wasOpen && afterTrigger < 0 && sinceTrigger > 1000) { afterTrigger = 439; sinceTrigger = 0; }
        else if (afterTrigger > 0) --afterTrigger;
        if (afterTrigger == 0) { frame.assign (history.begin(), history.end()); afterTrigger = -1; }
        wasOpen = gateOpen = pt.open;
    }
    if (sinceTrigger > 10000)   // 1 s sin golpes: vista continua
        frame.assign (history.begin(), history.end());

    const float fall = rta == 0 ? 3.0f : rta == 1 ? 1.5f : 0.6f;
    levelL = juce::jmax (gp::gainToDb (proc.meterL.exchange (0)), levelL - fall, -60.0f);
    levelR = juce::jmax (gp::gainToDb (proc.meterR.exchange (0)), levelR - fall, -60.0f);

    juce::String state = juce::String (proc.presetIndex());
    for (auto* id : { "thr", "range", "hpf", "lpf", "sc", "look", "power", "analyzer", "rta" })
        state << "," << proc.value (id);
    if (state != lastState) { lastState = state; repaint(); }
    else { repaint (24, 186, 1268, 440); repaint (meterBox.expanded (8, 50)); }
}

void Panel::drawScope (juce::Graphics& g)
{
    const R plot (113, 200, 1177, 384);
    const float thr = proc.value ("thr"), range = proc.value ("range");
    auto x = [] (int i) { return 111.0f + (float) i * 0.1f * 21.96f; };
    auto y = [] (float db) { return 217.0f - juce::jlimit (-60.5f, 2.0f, db) * 6.0f; };

    g.saveState();
    g.reduceClipRegion (plot);
    g.setColour (juce::Colour (0xff0a0809)); g.fillRect (plot);
    g.setGradientFill (juce::ColourGradient { red.withAlpha (0.35f), 0, 200, red.withAlpha (0.0f), 0, y (thr) + 40, false });
    g.fillRect (plot);

    g.setColour (juce::Colours::white.withAlpha (0.11f));
    for (int db = 0; db >= -60; db -= 12) g.drawHorizontalLine ((int) y ((float) db), 111, 1290);
    for (int i = 0; i <= 530; i += 50)    g.drawVerticalLine ((int) x (i), 200, 584);

    const int n = (int) frame.size();
    if (proc.value ("analyzer") > 0.5f)
    {
        juce::Path wave, fill;
        for (int i = 0; i < n; ++i)
        {
            const float px = x (i), py = y (frame[(size_t) i].inDb);
            if (i == 0) wave.startNewSubPath (px, py); else wave.lineTo (px, py);
        }
        fill = wave; fill.lineTo (x (n - 1), 590); fill.lineTo (x (0), 590); fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient { juce::Colour (0xaa8a8688), 0, 260, juce::Colour (0x22505050), 0, 584, false });
        g.fillPath (fill);
        g.setColour (juce::Colour (0xffb8b4b6)); g.strokePath (wave, juce::PathStrokeType (1.8f));
    }

    // curva del gate: abierto = en el umbral; cerrado = umbral + range
    juce::Path curve;
    for (int i = 0; i < n; ++i)
    {
        const float px = x (i), py = y (thr + juce::jmax (range, frame[(size_t) i].gainDb));
        if (i == 0) curve.startNewSubPath (px, py); else curve.lineTo (px, py);
    }
    g.setColour (red.withAlpha (0.5f));
    g.drawHorizontalLine ((int) y (thr), 111, 1290);       // línea de Threshold
    g.setColour (amber.withAlpha (0.8f));                  // suelo (Range / Floor)
    const float dash[] = { 6.0f, 6.0f };
    g.drawDashedLine ({ 111, y (thr + range), 1290, y (thr + range) }, dash, 2, 1.5f);
    g.setColour (red.withAlpha (0.28f)); g.strokePath (curve, juce::PathStrokeType (12.0f));
    g.setColour (red);                   g.strokePath (curve, juce::PathStrokeType (4.5f));

    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.drawDashedLine ({ x (100), y (thr), x (100), 584 }, dash, 2, 1.8f);
    g.restoreState();

    const juce::Rectangle<float> dot (x (100) - 14, y (thr) - 14, 28, 28);   // indicador abierto/cerrado
    g.setColour (gateOpen ? red : dark);  g.fillEllipse (dot);
    g.setColour (juce::Colours::white);   g.drawEllipse (dot, 4.0f);

    auto badge = [&] (R r, const char* title, float v, juce::Colour c)
    {
        g.setColour (dark.withAlpha (0.9f)); g.fillRoundedRectangle (r.toFloat(), 12);
        g.setColour (c); g.drawRoundedRectangle (r.toFloat(), 12, 2);
        text (g, title, r.withHeight (38), 23);
        text (g, juce::String (v, 1) + " dB", r.withTrimmedTop (34), 28, c);
    };
    badge ({ 408, 211, 134, 74 }, "Threshold", thr, juce::Colour (0xffff3b40));
    badge ({ 1123, 211, 150, 74 }, "Range / Floor", range, amber);
}

void Panel::drawMeter (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff0a0808)); g.fillRect (meterBox);
    const float level[] = { levelL, juce::jmax (levelL, levelR), levelR };   // L, máx., R
    for (int col = 0; col < 3; ++col)
        for (int i = 0; i < 12; ++i)
        {
            const float db = -48.0f + 4.0f * (float) i;   // -48 .. -4 dB
            const auto c = i < 3 ? juce::Colour (0xff20d820) : i < 5 ? juce::Colour (0xff9ce010)
                         : i < 9 ? juce::Colour (0xfff5d010) : i < 11 ? juce::Colour (0xffff9010) : red;
            g.setColour (level[col] >= db ? c : c.withAlpha (0.14f));
            g.fillRect (1448 + col * 26, 820 - i * 10, 18, 8);
        }
    const R box (1431, 838, 102, 38);
    pill (g, box);
    const float peak = juce::jmax (levelL, levelR);
    text (g, peak <= -59.9f ? juce::String ("-inf dB") : juce::String (peak, 1) + " dB", box, 23);
}

void Panel::paint (juce::Graphics& g)
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImageAt (background, 0, 0);
    drawScope (g);
    drawMeter (g);

    const int preset = juce::jlimit (0, 8, proc.presetIndex());
    text (g, juce::String::fromUTF8 (names[preset]), nameBox, 26);

    const int sel = rowY[preset];
    g.setColour (juce::Colour (0xffb40a10)); g.fillRoundedRectangle (1323.0f, (float) sel - 19, 233.0f, 38.0f, 4.0f);
    g.drawImage (rows, 1323, sel - 16, 233, 32, 3, sel - 16 - 232, 233, 32);

    toggle (g, scBox, proc.value ("sc") > 0.5f);
    toggle (g, analyzerBox, proc.value ("analyzer") > 0.5f);
    toggle (g, lookBox, proc.value ("look") > 0.5f);

    auto combo = [&] (R r, const juce::String& s)
    {
        pill (g, r);
        text (g, s, r.withTrimmedRight (24), 22);
        juce::Path t; const float cx = (float) r.getRight() - 24, cy = (float) r.getCentreY();
        t.addTriangle (cx - 7, cy - 4, cx + 7, cy - 4, cx, cy + 6);
        g.setColour (juce::Colours::white); g.fillPath (t);
    };
    combo (typeBox, editingLpf ? "LPF" : "HPF");
    combo (rtaBox, juce::StringArray { "Fast", "Medium", "Slow" } [(int) proc.value ("rta")]);
    pill (g, freqBox);
    text (g, juce::String (juce::roundToInt (proc.value (filterId()))) + " Hz", freqBox, 22);

    if (proc.value ("power") < 0.5f)
    {
        g.setColour (juce::Colour (0xe0100c0c)); g.fillEllipse (powerBox.reduced (4).toFloat());
        g.setColour (juce::Colours::grey);
        g.drawEllipse (powerBox.reduced (12).toFloat(), 4);
        g.fillRect (powerBox.getCentreX() - 3, powerBox.getY() + 6, 6, 22);
        g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRect (R (8, 180, 1290, 700));
    }
}

void Panel::mouseDown (const juce::MouseEvent& e)
{
    const auto pos = e.getPosition();
    auto flip = [this] (const char* id) { proc.setValue (id, proc.value (id) > 0.5f ? 0.0f : 1.0f); };
    draggingFreq = false;

    if      (powerBox.contains (pos))    flip ("power");
    else if (scBox.contains (pos))       flip ("sc");
    else if (analyzerBox.contains (pos)) flip ("analyzer");
    else if (lookBox.contains (pos))     flip ("look");
    else if (saveBox.contains (pos))     choosePreset (true);
    else if (loadBox.contains (pos))     choosePreset (false);
    else if (settingsBox.contains (pos)) showSettings();
    else if (prevBox.contains (pos))     proc.applyPreset ((proc.presetIndex() + 8) % 9);
    else if (nextBox.contains (pos))     proc.applyPreset ((proc.presetIndex() + 1) % 9);
    else if (nameBox.contains (pos))
    {
        juce::PopupMenu m;
        for (int i = 0; i < 9; ++i) m.addItem (i + 1, juce::String::fromUTF8 (names[i]), true, i == proc.presetIndex());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [safe = SafePointer<Panel> (this)] (int r) { if (safe && r > 0) safe->proc.applyPreset (r - 1); });
    }
    else if (typeBox.contains (pos))     { editingLpf = ! editingLpf; repaint(); }
    else if (rtaBox.contains (pos))      proc.setValue ("rta", (float) (((int) proc.value ("rta") + 1) % 3));
    else if (freqBox.contains (pos))
    {
        draggingFreq = true; dragStart = proc.value (filterId());
        proc.apvts.getParameter (filterId())->beginChangeGesture();
    }
    else if (pos.x >= 1320 && pos.x <= 1560)
        for (int i = 0; i < 9; ++i)
            if (std::abs (pos.y - rowY[i]) <= 17) { proc.applyPreset (i); break; }
}

void Panel::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingFreq) return;
    auto* p = proc.apvts.getParameter (filterId());
    const float start = p->convertTo0to1 (dragStart);
    p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, start - (float) e.getDistanceFromDragStartY() / 250.0f));
}

void Panel::mouseUp (const juce::MouseEvent&)
{
    if (draggingFreq) proc.apvts.getParameter (filterId())->endChangeGesture();
    draggingFreq = false;
}

void Panel::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (freqBox.contains (e.getPosition()))
        proc.setValue (filterId(), proc.value (filterId()) * (w.deltaY > 0 ? 1.08f : 0.926f));
}

void Panel::choosePreset (bool saving)
{
    chooser = std::make_unique<juce::FileChooser> (saving ? "Guardar preset" : "Cargar preset",
                  GatePercProcessor::presetFolder().getChildFile (saving ? "Mi preset.gateperc" : ""), "*.gateperc");
    const int flags = juce::FileBrowserComponent::canSelectFiles
                    | (saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                              : juce::FileBrowserComponent::openMode);
    chooser->launchAsync (flags, [safe = SafePointer<Panel> (this), saving] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (safe == nullptr || f == juce::File()) return;
        const bool ok = saving ? safe->proc.savePreset (f.withFileExtension ("gateperc"))
                               : safe->proc.loadPreset (f);
        if (! ok)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Gate Perc",
                                                    "No se pudo completar la operacion con ese archivo.");
    });
}

void Panel::showSettings()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Tamano de la interfaz");
    for (int w : { 960, 1200, 1400, 1586 }) m.addItem (w, juce::String (w) + " px de ancho");
    m.addSeparator();
    m.addItem (1, "Restablecer valores iniciales");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
        [safe = SafePointer<Panel> (this)] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r == 1) { safe->proc.applyPreset (0); safe->proc.setValue ("look", 0); safe->proc.setValue ("rta", 0); }
            else if (auto* ed = safe->findParentComponentOfClass<juce::AudioProcessorEditor>())
                ed->setSize (r, juce::roundToInt (r * 992.0 / 1586.0));
        });
}

GatePercEditor::GatePercEditor (GatePercProcessor& p) : AudioProcessorEditor (p), proc (p), panel (p)
{
    addAndMakeVisible (panel);
    const int w = juce::jlimit (960, 1586, (int) proc.apvts.state.getProperty ("width", 1200));
    setResizable (true, true);
    setResizeLimits (960, 600, 1586, 992);
    getConstrainer()->setFixedAspectRatio (1586.0 / 992.0);
    setSize (w, juce::roundToInt (w * 992.0 / 1586.0));
}

void GatePercEditor::resized()
{
    panel.setTransform ({});
    panel.setBounds (0, 0, 1586, 992);
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / 1586.0f, (float) getHeight() / 992.0f));
    proc.apvts.state.setProperty ("width", getWidth(), nullptr);
}
