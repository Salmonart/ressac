# Ressac

Plugin VST3 de *reverse reverb* / riser pour Cubase (Windows 64 bits), inspiré du principe d'AtmosRiser.

- Capture d'un son (ou chargement d'un fichier), réverb inversée interne
- Mode Voix (dé-esseur actif) ou Instrument (dé-esseur contourné), avec un préréglage pour chaque
- Effets : balayage de filtre, shimmer, pulsation synchronisée au tempo (1/4 à 1/32, profondeur réglable, durée verrouillée à 1/2 mesure), montée de ton, saturation
- Durée calée sur le tempo de l'hôte, préréglages d'usine et utilisateur
- Écoute comparée Avant (source seule) / Après (montée + source)
- Glisser-déposer du rendu WAV 24 bits vers la timeline

## Compilation (Windows x64 depuis Linux, llvm-mingw)

Prérequis : [llvm-mingw](https://github.com/mstorsjo/llvm-mingw), CMake, Ninja, [JUCE 7.0.12](https://github.com/juce-framework/JUCE).
Indiquez le dossier de llvm-mingw dans la variable d'environnement `LLVM_MINGW`, et placez JUCE dans `../JUCE` (ou passez `-DJUCE_DIR=...`).

    cmake -S . -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-toolchain.cmake
    ninja -C build-win

JUCE 7.0.12 demande deux retouches avec ce compilateur : supprimer le constructeur à gabarit
`AudioPluginInstance (const short channelLayoutList[numLayouts][2])` dans
`juce_AudioPluginInstance.h`, et inclure `<type_traits>` (fait par `JucePluginDefines.h`).

Le moteur audio (`Source/RiserEngine.h`) n'a aucune dépendance ; `test/t.cpp` le teste en natif :
`clang++ -std=c++17 -O2 test/t.cpp -o t && ./t`

## Licence

GPLv3 (JUCE est utilisé sous sa licence GPLv3). Voir `LICENSE`.
