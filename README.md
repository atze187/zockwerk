# Zockwerk

Szenen steuern Klangerzeuger, ohne sie zu kennen. Nur das Mapping verbindet beide.

**Stand:** Spielbarer Prototyp mit zwei Szenen (8-Bit-Snake, Pong-Klon) und einem Klangerzeuger (Square Bass). Standalone und VST3 nutzen denselben Kern. Es fehlen noch der Mapping-Editor, die Host-Makros und die Auswahl, welche Plugin-Instanz das Gamepad bekommt.

## Spielen

Preset wählen, auf **Start** klicken, steuern. Der Ton beginnt erst nach dem Start.

| Szene | Gamepad | Tastatur |
| --- | --- | --- |
| Snake | Linker Stick oder Steuerkreuz lenkt, untere Taste beschleunigt | Pfeiltasten, Leertaste |
| Pong | Linker Stick oder Steuerkreuz bewegt den linken Schläger | W und S |

Den rechten Pong-Schläger spielt der Computer. Mit `"opponent": "stick"` im Preset übernimmt ihn der rechte Stick.

## CPU-Anzeige

Unten im Fenster stehen zwei Anzeigen, eine für den Klangerzeuger und eine für die Szene. Sie zeigen, wie viel der verfügbaren Rechenzeit das Modul selbst verbraucht: der Balken den Durchschnitt, der Strich und „max“ den schlechtesten Einzelwert der letzten halben Sekunde. Bei 100 % reicht die Zeit nicht mehr. Mapping, JUCE und das Zeichnen des Fensters sind nicht enthalten.

## Bauen unter Windows

Voraussetzungen: Git, CMake ab 3.24 und Visual Studio 2022 oder neuer mit „Desktopentwicklung mit C++“. JUCE, SDL3, Catch2 und nlohmann/json lädt CMake beim ersten Mal selbst.

```
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Das Ergebnis liegt in `build/app/Zockwerk_artefacts/Release/`:

- `Standalone/Zockwerk.exe` startet direkt.
- `VST3/Zockwerk.vst3` ist ein Ordner. Kopiere ihn ganz nach `C:\Program Files\Common Files\VST3` (braucht Administratorrechte) und lass Ableton Live die Plug-ins neu einlesen.

Nur Kern und Tests, ohne JUCE: `cmake -S . -B build-core -DZOCKWERK_BUILD_APP=OFF`

## Ordner

| Ordner | Inhalt |
| --- | --- |
| `core/` | Signale, Mapping, Presets, Modulliste. Ohne JUCE und SDL. |
| `scenes/`, `sounds/` | Module, je ein Ordner |
| `templates/` | Vorlagen zum Kopieren, siehe [docs/module.md](docs/module.md) |
| `input/` | Gamepad-Abfrage mit SDL3 |
| `app/` | Standalone-App und VST3 |
| `presets/` | Snake Bass und Pong Bass |
| `tests/` | Tests für den Kern und für jedes Modul |

## Lizenz

AGPL-3.0-or-later, siehe [LICENSE](LICENSE). JUCE wird unter seiner AGPLv3-Option genutzt.
