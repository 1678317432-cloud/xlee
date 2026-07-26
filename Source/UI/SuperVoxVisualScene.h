#pragma once

#include <juce_graphics/juce_graphics.h>

namespace supervox::ui
{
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

void drawCinematicBackdrop(juce::Graphics& g, const VisualSceneState& state);
void drawLiquidFlowField(juce::Graphics& g, const VisualSceneState& state);
void drawGoEnergyField(juce::Graphics& g, const VisualSceneState& state, juce::Rectangle<float> orbBounds);
void primeVisualMotionAssets();
void shutdownVisualMotionAssets();
}
