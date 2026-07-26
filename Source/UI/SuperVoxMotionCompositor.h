#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_graphics/juce_graphics.h>
#include "SuperVoxAssetSkin.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string_view>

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

inline float mappedAudioBoost(const MotionCompositorState& state);
struct BundleFrameMapping
{
    int globalFrame = -1;
    int pageIndex = -1;
    int localFrame = -1;
    [[nodiscard]] bool isValid() const noexcept { return globalFrame >= 0 && pageIndex >= 0 && localFrame >= 0; }
};

class DirectBundleRuntime final
{
public:
    explicit DirectBundleRuntime(std::string_view id = {}) : bundleId(id) {}

    void setPlaneIntensity(std::string_view planeId, float intensity) noexcept
    {
        for (std::size_t index = 0; index < planeIds.size(); ++index)
            if (planeIds[index] == planeId)
            {
                const auto value = juce::jlimit(0.0f, 1.0f, intensity);
                if (planeIntensity[index] != value) { planeIntensity[index] = value; dirty = true; }
            }
    }

    void setPlaneEnabled(std::string_view planeId, bool enabled) noexcept
    {
        for (std::size_t index = 0; index < planeIds.size(); ++index)
            if (planeIds[index] == planeId && planeEnabled[index] != enabled)
            { planeEnabled[index] = enabled; dirty = true; }
    }

    void prepare(SuperVoxAssetSkin& skin,
                 float preferredScale,
                 float phase,
                 float themeBlend,
                 bool deferComposition = false)
    {
        const auto requested = skin.getMotionBundleSpec(bundleId, preferredScale);
        if (! requested.has_value()) { clear(); return; }
        if (! spec.has_value() || spec->bundleId != requested->bundleId || spec->scale != requested->scale)
        {
            clear(); spec = requested; dirty = true;
            for (auto index = 0; index < spec->planeCount; ++index)
            {
                planeIds[static_cast<std::size_t>(index)] = spec->planes[static_cast<std::size_t>(index)].planeId;
                planeEnabled[static_cast<std::size_t>(index)] = spec->planes[static_cast<std::size_t>(index)].enabled;
                planeIntensity[static_cast<std::size_t>(index)] = 1.0f;
            }
            composedFrameImage = juce::Image(juce::Image::ARGB, spec->frameWidth, spec->frameHeight, true);
        }

        auto frame = static_cast<int>(std::floor(phase * 8.8f));
        frame = ((frame % spec->totalFrameCount) + spec->totalFrameCount) % spec->totalFrameCount;
        const auto mapped = mapFrame(skin, frame);
        if (! mapped.isValid()) { active = {}; return; }
        if (current.pageIndex != mapped.pageIndex)
        {
            if (next.pageIndex == mapped.pageIndex && next.image.isValid()) std::swap(current, next);
            else current = loadPage(skin, mapped.pageIndex);
            dirty = true;
        }
        const auto nextIndex = (mapped.pageIndex + 1) % spec->pageCount;
        if (next.pageIndex != nextIndex || ! next.image.isValid()) next = loadPage(skin, nextIndex);
        if (active.globalFrame != mapped.globalFrame) dirty = true;
        active = current.image.isValid() ? mapped : BundleFrameMapping {};
        const auto clampedTheme = juce::jlimit(0.0f, 1.0f, themeBlend);
        if (lastThemeBlend != clampedTheme) { lastThemeBlend = clampedTheme; dirty = true; }
        if (! deferComposition)
            composeIfNeeded(skin);
    }

    void composeIfNeeded(const SuperVoxAssetSkin& skin)
    {
        if (dirty && active.isValid())
            compose(skin);
    }

    void clear() noexcept
    {
        spec.reset(); current = {}; next = {}; active = {}; composedFrameImage = {};
        planeIds = {}; planeEnabled = {}; planeIntensity = { 1.0f, 1.0f }; dirty = true;
    }

    [[nodiscard]] bool isReady() const noexcept { return active.isValid() && composedFrameImage.isValid(); }
    [[nodiscard]] const juce::Image& frameImage() const noexcept { return composedFrameImage; }

private:
    struct PageSlot { int pageIndex = -1; juce::Image image; };

    [[nodiscard]] PageSlot loadPage(SuperVoxAssetSkin& skin, int pageIndex)
    {
        return spec.has_value() ? PageSlot { pageIndex, skin.decodeMotionBundlePage(*spec, pageIndex) } : PageSlot {};
    }

    [[nodiscard]] BundleFrameMapping mapFrame(const SuperVoxAssetSkin& skin, int frame) const noexcept
    {
        if (! spec.has_value()) return {};
        for (auto pageIndex = 0; pageIndex < spec->pageCount; ++pageIndex)
            if (const auto page = skin.getMotionBundlePageSpec(*spec, pageIndex); page.has_value()
                && frame >= page->firstGlobalFrame && frame < page->firstGlobalFrame + page->frameCountInPage)
                return { frame, pageIndex, frame - page->firstGlobalFrame };
        return {};
    }

    void compose(const SuperVoxAssetSkin& skin)
    {
        if (! spec.has_value() || ! current.image.isValid() || ! composedFrameImage.isValid()) return;
        const auto page = skin.getMotionBundlePageSpec(*spec, active.pageIndex);
        if (! page.has_value()) return;
        composedFrameImage.clear(composedFrameImage.getBounds(), juce::Colours::transparentBlack);
        juce::Graphics composed(composedFrameImage);
        const auto column = active.localFrame % page->columns;
        const auto row = active.localFrame / page->columns;
        for (auto planeIndex = 0; planeIndex < spec->planeCount; ++planeIndex)
        {
            const auto arrayIndex = static_cast<std::size_t>(planeIndex);
            if (! planeEnabled[arrayIndex] || planeIntensity[arrayIndex] <= 0.0f) continue;
            const auto& plane = spec->planes[arrayIndex];
            for (auto themeIndex = 0; themeIndex < page->themeCount; ++themeIndex)
            {
                const auto themeOpacity = themeIndex == 0 ? 1.0f - lastThemeBlend : lastThemeBlend;
                const auto opacity = juce::jlimit(plane.minOpacity, plane.maxOpacity,
                                                  plane.baseOpacity * planeIntensity[arrayIndex]) * themeOpacity;
                if (opacity <= 0.0f) continue;
                const auto tile = themeIndex * page->planeCount + plane.sourcePlaneIndex;
                const auto sourceX = column * page->frameWidth;
                const auto sourceY = (row * page->tilesPerFrame + tile) * page->frameHeight;
                composed.setOpacity(opacity);
                composed.drawImage(current.image, 0, 0, spec->frameWidth, spec->frameHeight,
                                   sourceX, sourceY, page->frameWidth, page->frameHeight, false);
            }
        }
        dirty = false;
    }

    std::string_view bundleId;
    std::optional<SuperVoxAssetSkin::MotionBundleSpec> spec;
    PageSlot current, next;
    BundleFrameMapping active;
    juce::Image composedFrameImage;
    std::array<std::string_view, 2> planeIds {};
    std::array<bool, 2> planeEnabled {};
    std::array<float, 2> planeIntensity { 1.0f, 1.0f };
    float lastThemeBlend = -1.0f;
    bool dirty = true;
};

class PagedMotionRuntime final
{
public:
    PagedMotionRuntime() : bundleFar("bundleFar"), bundleMid("bundleMid"), bundleNear("bundleNear") {}

    void prepare(SuperVoxAssetSkin& skin, const MotionCompositorState& state, float preferredScale)
    {
        const auto themeBlend = state.warmMode ? 1.0f : 0.0f;
        bundleFar.prepare(skin, preferredScale, state.phase, themeBlend, true);
        bundleMid.prepare(skin, preferredScale, state.phase, themeBlend, true);
        bundleNear.prepare(skin, preferredScale, state.phase, themeBlend, true);
        configureScene(state);
        bundleFar.composeIfNeeded(skin);
        bundleMid.composeIfNeeded(skin);
        bundleNear.composeIfNeeded(skin);
    }

    void setPlaneIntensity(std::string_view planeId, float intensity) noexcept
    {
        bundleFar.setPlaneIntensity(planeId, intensity);
        bundleMid.setPlaneIntensity(planeId, intensity);
        bundleNear.setPlaneIntensity(planeId, intensity);
    }

    void setPlaneEnabled(std::string_view planeId, bool enabled) noexcept
    {
        bundleFar.setPlaneEnabled(planeId, enabled);
        bundleMid.setPlaneEnabled(planeId, enabled);
        bundleNear.setPlaneEnabled(planeId, enabled);
    }

    void clear() noexcept { bundleFar.clear(); bundleMid.clear(); bundleNear.clear(); }
    DirectBundleRuntime bundleFar, bundleMid, bundleNear;

private:
    void configureScene(const MotionCompositorState& state) noexcept
    {
        for (const auto plane : { std::string_view("particleFar"),
                                  std::string_view("particleMid"),
                                  std::string_view("particleNear") })
        {
            setPlaneEnabled(plane, true);
            setPlaneIntensity(plane, 1.0f);
        }
        const auto audioIntensity = mappedAudioBoost(state);
        setPlaneEnabled("waveformBack", true);
        setPlaneIntensity("waveformBack", 0.35f + audioIntensity * 0.65f);
        setPlaneEnabled("waveformFront", true);
        setPlaneIntensity("waveformFront", 0.20f + audioIntensity * 0.80f);
    }
};

inline void primeMotionAssets() noexcept {}

inline float mappedAudioBoost(const MotionCompositorState& state)
{
    const auto energy = juce::jlimit(0.0f, 1.0f, state.audio * 0.78f + state.peak * 0.32f);
    return std::pow(energy, 0.45f);
}

inline void drawMotionBundle(juce::Graphics& g,
                             const MotionCompositorState& state,
                             const DirectBundleRuntime& bundle)
{
    if (! bundle.isReady()) return;
    const auto& image = bundle.frameImage();
    const auto dest = state.bounds.toNearestInt();
    const auto sceneClip = juce::Rectangle<float>(state.bounds.getX() + state.bounds.getWidth() * (22.0f / 1920.0f),
                                                   state.bounds.getY() + state.bounds.getHeight() * (328.0f / 1080.0f),
                                                   state.bounds.getWidth() * (1874.0f / 1920.0f),
                                                   state.bounds.getHeight() * (468.0f / 1080.0f)).toNearestInt();
    juce::Graphics::ScopedSaveState saved(g);
    g.reduceClipRegion(sceneClip);
    g.drawImage(image, dest.getX(), dest.getY(), dest.getWidth(), dest.getHeight(),
                0, 0, image.getWidth(), image.getHeight(), false);
}

inline bool drawMotionAssets(juce::Graphics& g,
                             const MotionCompositorState& state,
                             const PagedMotionRuntime& assets)
{
    const auto hasAnyAsset = assets.bundleFar.isReady()
                          || assets.bundleMid.isReady()
                          || assets.bundleNear.isReady();

    if (! hasAnyAsset)
        return false;

    drawMotionBundle(g, state, assets.bundleFar);
    drawMotionBundle(g, state, assets.bundleMid);
    drawMotionBundle(g, state, assets.bundleNear);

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
                                 const PagedMotionRuntime* assets)
{
    if (assets == nullptr || ! drawMotionAssets(g, state, *assets))
        drawMinimalMotionFallback(g, state);
}
}
