// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "Types.h"

namespace zockwerk {

// Ein Klangerzeuger kennt nur seine Parameter, Trigger und Audio.
class ISoundModule
{
public:
    virtual ~ISoundModule() = default;
    virtual const ModuleInfo& info() const = 0;
    virtual std::span<const ParamInfo> params() const = 0;
    virtual void prepare(double sampleRate, int maxBlock) = 0;

    // Läuft im Audio-Thread: kein Speicher anfordern, keine Locks, kein Dateizugriff.
    // Ein Audioblock wird in Abschnitte von höchstens 32 Samples zerlegt. `values` gilt für den
    // ganzen Abschnitt, `events` für seinen Anfang. `in` ist leer, solange es keinen Live-Eingang gibt.
    virtual void process(AudioView in, AudioView out,
                         std::span<const float> values,
                         std::span<const TriggerEvent> events) noexcept = 0;
};

} // namespace zockwerk
