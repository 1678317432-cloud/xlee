#pragma once

namespace supervox::core
{
enum class SpecialFxType
{
    none = 0,
    telephone = 1,
    robot = 2,
    electric = 3,
    monster = 4,
    minion = 5,
    funhouse = 6
};

enum class PresetCategory
{
    normal = 0,
    specialFx = 1
};

enum class PresetUiColorHint
{
    normal = 0,
    red = 1
};
} // namespace supervox::core
