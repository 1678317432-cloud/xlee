#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_graphics/juce_graphics.h>
#include <array>
#include <atomic>
#include <cmath>
#include <thread>

namespace supervox::ui
{
struct MotionCompositorState
{
    juce::Rectangle<float> bounds;
    float phase = 0.0f;
    float idle = 0.0f;
    float audio = 0.0f;
    float peak = 0.0f;
    bool warmMode = false;
    juce::Colour accent;
    juce::Colour accent2;
};

struct MotionSpriteLayer
{
    juce::Image spriteSheet;
    int frameCount = 0;
    int columns = 1;
    int rows = 1;
    float baseOpacity = 0.0f;
    float audioOpacity = 0.0f;
    float idleFps = 6.0f;
    float audioFps = 2.0f;
    float audioBrightness = 0.0f;
};

struct MotionAssetSet
{
    MotionSpriteLayer globalFlow;
    MotionSpriteLayer coreGlow;
    MotionSpriteLayer sparkle;
};

struct MotionThemeAssets
{
    MotionAssetSet music;
    MotionAssetSet streamer;
};

inline juce::File findGeneratedMotionRoot()
{
    const auto hasManifest = [] (const juce::File& folder)
    {
        return folder.getChildFile("manifest.json").existsAsFile();
    };

    auto searchUpFrom = [&] (juce::File seed) -> juce::File
    {
        if (seed.existsAsFile())
            seed = seed.getParentDirectory();

        for (int i = 0; i < 14 && seed.exists(); ++i)
        {
            const auto motion = seed.getChildFile("Resources").getChildFile("UI").getChildFile("Motion");
            if (hasManifest(motion))
                return motion;

            const auto parent = seed.getParentDirectory();
            if (parent == seed)
                break;
            seed = parent;
        }

        return {};
    };

    for (const auto& seed : std::array<juce::File, 4> {
             juce::File::getCurrentWorkingDirectory(),
             juce::File::getSpecialLocation(juce::File::currentExecutableFile),
             juce::File(__FILE__),
             juce::File::getCurrentWorkingDirectory().getChildFile(__FILE__) })
    {
        if (auto found = searchUpFrom(seed); found.exists())
            return found;
    }

    const juce::File localProjectMotion("/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/super-vox/Resources/UI/Motion");
    if (hasManifest(localProjectMotion))
        return localProjectMotion;

    return {};
}

inline MotionSpriteLayer loadGeneratedSpriteLayer(const juce::File& motionRoot,
                                                  const juce::String& sheetName,
                                                  int frameCount,
                                                  int columns,
                                                  float baseOpacity,
                                                  float audioOpacity,
                                                  float idleFps,
                                                  float audioFps,
                                                  float audioBrightness)
{
    MotionSpriteLayer layer;
    const auto sheet = motionRoot.getChildFile(sheetName);
    if (! sheet.existsAsFile())
        return layer;

    layer.spriteSheet = juce::ImageFileFormat::loadFrom(sheet);
    if (! layer.spriteSheet.isValid())
        return {};

    layer.frameCount = frameCount;
    layer.columns = columns;
    layer.rows = (frameCount + columns - 1) / columns;
    layer.baseOpacity = baseOpacity;
    layer.audioOpacity = audioOpacity;
    layer.idleFps = idleFps;
    layer.audioFps = audioFps;
    layer.audioBrightness = audioBrightness;
    return layer;
}

inline MotionThemeAssets& generatedMotionThemeAssets()
{
    static MotionThemeAssets assets;
    return assets;
}

inline std::atomic<int>& generatedMotionAssetLoadState()
{
    static std::atomic<int> state { 0 }; // 0 unloaded, 1 loading, 2 ready, 3 failed.
    return state;
}

inline bool hasPriorityGeneratedMotionAssets(const MotionThemeAssets& assets) noexcept
{
    return assets.music.globalFlow.spriteSheet.isValid()
        && assets.streamer.globalFlow.spriteSheet.isValid();
}

inline MotionThemeAssets loadGeneratedMotionAssetsFromDisk()
{
    MotionThemeAssets assets;
    const auto motionRoot = findGeneratedMotionRoot();
    if (! motionRoot.exists())
        return assets;

    assets.music.globalFlow = loadGeneratedSpriteLayer(motionRoot,
                                                       "music_global_flow_runtime_sheet.png",
                                                       60,
                                                       10,
                                                       0.125f,
                                                       0.070f,
                                                       8.6f,
                                                       2.2f,
                                                       0.014f);
    assets.streamer.globalFlow = loadGeneratedSpriteLayer(motionRoot,
                                                          "streamer_global_flow_runtime_sheet.png",
                                                          60,
                                                          10,
                                                          0.130f,
                                                          0.075f,
                                                          9.0f,
                                                          2.4f,
                                                          0.014f);
    return assets;
}

inline void startGeneratedMotionAssetLoad()
{
    auto& loadState = generatedMotionAssetLoadState();
    int expected = 0;
    if (! loadState.compare_exchange_strong(expected, 1))
        return;

    std::thread([]()
    {
        auto loadedAssets = loadGeneratedMotionAssetsFromDisk();
        const auto ready = hasPriorityGeneratedMotionAssets(loadedAssets);

        juce::MessageManager::callAsync([loadedAssets, ready]() mutable
        {
            generatedMotionThemeAssets() = loadedAssets;
            generatedMotionAssetLoadState().store(ready ? 2 : 3);
        });
    }).detach();
}

inline void primeMotionAssets()
{
    startGeneratedMotionAssetLoad();
}

inline const MotionAssetSet& getGeneratedMotionAssetSet(bool warmMode)
{
    const auto& assets = generatedMotionThemeAssets();
    return warmMode ? assets.music : assets.streamer;
}

inline float mappedAudioBoost(const MotionCompositorState& state)
{
    const auto energy = juce::jlimit(0.0f, 1.0f, state.audio * 0.78f + state.peak * 0.32f);
    return std::pow(energy, 0.45f);
}

inline void drawMotionSpriteLayer(juce::Graphics& g,
                                  const MotionCompositorState& state,
                                  const MotionSpriteLayer& layer,
                                  float audioBoost)
{
    if (! layer.spriteSheet.isValid() || layer.frameCount <= 0 || layer.columns <= 0 || layer.rows <= 0)
        return;

    const auto fps = layer.idleFps + audioBoost * layer.audioFps;
    const auto frameIndex = static_cast<int>(std::floor(state.phase * fps)) % layer.frameCount;
    const auto frameW = layer.spriteSheet.getWidth() / layer.columns;
    const auto frameH = layer.spriteSheet.getHeight() / layer.rows;
    const auto col = frameIndex % layer.columns;
    const auto row = frameIndex / layer.columns;
    const auto dest = state.bounds.toNearestInt();
    const auto sourceX = col * frameW;
    const auto sourceY = row * frameH;

    juce::Graphics::ScopedSaveState saved(g);
    g.setOpacity(juce::jlimit(0.0f, 1.0f, layer.baseOpacity + audioBoost * layer.audioOpacity));
    g.drawImage(layer.spriteSheet,
                dest.getX(),
                dest.getY(),
                dest.getWidth(),
                dest.getHeight(),
                sourceX,
                sourceY,
                frameW,
                frameH,
                false);

    const auto brightnessOpacity = juce::jlimit(0.0f, 1.0f, audioBoost * layer.audioBrightness);
    if (brightnessOpacity > 0.005f)
    {
        g.setOpacity(brightnessOpacity);
        g.drawImage(layer.spriteSheet,
                dest.getX(),
                dest.getY(),
                dest.getWidth(),
                dest.getHeight(),
                sourceX,
                sourceY,
                frameW,
                frameH,
                false);
    }
}

inline bool drawMotionAssets(juce::Graphics& g,
                             const MotionCompositorState& state,
                             const MotionAssetSet& assets)
{
    const auto audioBoost = mappedAudioBoost(state);
    const auto hasAnyAsset = assets.globalFlow.spriteSheet.isValid()
                          || assets.coreGlow.spriteSheet.isValid()
                          || assets.sparkle.spriteSheet.isValid();

    if (! hasAnyAsset)
        return false;

    drawMotionSpriteLayer(g, state, assets.globalFlow, audioBoost);
    drawMotionSpriteLayer(g, state, assets.coreGlow, audioBoost);

    if (state.peak > 0.08f)
        drawMotionSpriteLayer(g, state, assets.sparkle, audioBoost);

    return true;
}

inline void drawMinimalMotionFallback(juce::Graphics& g, const MotionCompositorState& state)
{
    const auto b = state.bounds;
    const auto idle = juce::jlimit(0.0f, 1.0f, state.idle);
    const auto audioBoost = juce::jlimit(0.0f, 1.0f, state.audio * 0.66f + state.peak * 0.28f);
    const auto flow = state.phase * (state.warmMode ? 0.082f : 0.096f) * (1.0f + audioBoost * 0.18f);
    const auto centreY = b.getY() + b.getHeight() * (state.warmMode ? 0.525f : 0.515f);
    const auto fieldH = b.getHeight() * (state.warmMode ? 0.250f : 0.265f);
    const auto idleOpacity = state.warmMode ? 0.020f : 0.022f;
    const auto alpha = idleOpacity + idle * 0.012f + audioBoost * (state.warmMode ? 0.040f : 0.045f);
    const auto x0 = b.getX() - b.getWidth() * 0.10f;
    const auto x1 = b.getRight() + b.getWidth() * 0.10f;
    const auto spanW = x1 - x0;

    auto broadWave = [=] (float nx, float seed)
    {
        const auto x = nx + flow * (state.warmMode ? 0.070f : 0.084f);
        return std::sin(x * juce::MathConstants<float>::twoPi * 0.42f + seed) * 0.82f
             + std::sin(x * juce::MathConstants<float>::twoPi * 0.74f - flow * 0.18f + seed * 0.37f) * 0.18f;
    };

    for (int band = 0; band < 2; ++band)
    {
        const auto n = static_cast<float>(band);
        const auto yOffset = (n - 0.5f) * fieldH * 0.58f;
        const auto thickness = b.getHeight() * (0.042f + audioBoost * 0.014f);
        const auto amplitude = b.getHeight() * (0.010f + audioBoost * 0.006f);
        const auto drift = std::sin(flow * 0.15f + n * 1.7f) * b.getHeight() * 0.004f;

        juce::Path ribbon;
        constexpr int points = 72;
        for (int i = 0; i <= points; ++i)
        {
            const auto nx = static_cast<float>(i) / static_cast<float>(points);
            const auto y = centreY + yOffset + drift + broadWave(nx, n + 2.0f) * amplitude;
            const auto p = juce::Point<float>(x0 + nx * spanW, y - thickness);
            if (i == 0)
                ribbon.startNewSubPath(p);
            else
                ribbon.lineTo(p);
        }

        for (int i = points; i >= 0; --i)
        {
            const auto nx = static_cast<float>(i) / static_cast<float>(points);
            const auto y = centreY + yOffset + drift + broadWave(nx, n + 2.0f) * amplitude;
            ribbon.lineTo(x0 + nx * spanW, y + thickness);
        }

        ribbon.closeSubPath();

        const auto colour = (band == 0 ? state.accent : state.accent2).withAlpha(alpha);
        g.setGradientFill(juce::ColourGradient(colour,
                                               x0, centreY + yOffset,
                                               juce::Colours::white.withAlpha(alpha * 0.22f),
                                               b.getCentreX(), centreY + yOffset,
                                               false));
        g.fillPath(ribbon);
    }

    const auto centreGlow = juce::Rectangle<float>(b.getWidth() * 1.34f, b.getHeight() * 0.210f)
        .withCentre({ b.getCentreX() + std::sin(flow * 0.22f) * b.getWidth() * 0.010f,
                      centreY + b.getHeight() * 0.030f });
    g.setGradientFill(juce::ColourGradient(state.accent.withAlpha((state.warmMode ? 0.018f : 0.020f) + audioBoost * 0.034f),
                                           centreGlow.getCentreX(), centreGlow.getCentreY(),
                                           juce::Colours::transparentBlack,
                                           centreGlow.getRight(), centreGlow.getBottom(),
                                           true));
    g.fillEllipse(centreGlow);
}

inline void drawMotionCompositor(juce::Graphics& g,
                                 const MotionCompositorState& state,
                                 const MotionAssetSet& assets = {})
{
    if (! drawMotionAssets(g, state, assets))
        drawMinimalMotionFallback(g, state);
}
}
