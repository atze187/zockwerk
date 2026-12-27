// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "Mapping.h"

#include <string_view>

namespace zockwerk {

struct Preset
{
    static constexpr int currentFormat = 1;

    std::string name;
    uint64_t seed = 1;

    std::string sceneId;
    int sceneVersion = 1;
    Config sceneConfig;

    std::string soundId;
    int soundVersion = 1;
    std::map<std::string, float> soundParams;

    std::map<std::string, std::vector<std::string>> input; // Aktion -> Tasten oder Achsen
    std::vector<Connection> mapping;
};

struct PresetResult
{
    std::optional<Preset> preset;
    std::string error; // nur gesetzt, wenn preset leer ist
};

PresetResult parsePreset(std::string_view json);
std::string writePreset(const Preset& preset);

} // namespace zockwerk
