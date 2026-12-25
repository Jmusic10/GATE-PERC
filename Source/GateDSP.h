// Motor del noise gate: C++ puro, sin JUCE, para poder probarlo por separado.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace gp
{
constexpr double kPi = 3.14159265358979323846;
constexpr float  kLookaheadMs = 5.0f;

struct Params
{
    float thresholdDb = -32, rangeDb = -15, holdMs = 20, hysteresisDb = 6;
    float attackMs = 1, releaseMs = 120, hpfHz = 120, lpfHz = 20000;
    bool sidechain = true, lookahead = false, active = true;
};

inline float dbToGain (float db)  { return std::pow (10.0f, db / 20.0f); }
inline float gainToDb (float g)   { return 20.0f * std::log10 (std::max (g, 1.0e-6f)); }

struct Biquad   // Butterworth 12 dB/oct
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void set (bool highPass, double hz, double fs)
    {
        hz = std::min (std::max (hz, 10.0), fs * 0.45);
        const double w = 2.0 * kPi * hz / fs, c = std::cos (w);
        const double alpha = std::sin (w) / std::sqrt (2.0), a0 = 1.0 + alpha;
        b1 = (highPass ? -(1.0 + c) : (1.0 - c)) / a0;
        b0 = b2 = std::abs (b1) * 0.5;
        a1 = -2.0 * c / a0;
        a2 = (1.0 - alpha) / a0;
    }
    float process (float x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }
    void reset() { z1 = z2 = 0; }
};

struct Frame { float inPeak, detector, gain; bool open; };

class Gate
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        lookSamples = (int) std::lround (fs * kLookaheadMs / 1000.0);
        for (auto& d : delay) d.assign ((size_t) lookSamples + 1, 0.0f);
        detectorDecay = coef (15.0f);
        setParams (p);
        reset();
    }

    void reset()
    {
        for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0f);
        for (int c = 0; c < 2; ++c) { hp[c].reset(); lp[c].reset(); }
        env = 0; holdLeft = 0; open = false; writePos = 0;
        gain = p.active ? dbToGain (p.rangeDb) : 1.0f;
    }

    void setParams (const Params& n)
    {
        p = n;
        for (int c = 0; c < 2; ++c) { hp[c].set (true, p.hpfHz, fs); lp[c].set (false, p.lpfHz, fs); }
        openLevel  = dbToGain (p.thresholdDb);
        closeLevel = dbToGain (p.thresholdDb - p.hysteresisDb);
        floorGain  = dbToGain (p.rangeDb);
        attackCoef  = coef (p.attackMs);
        releaseCoef = coef (p.releaseMs);
        // con lookahead la señal llega tarde: el Hold se alarga lo mismo
        holdSamples = (int) std::lround (fs * p.holdMs / 1000.0) + (p.lookahead ? lookSamples : 0);
    }

    int latencySamples() const { return p.lookahead ? lookSamples : 0; }

    // Procesa una muestra estéreo (en mono, pasar r == nullptr).
    Frame process (float& l, float* r)
    {
        const int channels = r != nullptr ? 2 : 1;
        const float in[2] = { l, r != nullptr ? *r : 0.0f };
        float key = 0, inPeak = 0;

        for (int c = 0; c < channels; ++c)
        {
            inPeak = std::max (inPeak, std::abs (in[c]));
            float s = in[c];
            if (p.sidechain)
            {
                if (p.hpfHz > 20.5f)    s = hp[c].process (s);
                if (p.lpfHz < 19999.0f) s = lp[c].process (s);
            }
            key = std::max (key, std::abs (s));   // detección estéreo enlazada
        }

        env = std::max (key, env * detectorDecay);
        if (env < 1.0e-9f) env = 0;

        if (env >= openLevel)                { open = true; holdLeft = holdSamples; }
        else if (open && env >= closeLevel)  { holdLeft = holdSamples; }
        else if (open)                       { if (holdLeft > 0) --holdLeft; else open = false; }

        const float target = (! p.active || open) ? 1.0f : floorGain;
        const float k = target > gain ? attackCoef : releaseCoef;
        gain = target + (gain - target) * k;

        const int size = (int) delay[0].size();
        const int readPos = (writePos + size - latencySamples()) % size;
        for (int c = 0; c < channels; ++c)
        {
            delay[c][(size_t) writePos] = in[c];
            const float out = delay[c][(size_t) readPos] * gain;
            if (c == 0) l = out; else *r = out;
        }
        writePos = (writePos + 1) % size;
        return { inPeak, env, gain, open };
    }

private:
    // tiempo 10-90 % de la transición
    float coef (float ms) const { return (float) std::exp (-2.2 / (std::max (0.05f, ms) * 0.001 * fs)); }

    Params p;
    double fs = 44100;
    Biquad hp[2], lp[2];
    std::vector<float> delay[2] { std::vector<float> (1), std::vector<float> (1) };
    int lookSamples = 0, writePos = 0, holdSamples = 0, holdLeft = 0;
    float env = 0, gain = 1, detectorDecay = 0, openLevel = 0, closeLevel = 0,
          floorGain = 0, attackCoef = 0, releaseCoef = 0;
    bool open = false;
};
}
