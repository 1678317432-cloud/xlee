#include "UI/SuperVoxVisualScene.h"
#include "UI/SuperVoxMotionCompositor.h"

#include <cmath>

namespace supervox::ui
{
namespace
{
float sceneEnergy(const VisualSceneState& state) noexcept
{
    const auto audioBoost = juce::jlimit(0.0f, 1.0f, state.audioEnv * 0.54f + state.peakEnv * 0.34f);
    return juce::jlimit(0.0f, 1.0f,
                        0.26f
                        + state.goAmount * 0.62f
                        + state.idleMotion * 0.18f
                        + audioBoost * 0.34f);
}

juce::Colour deepTop(bool warm) noexcept
{
    return warm ? juce::Colour::fromRGB(45, 27, 8) : juce::Colour::fromRGB(2, 15, 36);
}

juce::Colour deepBottom(bool warm) noexcept
{
    return warm ? juce::Colour::fromRGB(46, 28, 9) : juce::Colour::fromRGB(1, 12, 30);
}
}

bool isGeneratedStaticSceneComplete(const GeneratedStaticSceneImages& images) noexcept
{
    return images.background.isValid()
        && images.mainControlStrip.isValid()
        && images.modeCard.isValid()
        && images.footer.isValid();
}

bool isGeneratedStaticSceneLayoutValid(const GeneratedStaticSceneLayout& layout) noexcept
{
    return ! layout.background.isEmpty()
        && ! layout.mainControlStrip.isEmpty()
        && ! layout.modeCard.isEmpty()
        && ! layout.footer.isEmpty();
}

bool drawGeneratedStaticSceneBackground(juce::Graphics& g,
                                        const GeneratedStaticSceneImages& images,
                                        const GeneratedStaticSceneLayout& layout)
{
    if (! isGeneratedStaticSceneComplete(images) || ! isGeneratedStaticSceneLayoutValid(layout))
        return false;

    g.drawImage(images.background,
                layout.background.toFloat(),
                juce::RectanglePlacement::fillDestination,
                false);
    return true;
}

bool drawGeneratedStaticScenePanels(juce::Graphics& g,
                                    const GeneratedStaticSceneImages& images,
                                    const GeneratedStaticSceneLayout& layout)
{
    if (! isGeneratedStaticSceneComplete(images) || ! isGeneratedStaticSceneLayoutValid(layout))
        return false;

    g.drawImage(images.mainControlStrip,
                layout.mainControlStrip.toFloat(),
                juce::RectanglePlacement::fillDestination,
                false);
    g.drawImage(images.modeCard,
                layout.modeCard.toFloat(),
                juce::RectanglePlacement::fillDestination,
                false);
    g.drawImage(images.footer,
                layout.footer.toFloat(),
                juce::RectanglePlacement::fillDestination,
                false);
    return true;
}

void drawCinematicBackdrop(juce::Graphics& g, const VisualSceneState& state)
{
    const auto b = state.canvas;
    const auto energy = sceneEnergy(state);

    juce::ColourGradient bg(deepTop(state.warmMode).interpolatedWith(state.accent, 0.06f + energy * 0.10f),
                            b.getCentreX(), b.getY(),
                            deepBottom(state.warmMode).interpolatedWith(state.accent2, state.warmMode ? 0.045f : 0.060f),
                            b.getCentreX(), b.getBottom(),
                            false);
    bg.addColour(0.34, (state.warmMode ? juce::Colour::fromRGB(96, 57, 15) : juce::Colour::fromRGB(5, 52, 112))
                           .interpolatedWith(state.accent, 0.18f + energy * 0.18f));
    bg.addColour(0.56, (state.warmMode ? juce::Colour::fromRGB(145, 89, 20) : juce::Colour::fromRGB(4, 82, 150))
                           .interpolatedWith(state.accent, 0.18f + energy * 0.16f));
    bg.addColour(0.82, deepBottom(state.warmMode).interpolatedWith(state.accent, state.warmMode ? 0.10f + energy * 0.065f : 0.035f + energy * 0.050f));
    g.setGradientFill(bg);
    g.fillRect(b);

    const auto horizon = b.getY() + b.getHeight() * (state.warmMode ? 0.51f : 0.50f);
    const auto horizonGlow = juce::Rectangle<float>(b.getWidth() * 1.26f, b.getHeight() * 0.56f)
        .withCentre({ b.getCentreX(), horizon + b.getHeight() * 0.035f });
    g.setGradientFill(juce::ColourGradient(state.accent.withAlpha(0.20f + energy * 0.20f),
                                           horizonGlow.getCentreX(), horizonGlow.getCentreY(),
                                           juce::Colours::transparentBlack,
                                           horizonGlow.getRight(), horizonGlow.getBottom(),
                                           true));
    g.fillEllipse(horizonGlow);

    const auto lowerGlow = juce::Rectangle<float>(b.getWidth() * 1.12f, b.getHeight() * 0.46f)
        .withCentre({ b.getCentreX(), horizon + b.getHeight() * 0.15f });
    g.setGradientFill(juce::ColourGradient(state.accent2.withAlpha(0.10f + energy * 0.10f),
                                           lowerGlow.getCentreX(), lowerGlow.getY(),
                                           juce::Colours::transparentBlack,
                                           lowerGlow.getCentreX(), lowerGlow.getBottom(),
                                           false));
    g.fillEllipse(lowerGlow);

    if (! state.warmMode)
    {
        g.setGradientFill(juce::ColourGradient(juce::Colours::transparentBlack,
                                               b.getCentreX(), b.getY() + b.getHeight() * 0.44f,
                                               juce::Colours::black.withAlpha(0.060f),
                                               b.getCentreX(), b.getBottom(),
                                               false));
        g.fillRect(b);
    }

    const auto floorGlow = juce::Rectangle<float>(b.getWidth() * 1.12f, b.getHeight() * 0.26f)
        .withCentre({ b.getCentreX(), b.getY() + b.getHeight() * 0.765f });
    g.setGradientFill(juce::ColourGradient(state.accent.withAlpha((state.warmMode ? 0.060f : 0.052f) + energy * 0.035f),
                                           floorGlow.getCentreX(), floorGlow.getY(),
                                           juce::Colours::transparentBlack,
                                           floorGlow.getCentreX(), floorGlow.getBottom(),
                                           false));
    g.fillEllipse(floorGlow);
}

void drawLiquidFlowField(juce::Graphics& g, const VisualSceneState& state, const PagedMotionRuntime* runtime)
{
    drawMotionCompositor(g, MotionCompositorState {
        state.canvas,
        state.phase,
        state.idleMotion,
        state.audioEnv,
        state.peakEnv,
        state.warmMode,
        state.accent,
        state.accent2
    }, runtime);
}

void drawGoEnergyField(juce::Graphics& g, const VisualSceneState& state, juce::Rectangle<float> orbBounds)
{
    const auto energy = sceneEnergy(state);
    const auto centre = orbBounds.getCentre();
    const auto radius = juce::jmin(orbBounds.getWidth(), orbBounds.getHeight()) * 0.5f;

    const auto aura = juce::Rectangle<float>(radius * 3.05f, radius * 3.05f).withCentre(centre);
    g.setGradientFill(juce::ColourGradient(state.accent.withAlpha(0.16f + energy * 0.16f),
                                           centre.x, centre.y,
                                           juce::Colours::transparentBlack,
                                           aura.getRight(), aura.getBottom(),
                                           true));
    g.fillEllipse(aura);

    const auto softCore = juce::Rectangle<float>(radius * 1.72f, radius * 1.72f).withCentre(centre);
    g.setGradientFill(juce::ColourGradient(state.accent2.withAlpha(0.08f + energy * 0.10f),
                                           centre.x,
                                           centre.y,
                                           juce::Colours::transparentBlack,
                                           softCore.getRight(),
                                           softCore.getBottom(),
                                           true));
    g.fillEllipse(softCore);
}

void primeVisualMotionAssets()
{
    primeMotionAssets();
}

void shutdownVisualMotionAssets()
{
}
}
