// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <variant>
#include <vector>

namespace zockwerk {

enum class SignalKind { Continuous, Event, State };
enum class ParamKind { Continuous, Trigger, Gate };
enum class ActionKind { Axis, Button };

struct ModuleInfo
{
    std::string id, name, author, license;
    int version = 1;
};

struct ActionInfo
{
    std::string id;
    ActionKind kind = ActionKind::Axis;
    std::vector<std::string> defaultBindings; // Namen aus zockwerk/Input.h
};

struct SignalInfo
{
    std::string id;
    SignalKind kind = SignalKind::Continuous;
    float min = 0.0f, max = 1.0f;
};

struct ParamInfo
{
    std::string id;
    ParamKind kind = ParamKind::Continuous;
    float min = 0.0f, max = 1.0f, def = 0.0f;
    std::string unit;
};

// Eine Wertänderung oder ein Ereignis einer Szene. `signal` ist der Index in IScene::signals().
struct SignalEvent
{
    uint16_t signal = 0;
    float value = 0.0f;
    int64_t timeNs = 0;
};

// Trigger oder Gate-Wechsel. Gilt immer für den Anfang des Abschnitts, der an
// ISoundModule::process() übergeben wird. `param` ist der Index in ISoundModule::params().
struct TriggerEvent
{
    uint16_t param = 0;
    float value = 0.0f;
};

// Szenen-Einstellungen aus dem Preset, etwa "stepsPerSecond": 8.
class Config
{
public:
    using Value = std::variant<bool, double, std::string>;

    std::map<std::string, Value> values;

    double number(const std::string& key, double fallback) const { return get(key, fallback); }
    bool flag(const std::string& key, bool fallback) const { return get(key, fallback); }
    std::string text(const std::string& key, std::string fallback) const { return get(key, std::move(fallback)); }

private:
    template <typename T>
    T get(const std::string& key, T fallback) const
    {
        if (const auto it = values.find(key); it != values.end())
            if (const auto* v = std::get_if<T>(&it->second))
                return *v;
        return fallback;
    }
};

// Nicht besitzende Sicht auf Audiokanäle.
struct AudioView
{
    float* const* channels = nullptr;
    int numChannels = 0;
    int numSamples = 0;
};

} // namespace zockwerk
