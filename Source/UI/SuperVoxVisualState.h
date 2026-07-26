#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

namespace supervox::ui
{
enum class VisualStateFamily
{
    ordinaryButton,
    selection,
    toggle
};

struct VisualStateInput
{
    bool enabled = true;
    bool mouseOver = false;
    bool mouseButtonDown = false;
    bool active = false;
    bool keyboardFocus = false;
};

struct ResolvedVisualState
{
    std::string_view primaryState;
    bool focusOverlay = false;
};

struct StateFallbackChain
{
    std::array<std::string_view, 2> states {};
    std::size_t size = 0;
};

[[nodiscard]] ResolvedVisualState resolveVisualState(VisualStateFamily family,
                                                     const VisualStateInput& input) noexcept;

[[nodiscard]] StateFallbackChain getStateFallbackChain(std::string_view requestedState) noexcept;

template <typename ComponentType>
[[nodiscard]] VisualStateInput captureInteractiveState(const ComponentType& component,
                                                       bool selectedOrOn) noexcept
{
    return {
        component.isEnabled(),
        component.isMouseOver(true),
        component.isMouseButtonDown() && component.isMouseOver(true),
        selectedOrOn,
        component.hasKeyboardFocus(true)
    };
}

template <typename HasState>
[[nodiscard]] constexpr std::optional<std::string_view> findAvailableState(const StateFallbackChain& chain,
                                                                           HasState&& hasState)
{
    for (std::size_t index = 0; index < chain.size; ++index)
        if (hasState(chain.states[index]))
            return chain.states[index];

    return std::nullopt;
}
}
