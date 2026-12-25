#include "../Source/GateDSP.h"
#include <cstdio>
using namespace gp;
static int fails = 0;
static void check (bool ok, const char* name) { std::printf ("%s  %s\n", ok ? "OK   " : "FALLA", name); if (! ok) ++fails; }
constexpr double FS = 48000;

// seno de amplitud dB durante ms; devuelve pico de salida en el último tramo
static float run (Gate& g, float db, double ms, double hz = 1000, bool stereo = true)
{
    static long n = 0; float peak = 0; const long len = (long) (FS * ms / 1000);
    for (long i = 0; i < len; ++i, ++n)
    {
        float l = db < -200 ? 0.0f : dbToGain (db) * (float) std::sin (2 * kPi * hz * n / FS), r = l;
        g.process (l, stereo ? &r : nullptr);
        if (i > len - 1000) peak = std::max (peak, std::abs (l));
    }
    return peak;
}
static Gate make (Params p) { Gate g; g.setParams (p); g.prepare (FS); return g; }
static bool isOpen (Gate& g) { float l = 0, r = 0; return g.process (l, &r).open; }

int main()
{
    Params p; p.sidechain = false;
    { auto g = make (p); check (std::abs (gainToDb (run (g, -50, 300)) - (-65)) < 0.5f, "cerrado: atenua exactamente el Range"); }
    { auto g = make (p); check (std::abs (gainToDb (run (g, -10, 300)) - (-10)) < 0.2f, "abierto: ganancia unidad"); }
    { auto g = make (p); run (g, -10, 100); run (g, -35, 500); check (isOpen (g), "histeresis: sigue abierto entre -38 y -32"); }
    { auto g = make (p); run (g, -35, 500); check (! isOpen (g), "histeresis: no abre por debajo del umbral"); }
    { Params q = p; q.holdMs = 500; auto g = make (q); run (g, -10, 100); run (g, -300, 400); check (isOpen (g), "hold: abierto a los 400 ms");
      run (g, -300, 300); check (! isOpen (g), "hold: cerrado despues"); }
    { Params q = p; q.sidechain = true; q.hpfHz = 1000; auto g = make (q); run (g, -20, 300, 60); check (! isOpen (g), "HPF: ignora 60 Hz");
      run (g, -20, 100, 3000); check (isOpen (g), "HPF: responde a 3 kHz"); }
    { Params q = p; q.sidechain = true; q.hpfHz = 20; q.lpfHz = 200; auto g = make (q); run (g, -20, 300, 8000); check (! isOpen (g), "LPF: ignora 8 kHz"); }
    { Params q = p; q.lookahead = true; q.rangeDb = 0; auto g = make (q); int at = -1;
      for (int i = 0; i < 1000; ++i) { float l = i == 0 ? 1.0f : 0.0f; g.process (l, nullptr); if (at < 0 && l > 0.5f) at = i; }
      check (at == g.latencySamples() && at == 240, "lookahead: latencia real de 5 ms"); }
    { Params q = p; q.active = false; q.rangeDb = -80; auto g = make (q); check (std::abs (gainToDb (run (g, -60, 200)) + 60) < 0.2f, "power off: sin atenuacion"); }
    { Params q = p; q.rangeDb = -80; q.releaseMs = 5; q.holdMs = 0; q.hysteresisDb = 0; auto g = make (q);
      run (g, -10, 100, 100); check (isOpen (g), "bajo 100 Hz sin hold: detector estable"); }
    std::printf ("\n%d fallos\n", fails); return fails;
}
