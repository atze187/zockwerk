# Eigenes Modul entwickeln

## Szene

1. `templates/scene` nach `scenes/meine_szene` kopieren.
2. In der Datei die ID in `info()` und den Namen in der letzten Zeile ändern: `ZOCKWERK_SCENE(meine_szene, MeineSzene)`.
3. In `scenes/CMakeLists.txt` ergänzen: `zockwerk_add_scene(meine_szene)`.
4. Bauen und `ctest` ausführen.

## Klangerzeuger

Genauso mit `templates/sound`, `sounds/`, `ZOCKWERK_SOUND` und `zockwerk_add_sound`.

## Aktionen und Tasten

Eine Szene meldet Aktionen wie `steer.x` samt Standardbelegung. Diese Namen sind möglich:

- Achsen: `leftx`, `lefty`, `rightx`, `righty`, `lefttrigger`, `righttrigger`, `dpadx`, `dpady`, `arrowx`, `arrowy`, `wasdx`, `wasdy`
- Tasten: `south`, `east`, `west`, `north`, `leftshoulder`, `rightshoulder`, `space`

## Regeln

- Veröffentlichte IDs von Signalen und Parametern nie umbenennen. Presets hängen daran.
- `step()` läuft 240-mal pro Sekunde. Zufall nur aus dem Seed in `reset()`, keine Uhrzeit.
- `process()` läuft im Audio-Thread: kein Speicher anfordern, keine Locks, kein Dateizugriff.
- `process()` bekommt höchstens 32 Samples. Werte gelten für den ganzen Abschnitt, Trigger für seinen Anfang.
- Module binden nur `zockwerk/...` ein, nie JUCE, SDL oder ein anderes Modul.

Die Tests prüfen für jedes angemeldete Modul eindeutige IDs, Wiederholbarkeit, gültige Samples und Speicheranforderungen.
