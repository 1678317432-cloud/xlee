#pragma once

#include <juce_graphics/juce_graphics.h>

namespace supervox::ui
{
class PagedMotionRuntime;
struct VisualSceneState
{
    juce::Rectangle<float> canvas;
    float goAmount = 0.0f;
    float audioEnv = 0.0f;
    float peakEnv = 0.0f;
    float phase = 0.0f;
    float idleMotion = 0.0f;
    bool warmMode = false;
    juce::Colour accent;
    juce::Colour accent2;
};

struct GeneratedStaticSceneImages
{
    juce::Image background;
    juce::Image mainControlStrip;
    juce::Image modeCard;
    juce::Image footer;
};

struct GeneratedStaticSceneLayout
{
    juce::Rectangle<int> background;
    juce::Rectangle<int> mainControlStrip;
    juce::Rectangle<int> modeCard;
    juce::Rectangle<int> footer;
};

[[nodiscard]] bool isGeneratedStaticSceneComplete(const GeneratedStaticSceneImages& images) noexcept;
[[nodiscard]] bool isGeneratedStaticSceneLayoutValid(const GeneratedStaticSceneLayout& layout) noexcept;
bool drawGeneratedStaticSceneBackground(juce::Graphics& g,
                                        const GeneratedStaticSceneImages& images,
                                        const GeneratedStaticSceneLayout& layout);
bool drawGeneratedStaticScenePanels(juce::Graphics& g,
                                    const GeneratedStaticSceneImages& images,
                                    const GeneratedStaticSceneLayout& layout);

void drawCinematicBackdrop(juce::Graphics& g, const VisualSceneState& state);
void drawLiquidFlowField(juce::Graphics& g, const VisualSceneState& state, const PagedMotionRuntime* runtime);
void drawGoEnergyField(juce::Graphics& g, const VisualSceneState& state, juce::Rectangle<float> orbBounds);
void primeVisualMotionAssets();
void shutdownVisualMotionAssets();
}
