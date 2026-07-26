#include "SuperVoxVisualState.h"

namespace supervox::ui
{
namespace
{
[[nodiscard]] constexpr bool focusIsVisible(const VisualStateInput& input) noexcept
{
    return input.enabled && input.keyboardFocus;
}

[[nodiscard]] constexpr ResolvedVisualState resolveOrdinary(const VisualStateInput& input) noexcept
{
    if (!input.enabled)
        return { "disabled", false };
    if (input.mouseButtonDown)
        return { "pressed", focusIsVisible(input) };
    if (input.mouseOver)
        return { "hover", focusIsVisible(input) };
    return { "idle", focusIsVisible(input) };
}

[[nodiscard]] constexpr ResolvedVisualState resolveSelection(const VisualStateInput& input) noexcept
{
    if (!input.enabled)
        return { "disabled", false };
    if (input.mouseButtonDown)
        return { input.active ? "selectedPressed" : "pressed", focusIsVisible(input) };
    if (input.active && input.mouseOver)
        return { "selectedHover", focusIsVisible(input) };
    if (input.active)
        return { "selected", focusIsVisible(input) };
    if (input.mouseOver)
        return { "hover", focusIsVisible(input) };
    return { "idle", focusIsVisible(input) };
}

[[nodiscard]] constexpr ResolvedVisualState resolveToggle(const VisualStateInput& input) noexcept
{
    if (!input.enabled)
        return { "disabled", false };
    if (input.mouseButtonDown)
        return { input.active ? "onPressed" : "offPressed", focusIsVisible(input) };
    if (input.active && input.mouseOver)
        return { "onHover", focusIsVisible(input) };
    if (input.active)
        return { "on", focusIsVisible(input) };
    if (input.mouseOver)
        return { "offHover", focusIsVisible(input) };
    return { "off", focusIsVisible(input) };
}

[[nodiscard]] constexpr StateFallbackChain fallbackFor(std::string_view requestedState) noexcept
{
    if (requestedState == "selectedPressed" || requestedState == "selectedHover")
        return { { requestedState, "selected" }, 2 };
    if (requestedState == "onPressed" || requestedState == "onHover")
        return { { requestedState, "on" }, 2 };
    if (requestedState == "offPressed" || requestedState == "offHover")
        return { { requestedState, "off" }, 2 };
    if (requestedState == "pressed" || requestedState == "hover" || requestedState == "disabled")
        return { { requestedState, "idle" }, 2 };
    return { { requestedState, {} }, 1 };
}

static_assert(resolveOrdinary({ false, true, true, true, true }).primaryState == "disabled");
static_assert(!resolveOrdinary({ false, true, true, true, true }).focusOverlay);
static_assert(resolveOrdinary({ true, true, true, false, false }).primaryState == "pressed");
static_assert(resolveSelection({ true, true, false, true, false }).primaryState == "selectedHover");
static_assert(resolveSelection({ true, true, true, true, false }).primaryState == "selectedPressed");
static_assert(resolveToggle({ true, false, false, true, false }).primaryState == "on");
static_assert(resolveToggle({ true, false, true, false, false }).primaryState == "offPressed");
static_assert(resolveToggle({ true, false, false, false, false }).primaryState == "off");
static_assert(resolveToggle({ true, false, false, true, true }).focusOverlay);
static_assert(!resolveToggle({ false, false, false, true, true }).focusOverlay);
static_assert(fallbackFor("selectedPressed").states[1] == "selected");
static_assert(fallbackFor("onHover").states[1] == "on");
static_assert(fallbackFor("hover").states[1] == "idle");
static_assert(fallbackFor("selected").size == 1);
static_assert(!findAvailableState(fallbackFor("hover"), [] (std::string_view) { return false; }).has_value());
static_assert(findAvailableState(fallbackFor("hover"), [] (std::string_view state) { return state == "idle"; }).value() == "idle");
static_assert(static_cast<int>(VisualStateFamily::toggle) == 2); // Decorative visuals are intentionally unsupported.
}

ResolvedVisualState resolveVisualState(VisualStateFamily family,
                                       const VisualStateInput& input) noexcept
{
    switch (family)
    {
        case VisualStateFamily::ordinaryButton: return resolveOrdinary(input);
        case VisualStateFamily::selection:      return resolveSelection(input);
        case VisualStateFamily::toggle:         return resolveToggle(input);
    }

    return { "idle", false };
}

StateFallbackChain getStateFallbackChain(std::string_view requestedState) noexcept
{
    return fallbackFor(requestedState);
}
}
