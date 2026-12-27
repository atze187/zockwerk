// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "Scene.h"
#include "SoundModule.h"

#include <memory>
#include <vector>

namespace zockwerk {

using SceneFactory = std::unique_ptr<IScene> (*)();
using SoundFactory = std::unique_ptr<ISoundModule> (*)();

// CMake erzeugt die Definitionen aus den angemeldeten Modulen, siehe cmake/ZockwerkModules.cmake.
const std::vector<SceneFactory>& sceneFactories();
const std::vector<SoundFactory>& soundFactories();

} // namespace zockwerk

// Einmal pro Modul in einer .cpp-Datei. `name` ist der Name aus zockwerk_add_scene() oder zockwerk_add_sound().
#define ZOCKWERK_SCENE(name, Class) \
    std::unique_ptr<zockwerk::IScene> zockwerkCreateScene_##name() { return std::make_unique<Class>(); }

#define ZOCKWERK_SOUND(name, Class) \
    std::unique_ptr<zockwerk::ISoundModule> zockwerkCreateSound_##name() { return std::make_unique<Class>(); }
