#pragma once

namespace supervox::core
{
enum class SpecialFxType
{
    none = 0,
    telephone = 1
};

inline bool isReleasedV2SpecialFxType(SpecialFxType type) noexcept
{
    return type == SpecialFxType::none || type == SpecialFxType::telephone;
}

inline SpecialFxType sanitizeReleasedV2SpecialFxType(SpecialFxType type) noexcept
{
    return type == SpecialFxType::telephone ? SpecialFxType::telephone : SpecialFxType::none;
}

enum class PresetCategory
{
    normal = 0,
    specialFx = 1
};

enum class PresetUiColorHint
{
    normal = 0
};
} // namespace supervox::core
