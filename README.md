# Gate Perc - Digital Noise Gate for Drums & Percussion
By: Jezoar Martinez

## Obtener el VST3 sin instalar nada (GitHub)
1. Crea una cuenta en github.com y un repositorio nuevo.
2. Sube TODO el contenido de esta carpeta, incluida `.github` (es oculta).
   Lo mas seguro es usar GitHub Desktop.
3. Pestana Actions > "Compilar Gate Perc" (arranca solo; o pulsa Run workflow).
4. Al terminar en verde, descarga `GatePerc-Windows` (o `GatePerc-macOS`).

## Compilar en tu PC (Windows)
Instala Visual Studio 2022 ("Desarrollo para escritorio con C++"), CMake y Git.

    cmake -B build
    cmake --build build --config Release

Resultado: `build/GatePerc_artefacts/Release/VST3/Gate Perc.vst3`

## Instalar
Copia `Gate Perc.vst3` a `C:\Program Files\Common Files\VST3\`
(macOS: `~/Library/Audio/Plug-Ins/VST3/`; puede requerir firma o quitar la cuarentena).
- FL Studio: Options > Manage plugins > Find installed plugins.
- Ableton Live: Settings > Plug-Ins > activar VST3 > Rescan.

## Uso
- Perillas: arrastrar; Shift = ajuste fino; doble clic = valor inicial.
- Sidechain: clic en HPF/LPF cambia cual editas; arrastra la caja de Hz (o rueda).
  Ambos filtros actuan a la vez (HPF 20 Hz o LPF 20000 Hz = sin efecto).
- RTA: clic para pasar entre Fast / Medium / Slow.
- Save guarda un archivo .gateperc y lo deja tambien como "User Preset".
- Lookahead anade 5 ms de latencia, compensada por el DAW.
- El medidor va de -48 a -4 dB.

## Pruebas del motor
    g++ -std=c++17 -O2 Tests/test_dsp.cpp -o test && ./test

## Nota de licencia
JUCE tiene licencia propia (AGPLv3 o comercial): revisala antes de distribuir o vender.
