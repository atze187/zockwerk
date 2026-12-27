// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "Types.h"

#include <optional>
#include <vector>

namespace zockwerk {

enum class Mode { Replace, Add };
enum class Curve { Linear, Exponential, Logarithmic };

struct Range { float min = 0.0f, max = 1.0f; };

struct Quantize
{
    std::string root = "C";
    std::string scale = "chromatic";
};

// Eine Verbindung, wie sie im Preset steht und im Editor bearbeitet wird.
struct Connection
{
    std::string from, to;
    Mode mode = Mode::Replace;
    bool invert = false;
    Curve curve = Curve::Linear;
    std::string holdOn;              // leer: kein Hold
    float smoothMs = 0.0f;           // Zeit bis 63 % des Sprungs
    std::optional<Range> range;      // leer: ganzer Bereich des Ziels
    std::optional<Quantize> quantize;
};

struct MappingIssue
{
    int connection = -1;             // Index der Verbindung, -1: betrifft einen Klangparameter
    std::string message;
};

// Übersetzte, unveränderliche Form für den Audio-Thread: Indizes statt Texte.
struct MappingPlan
{
    struct Entry
    {
        uint16_t signal = 0, param = 0;
        int hold = -1;               // Index des Hold-Ereignisses
        Mode mode = Mode::Replace;
        ParamKind target = ParamKind::Continuous;
        Curve curve = Curve::Linear;
        bool invert = false;
        float signalMin = 0, signalScale = 1;
        float smoothSeconds = 0;
        float curveBase = 32;
        Range range;
        std::vector<float> notes;    // erlaubte Noten, aufsteigend; leer: kein Quantize
    };

    std::vector<SignalInfo> signals;
    std::vector<ParamInfo> params;
    std::vector<float> baseValues;
    std::vector<Entry> entries;
};

struct CompiledMapping
{
    MappingPlan plan;
    std::vector<MappingIssue> issues; // fehlerhafte Verbindungen werden übersprungen, nicht gelöscht
};

bool canConnect(SignalKind from, ParamKind to) noexcept;

CompiledMapping compileMapping(std::span<const Connection> connections,
                               const std::map<std::string, float>& paramValues,
                               std::span<const SignalInfo> signals,
                               std::span<const ParamInfo> params);

// Einzelne Stufen der Kette, Ein- und Ausgabe 0 bis 1.
float applyCurve(Curve curve, float x, float base) noexcept;

// Alle Noten einer Tonleiter in einem Bereich. nullopt bei unbekanntem Grundton oder Skalennamen.
std::optional<std::vector<float>> notesInScale(const Quantize& quantize, Range range);
float nearestNote(std::span<const float> notes, float value) noexcept;

} // namespace zockwerk
