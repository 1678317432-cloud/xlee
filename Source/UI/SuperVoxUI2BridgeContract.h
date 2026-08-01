#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace supervox::ui2
{
using RoutingPermutation = std::array<int, 5>;

enum class TubeMode
{
    tubeMic,
    tubeCrush,
};

struct TubePair
{
    bool mic = false;
    bool crush = false;
};

constexpr TubePair tubePairForMode(TubeMode mode) noexcept
{
    return mode == TubeMode::tubeMic ? TubePair { true, false }
                                     : TubePair { false, true };
}

inline std::optional<RoutingPermutation>
validateRoutingPermutation(const std::array<double, 5>& values) noexcept
{
    RoutingPermutation result {};
    std::array<bool, 5> seen {};

    for (std::size_t i = 0; i < values.size(); ++i)
    {
        const auto value = values[i];
        if (! std::isfinite(value) || std::floor(value) != value)
            return std::nullopt;

        const auto index = static_cast<int>(value);
        if (index < 0 || index >= static_cast<int>(seen.size())
            || seen[static_cast<std::size_t>(index)])
            return std::nullopt;

        result[i] = index;
        seen[static_cast<std::size_t>(index)] = true;
    }

    return result;
}

constexpr int compatibilityRoutingOrder(const RoutingPermutation& order) noexcept
{
    auto eqPosition = 0;
    auto compressorPosition = 0;
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        if (order[i] == 0)
            eqPosition = static_cast<int>(i);
        else if (order[i] == 1)
            compressorPosition = static_cast<int>(i);
    }
    return compressorPosition < eqPosition ? 1 : 0;
}

class GestureSequenceGuard
{
public:
    bool accept(std::uint64_t sequence) noexcept
    {
        if (hasSequence && sequence <= lastSequence)
            return false;
        lastSequence = sequence;
        hasSequence = true;
        return true;
    }

    std::uint64_t getLastSequence() const noexcept { return lastSequence; }

private:
    std::uint64_t lastSequence = 0;
    bool hasSequence = false;
};

class LatestGestureValueBuffer
{
public:
    bool store(double normalisedValue) noexcept
    {
        if (! std::isfinite(normalisedValue))
            return false;
        pendingValue = static_cast<float>(
            std::clamp(normalisedValue, 0.0, 1.0));
        return true;
    }

    std::optional<float> take() noexcept
    {
        const auto latest = pendingValue;
        pendingValue.reset();
        return latest;
    }

    void clear() noexcept { pendingValue.reset(); }

private:
    std::optional<float> pendingValue;
};

class TapTempoTracker
{
public:
    std::optional<float> tap(double nowMs) noexcept
    {
        std::optional<float> measuredBpm;
        if (lastTapMs > 0.0)
        {
            const auto intervalMs = nowMs - lastTapMs;
            if (intervalMs > 220.0 && intervalMs < 2000.0)
            {
                measuredBpm = static_cast<float>(60000.0 / intervalMs);
                measuredBpm = std::clamp(*measuredBpm, 30.0f, 300.0f);
            }
        }

        lastTapMs = nowMs;
        return measuredBpm;
    }

private:
    double lastTapMs = 0.0;
};
} // namespace supervox::ui2
