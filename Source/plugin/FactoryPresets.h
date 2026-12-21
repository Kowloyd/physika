// PHYSIKA - FactoryPresets.h
// Hand-designed factory bank. Each preset starts from the default state and lists only what it
// changes (parameter ID -> plain value) plus its modulation routings.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace physika
{
struct FactoryModRoute { int source; std::string destinationId; float depth; };

struct FactoryPreset
{
    std::string name, category;
    std::vector<std::pair<std::string, float>> values;
    std::vector<FactoryModRoute> mods;
};

const std::vector<FactoryPreset>& factoryPresets();
} // namespace physika
