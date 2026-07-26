#pragma once

#include "Generated/GeneratedUILayout.h"

#include <juce_graphics/juce_graphics.h>

#include <optional>
#include <string_view>

namespace supervox::ui
{
class SuperVoxUILayoutAdapter final
{
public:
    enum class BoundsKind
    {
        bounds,
        visual,
        interaction,
        text
    };

    explicit SuperVoxUILayoutAdapter(juce::Rectangle<int> editorBounds) noexcept
        : editorArea(editorBounds)
    {
        if (editorArea.getWidth() <= 0 || editorArea.getHeight() <= 0
            || generated::designWidth != 1920 || generated::designHeight != 1080)
            return;

        uniformScale = juce::jmin(editorArea.getWidth() / static_cast<float>(generated::designWidth),
                                  editorArea.getHeight() / static_cast<float>(generated::designHeight));
        contentWidth = static_cast<float>(generated::designWidth) * uniformScale;
        contentHeight = static_cast<float>(generated::designHeight) * uniformScale;
        offsetX = static_cast<float>(editorArea.getX())
                + (static_cast<float>(editorArea.getWidth()) - contentWidth) * 0.5f;
        offsetY = static_cast<float>(editorArea.getY())
                + (static_cast<float>(editorArea.getHeight()) - contentHeight) * 0.5f;
        valid = uniformScale > 0.0f && hasCompleteMainLayout();
    }

    [[nodiscard]] bool isValid() const noexcept { return valid; }
    [[nodiscard]] float getScale() const noexcept { return uniformScale; }
    [[nodiscard]] float getOffsetX() const noexcept { return offsetX; }
    [[nodiscard]] float getOffsetY() const noexcept { return offsetY; }

    [[nodiscard]] juce::Rectangle<int> getContentBounds() const noexcept
    {
        return toEditorRect({ 0, 0, generated::designWidth, generated::designHeight });
    }

    [[nodiscard]] juce::Rectangle<int> toEditorRect(juce::Rectangle<int> designRect) const noexcept
    {
        if (!valid)
            return {};

        return { juce::roundToInt(offsetX + static_cast<float>(designRect.getX()) * uniformScale),
                 juce::roundToInt(offsetY + static_cast<float>(designRect.getY()) * uniformScale),
                 juce::roundToInt(static_cast<float>(designRect.getWidth()) * uniformScale),
                 juce::roundToInt(static_cast<float>(designRect.getHeight()) * uniformScale) };
    }

    [[nodiscard]] juce::Point<float> toEditorPoint(juce::Point<float> designPoint) const noexcept
    {
        return valid ? juce::Point<float> { offsetX + designPoint.x * uniformScale,
                                            offsetY + designPoint.y * uniformScale }
                     : juce::Point<float> {};
    }

    [[nodiscard]] std::optional<juce::Rectangle<int>> getRegionBounds(std::string_view regionId) const noexcept
    {
        if (!valid)
            return std::nullopt;

        for (const auto& region : generated::uiRegions)
            if (std::string_view(region.regionId) == regionId && region.bounds.valid)
                return toEditorRect(toRectangle(region.bounds));

        return std::nullopt;
    }

    [[nodiscard]] std::optional<juce::Rectangle<int>> getComponentBounds(std::string_view componentId,
                                                                          BoundsKind kind) const noexcept
    {
        if (!valid)
            return std::nullopt;

        for (const auto& component : generated::uiLayout)
        {
            if (std::string_view(component.componentId) != componentId)
                continue;

            const auto& selected = selectBounds(component, kind);
            if (selected.valid)
                return toEditorRect(toRectangle(selected));
            return std::nullopt;
        }

        return std::nullopt;
    }

private:
    [[nodiscard]] static bool hasRegion(std::string_view regionId) noexcept
    {
        for (const auto& region : generated::uiRegions)
            if (std::string_view(region.regionId) == regionId && region.bounds.valid)
                return true;
        return false;
    }

    [[nodiscard]] static bool hasComponent(std::string_view componentId, BoundsKind kind) noexcept
    {
        for (const auto& component : generated::uiLayout)
            if (std::string_view(component.componentId) == componentId)
                return selectBounds(component, kind).valid;
        return false;
    }

    [[nodiscard]] static bool hasCompleteMainLayout() noexcept
    {
        return hasRegion("pluginWindow")
            && hasRegion("headerRegion")
            && hasRegion("mainControlStrip")
            && hasRegion("inputModule")
            && hasRegion("outputModule")
            && hasRegion("spaceModule")
            && hasRegion("advancedModule")
            && hasComponent("superAudioLogo", BoundsKind::bounds)
            && hasComponent("superVoxLogo", BoundsKind::bounds)
            && hasComponent("logoSubtitle", BoundsKind::bounds)
            && hasComponent("musicModeSegment", BoundsKind::interaction)
            && hasComponent("airSmoothSegment", BoundsKind::interaction)
            && hasComponent("latencySegment", BoundsKind::interaction)
            && hasComponent("languageSegment", BoundsKind::interaction)
            && hasComponent("goOrb", BoundsKind::interaction)
            && hasComponent("goOrb", BoundsKind::visual)
            && hasComponent("goValue", BoundsKind::text)
            && hasComponent("inputMeterTrack", BoundsKind::interaction)
            && hasComponent("outputMeterTrack", BoundsKind::interaction)
            && hasComponent("muteSwitchTrack", BoundsKind::interaction)
            && hasComponent("spaceKnob", BoundsKind::interaction)
            && hasComponent("advancedDropdown", BoundsKind::interaction);
    }

    [[nodiscard]] static juce::Rectangle<int> toRectangle(const generated::BoundsI& bounds) noexcept
    {
        return { bounds.x, bounds.y, bounds.width, bounds.height };
    }

    [[nodiscard]] static const generated::BoundsI& selectBounds(const generated::UILayoutEntry& component,
                                                                 BoundsKind kind) noexcept
    {
        switch (kind)
        {
            case BoundsKind::visual:      return component.visualBounds;
            case BoundsKind::interaction: return component.interactionBounds;
            case BoundsKind::text:        return component.textBounds;
            case BoundsKind::bounds:      break;
        }

        return component.bounds;
    }

    juce::Rectangle<int> editorArea;
    float uniformScale = 0.0f;
    float contentWidth = 0.0f;
    float contentHeight = 0.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    bool valid = false;
};
}
