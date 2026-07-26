#pragma once

#include <juce_graphics/juce_graphics.h>

namespace supervox::ui
{
struct ChromeState
{
    float goAmount = 0.0f;
    float audioEnv = 0.0f;
    float peakEnv = 0.0f;
    float phase = 0.0f;
    float goIdleBreath = 0.0f;
    float goHover = 0.0f;
    float goPress = 0.0f;
    bool warmMode = false;
    juce::Colour accent;
    juce::Colour accent2;
    juce::Colour ink;
    juce::Colour text;
};

struct MeterChromeState
{
    ChromeState chrome;
    juce::Rectangle<float> panelBounds;
    juce::Rectangle<float> sliderBounds;
    juce::String name;
    juce::String gainText;
    juce::String peakText;
    float peakNorm = 0.0f;
    float thumbNorm = 0.0f;
    float (*trimDbToNorm)(float) = nullptr;
    bool hot = false;
    bool warning = false;
    bool drawPanelBackground = true;
    bool drawTrackBackground = true;
};

void drawGlassPanel(juce::Graphics& g, const ChromeState& state, juce::Rectangle<float> bounds, float alpha);
void drawModeRail(juce::Graphics& g, const ChromeState& state, juce::Rectangle<float> bounds, float alpha);
void drawGoOrb(juce::Graphics& g, const ChromeState& state, juce::Rectangle<float> bounds, const juce::Image& layer);
void drawMeterPanel(juce::Graphics& g, const MeterChromeState& state);
}
