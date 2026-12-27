// SPDX-License-Identifier: AGPL-3.0-or-later
#include "zockwerk/Preset.h"

#include <nlohmann/json.hpp>

#include <charconv>
#include <cmath>
#include <stdexcept>

namespace zockwerk {

namespace {

using Json = nlohmann::ordered_json;

// Floats als kürzeste Dezimalzahl schreiben: 0.7 statt 0.699999988079071.
double tidy(float value)
{
    char text[32];
    const auto end = std::to_chars(text, text + sizeof(text), value).ptr;
    return Json::parse(text, end).get<double>();
}

float number(const Json& j)
{
    const auto value = j.get<float>();
    if (! std::isfinite(value))
        throw std::runtime_error("Zahl außerhalb des gültigen Bereichs");
    return value;
}

template <typename Enum>
struct Names { Enum value; const char* name; };

constexpr Names<Mode> modes[] { { Mode::Replace, "replace" }, { Mode::Add, "add" } };
constexpr Names<Curve> curves[] { { Curve::Linear, "linear" }, { Curve::Exponential, "exp" }, { Curve::Logarithmic, "log" } };

template <typename Enum, size_t N>
Enum fromName(const Names<Enum> (&names)[N], const std::string& text)
{
    for (const auto& n : names)
        if (text == n.name)
            return n.value;
    throw std::runtime_error("Unbekannter Wert: " + text);
}

template <typename Enum, size_t N>
const char* toName(const Names<Enum> (&names)[N], Enum value)
{
    for (const auto& n : names)
        if (value == n.value)
            return n.name;
    return names[0].name;
}

Connection readConnection(const Json& j)
{
    Connection c;
    c.from = j.at("from").get<std::string>();
    c.to = j.at("to").get<std::string>();
    c.mode = fromName(modes, j.value("mode", "replace"));
    c.invert = j.value("invert", false);
    c.curve = fromName(curves, j.value("curve", "linear"));
    c.holdOn = j.value("holdOn", "");
    if (j.contains("smoothMs"))
        c.smoothMs = number(j.at("smoothMs"));
    if (c.smoothMs < 0.0f)
        throw std::runtime_error("smoothMs darf nicht negativ sein");
    if (j.contains("range"))
    {
        const auto& r = j.at("range");
        if (! r.is_array() || r.size() != 2)
            throw std::runtime_error("range braucht genau zwei Zahlen");
        c.range = Range { number(r[0]), number(r[1]) };
    }
    if (j.contains("quantize"))
    {
        const auto& q = j.at("quantize");
        c.quantize = Quantize { q.at("root").get<std::string>(), q.at("scale").get<std::string>() };
    }
    return c;
}

Json writeConnection(const Connection& c)
{
    Json j { { "from", c.from }, { "to", c.to }, { "mode", toName(modes, c.mode) } };
    if (c.invert) j["invert"] = true;
    if (c.curve != Curve::Linear) j["curve"] = toName(curves, c.curve);
    if (! c.holdOn.empty()) j["holdOn"] = c.holdOn;
    if (c.smoothMs > 0.0f) j["smoothMs"] = tidy(c.smoothMs);
    if (c.range) j["range"] = Json::array({ tidy(c.range->min), tidy(c.range->max) });
    if (c.quantize) j["quantize"] = Json { { "root", c.quantize->root }, { "scale", c.quantize->scale } };
    return j;
}

} // namespace

PresetResult parsePreset(std::string_view text)
{
    try
    {
        const auto j = Json::parse(text);
        const auto format = j.at("formatVersion").get<int>();
        if (format < 1 || format > Preset::currentFormat)
            return { std::nullopt, "Preset-Format " + std::to_string(format) + " wird nicht unterstützt" };

        Preset p;
        p.name = j.at("name").get<std::string>();
        p.seed = j.value("seed", uint64_t { 1 });

        const auto& scene = j.at("scene");
        p.sceneId = scene.at("id").get<std::string>();
        p.sceneVersion = scene.value("version", 1);
        if (scene.contains("config"))
            for (const auto& [key, value] : scene.at("config").items())
            {
                if (value.is_boolean()) p.sceneConfig.values[key] = value.get<bool>();
                else if (value.is_number()) p.sceneConfig.values[key] = value.get<double>();
                else if (value.is_string()) p.sceneConfig.values[key] = value.get<std::string>();
                else throw std::runtime_error("config." + key + ": nur Zahl, Text oder true/false erlaubt");
            }

        const auto& sound = j.at("sound");
        p.soundId = sound.at("id").get<std::string>();
        p.soundVersion = sound.value("version", 1);
        if (sound.contains("params"))
            for (const auto& [key, value] : sound.at("params").items())
                p.soundParams[key] = number(value);

        if (j.contains("input"))
            for (const auto& [key, value] : j.at("input").items())
                p.input[key] = value.get<std::vector<std::string>>();

        for (const auto& c : j.at("mapping"))
            p.mapping.push_back(readConnection(c));

        return { std::move(p), {} };
    }
    catch (const std::exception& e)
    {
        return { std::nullopt, std::string("Preset nicht lesbar: ") + e.what() };
    }
}

std::string writePreset(const Preset& p)
{
    auto config = Json::object();
    for (const auto& [key, value] : p.sceneConfig.values)
        std::visit([&, &k = key](const auto& v) { config[k] = v; }, value);

    auto params = Json::object();
    for (const auto& [key, value] : p.soundParams)
        params[key] = tidy(value);

    auto input = Json::object();
    for (const auto& [key, value] : p.input)
        input[key] = value;

    auto mapping = Json::array();
    for (const auto& c : p.mapping)
        mapping.push_back(writeConnection(c));

    const Json j {
        { "formatVersion", Preset::currentFormat },
        { "name", p.name },
        { "seed", p.seed },
        { "scene", Json { { "id", p.sceneId }, { "version", p.sceneVersion }, { "config", config } } },
        { "sound", Json { { "id", p.soundId }, { "version", p.soundVersion }, { "params", params } } },
        { "input", input },
        { "mapping", mapping }
    };
    return j.dump(2) + "\n";
}

} // namespace zockwerk
