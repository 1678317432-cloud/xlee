#include "UI/SuperVoxChrome.h"

#include <array>
#include <cmath>

namespace supervox::ui
{
namespace
{
float energy(const ChromeState& state) noexcept
{
    return juce::jlimit(0.0f, 1.0f,
                        0.12f
                        + state.goAmount * 0.68f
                        + state.audioEnv * 0.34f
                        + state.peakEnv * 0.34f
                        + state.goIdleBreath * 0.13f);
}

float defaultTrimDbToNorm(float db) noexcept
{
    if (db <= -59.95f)
        return 0.0f;

    return juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 72.0f);
}

juce::Colour deepGlass(bool warm) noexcept
{
    return warm ? juce::Colour::fromRGB(41, 27, 9) : juce::Colour::fromRGB(2, 20, 45);
}

void drawInnerLines(juce::Graphics& g, const ChromeState& state, juce::Rectangle<float> b, float alpha)
{
    const auto e = energy(state);
    g.setColour(juce::Colours::white.withAlpha((0.020f + e * 0.030f) * alpha));
    for (int i = 0; i < 7; ++i)
    {
        const auto n = static_cast<float>(i) / 6.0f;
        const auto y = b.getY() + b.getHeight() * (0.22f + n * 0.54f);
        const auto drift = std::sin(state.phase * (0.46f + n * 0.14f) + n * 4.0f) * b.getHeight() * (0.055f + e * 0.025f);
        g.drawLine(b.getX() + b.getWidth() * 0.08f + drift,
                   y,
                   b.getRight() - b.getWidth() * 0.08f + drift * 0.25f,
                   y + 1.0f,
                   0.35f);
    }
}

void drawLiquidSheen(juce::Graphics& g,
                     const ChromeState& state,
                     juce::Rectangle<float> b,
                     float corner,
                     float alpha,
                     float strength)
{
    const auto e = energy(state);

    juce::Path clip;
    clip.addRoundedRectangle(b, corner);
    juce::Graphics::ScopedSaveState saved(g);
    g.reduceClipRegion(clip);

    const auto sweep = b.reduced(b.getWidth() * 0.08f, b.getHeight() * 0.10f);
    juce::ColourGradient topSheen(juce::Colours::white.withAlpha((0.075f + e * 0.035f) * alpha * strength),
                                  sweep.getX(),
                                  sweep.getY(),
                                  juce::Colours::transparentWhite,
                                  sweep.getX(),
                                  sweep.getY() + sweep.getHeight() * 0.45f,
                                  false);
    g.setGradientFill(topSheen);
    g.fillRoundedRectangle(sweep.withHeight(sweep.getHeight() * 0.50f), juce::jmax(5.0f, corner - 4.0f));

    juce::Path diagonal;
    diagonal.startNewSubPath(b.getX() + b.getWidth() * 0.10f, b.getY() + b.getHeight() * 0.86f);
    diagonal.cubicTo(b.getX() + b.getWidth() * 0.32f, b.getY() + b.getHeight() * 0.52f,
                     b.getX() + b.getWidth() * 0.62f, b.getY() + b.getHeight() * 0.42f,
                     b.getRight() - b.getWidth() * 0.08f, b.getY() + b.getHeight() * 0.18f);
    g.setColour(state.accent.withAlpha((0.030f + e * 0.034f) * alpha * strength));
    g.strokePath(diagonal, juce::PathStrokeType(1.10f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const auto glint = juce::Rectangle<float>(b.getWidth() * 0.24f, b.getHeight() * 0.32f)
        .withCentre({ b.getX() + b.getWidth() * 0.28f, b.getY() + b.getHeight() * 0.18f });
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha((0.050f + e * 0.018f) * alpha * strength),
                                           glint.getCentreX(),
                                           glint.getY(),
                                           juce::Colours::transparentWhite,
                                           glint.getRight(),
                                           glint.getBottom(),
                                           true));
    g.fillEllipse(glint);

    g.setColour(juce::Colours::black.withAlpha((0.070f + e * 0.025f) * alpha * strength));
    g.fillRoundedRectangle(b.withTrimmedTop(b.getHeight() * 0.66f).expanded(1.0f), juce::jmax(5.0f, corner - 6.0f));
}

void drawMeterScale(juce::Graphics& g,
                    juce::Rectangle<float> bounds,
                    juce::Colour textColour,
                    float (*trimDbToNorm)(float))
{
    struct Mark
    {
        const char* text;
        float db;
    };

    static constexpr std::array<Mark, 8> marks {{
        { "-inf", -60.0f },
        { "-36", -36.0f },
        { "-24", -24.0f },
        { "-12", -12.0f },
        { "-6", -6.0f },
        { "-3", -3.0f },
        { "0", 0.0f },
        { "+12", 12.0f }
    }};
    const auto mapDb = trimDbToNorm != nullptr ? trimDbToNorm : defaultTrimDbToNorm;
    g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    for (std::size_t i = 0; i < marks.size(); ++i)
    {
        const auto x = juce::jmap(mapDb(marks[i].db), bounds.getX(), bounds.getRight());
        const auto labelW = i == 0 || i + 1 == marks.size() ? 34.0f : 30.0f;
        const auto labelX = i == 0 ? x - 2.0f : i + 1 == marks.size() ? x - labelW + 2.0f : x - labelW * 0.5f;
        const auto justify = i == 0 ? juce::Justification::centredLeft
                                    : i + 1 == marks.size() ? juce::Justification::centredRight
                                                            : juce::Justification::centred;
        const auto tickTop = bounds.getBottom() + 2.8f;
        const auto labelTop = bounds.getBottom() + 6.4f;
        const auto labelBounds = juce::Rectangle<float>(labelX, labelTop, labelW, 11.0f).toNearestInt();
        const auto tickAlpha = i == 0 || i + 1 == marks.size() ? 0.64f : 0.52f;
        const auto labelAlpha = i == 0 || i + 1 == marks.size() ? 0.86f : 0.74f;
        const auto labelColour = textColour.interpolatedWith(juce::Colours::white, 0.24f).withAlpha(labelAlpha);

        g.setColour(textColour.withAlpha(tickAlpha));
        g.drawLine(x, tickTop, x, tickTop + 3.0f, 0.55f);
        g.setColour(juce::Colours::black.withAlpha(0.34f));
        g.drawText(marks[i].text, labelBounds.translated(0, 1), justify);
        g.setColour(labelColour);
        g.drawText(marks[i].text, labelBounds, justify);
    }
}

}

void drawGlassPanel(juce::Graphics& g, const ChromeState& state, juce::Rectangle<float> b, float alpha)
{
    const auto e = energy(state);
    const auto corner = juce::jlimit(12.0f, 28.0f, b.getHeight() * 0.20f);

    g.setColour(juce::Colours::black.withAlpha(0.09f * alpha));
    g.fillRoundedRectangle(b.translated(0.0f, 5.0f).expanded(2.0f), corner + 5.0f);

    juce::ColourGradient shell(state.accent.withAlpha((0.10f + e * 0.055f) * alpha), b.getX(), b.getY(),
                               deepGlass(state.warmMode).withAlpha((0.28f + e * 0.055f) * alpha), b.getRight(), b.getBottom(), false);
    shell.addColour(0.18, juce::Colours::white.withAlpha((0.045f + e * 0.020f) * alpha));
    shell.addColour(0.52, state.accent.withAlpha((0.030f + e * 0.024f) * alpha));
    shell.addColour(0.92, juce::Colours::black.withAlpha(0.028f * alpha));
    g.setGradientFill(shell);
    g.fillRoundedRectangle(b, corner);

    const auto inner = b.reduced(5.0f, 4.0f);
    juce::ColourGradient core(juce::Colours::white.withAlpha((0.018f + e * 0.018f) * alpha), inner.getX(), inner.getY(),
                              state.ink.withAlpha((0.040f + e * 0.018f) * alpha), inner.getRight(), inner.getBottom(), false);
    core.addColour(0.42, state.accent.withAlpha((0.025f + e * 0.030f) * alpha));
    g.setGradientFill(core);
    g.fillRoundedRectangle(inner, juce::jmax(6.0f, corner - 5.0f));

    drawInnerLines(g, state, inner, alpha);

    g.setColour(juce::Colours::white.withAlpha((0.42f + e * 0.10f) * alpha));
    g.drawRoundedRectangle(b.reduced(1.0f), corner, 1.15f);
    g.setColour(state.accent.withAlpha((0.30f + e * 0.18f) * alpha));
    g.drawRoundedRectangle(b.reduced(0.5f), corner, 1.0f);
    g.setColour(juce::Colours::white.withAlpha((0.34f + e * 0.10f) * alpha));
    g.drawLine(b.getX() + corner, b.getY() + 1.2f, b.getRight() - corner, b.getY() + 1.2f, 1.2f);
}

void drawModeRail(juce::Graphics& g, const ChromeState& state, juce::Rectangle<float> bounds, float alpha)
{
    const auto e = energy(state);
    const auto corner = bounds.getHeight() * 0.5f;
    const auto champagne = juce::Colour::fromRGB(255, 219, 142);
    g.setColour(juce::Colours::black.withAlpha((state.warmMode ? 0.165f : 0.24f) * alpha));
    g.fillRoundedRectangle(bounds.translated(0.0f, 5.0f).expanded(1.5f, 1.5f), corner + 2.0f);
    g.setColour((state.warmMode ? champagne : state.accent).withAlpha(((state.warmMode ? 0.044f : 0.030f) + e * 0.018f) * alpha));
    g.fillRoundedRectangle(bounds.expanded(2.0f, 1.0f), corner + 2.0f);
    g.setGradientFill(juce::ColourGradient((state.warmMode ? champagne : juce::Colours::white).withAlpha(((state.warmMode ? 0.064f : 0.040f) + e * 0.014f) * alpha),
                                           bounds.getX(), bounds.getY(),
                                           state.ink.withAlpha((state.warmMode ? 0.275f : 0.36f) * alpha),
                                           bounds.getRight(), bounds.getBottom(), false));
    g.fillRoundedRectangle(bounds, corner);
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha((0.112f + e * 0.020f) * alpha), bounds.getCentreX(), bounds.getY(),
                                           juce::Colours::transparentWhite, bounds.getCentreX(), bounds.getCentreY(), false));
    g.fillRoundedRectangle(bounds.reduced(2.0f, 2.0f), corner - 2.0f);
    g.setGradientFill(juce::ColourGradient(juce::Colours::transparentBlack,
                                           bounds.getCentreX(), bounds.getY() + bounds.getHeight() * 0.28f,
                                           juce::Colours::black.withAlpha((state.warmMode ? 0.058f : 0.090f) * alpha),
                                           bounds.getCentreX(), bounds.getBottom(), false));
    g.fillRoundedRectangle(bounds.reduced(3.0f, 3.0f), corner - 3.0f);
    drawInnerLines(g, state, bounds.reduced(18.0f, 8.0f), alpha * 0.8f);
    drawLiquidSheen(g, state, bounds.reduced(3.0f, 3.0f), corner - 3.0f, alpha, 0.45f);
    g.setColour((state.warmMode ? champagne : juce::Colours::white).withAlpha((state.warmMode ? 0.30f : 0.27f) * alpha));
    g.drawRoundedRectangle(bounds.reduced(1.0f), corner, 1.05f);
    g.setColour(state.accent.withAlpha(((state.warmMode ? 0.32f : 0.42f) + e * 0.11f) * alpha));
    g.drawRoundedRectangle(bounds.reduced(0.5f), corner, 0.90f);
    g.setColour((state.warmMode ? champagne : juce::Colours::white).withAlpha(((state.warmMode ? 0.35f : 0.30f) + e * 0.045f) * alpha));
    g.drawLine(bounds.getX() + corner, bounds.getY() + 1.0f, bounds.getRight() - corner, bounds.getY() + 1.0f, 1.1f);
    g.setColour(juce::Colours::black.withAlpha((state.warmMode ? 0.11f : 0.18f) * alpha));
    g.drawLine(bounds.getX() + corner, bounds.getBottom() - 1.0f, bounds.getRight() - corner, bounds.getBottom() - 1.0f, 0.9f);
}

void drawGoOrb(juce::Graphics& g, const ChromeState& state, juce::Rectangle<float> orbBounds, const juce::Image& layer)
{
    const auto e = energy(state);
    const auto signal = juce::jlimit(0.0f, 1.0f, state.audioEnv * 0.88f + state.peakEnv * 0.46f);
    const auto transient = juce::jlimit(0.0f, 1.0f, state.peakEnv * 0.98f + state.audioEnv * 0.22f);
    const auto centre = orbBounds.getCentre();
    const auto radius = juce::jmin(orbBounds.getWidth(), orbBounds.getHeight()) * 0.5f;
    const auto breath = state.goIdleBreath;
    const auto hover = state.goHover;
    const auto press = state.goPress;
    const auto lift = breath * 0.105f + hover * 0.190f - press * 0.095f;
    const auto visualCentre = centre;
    const auto outerHaloBounds = juce::Rectangle<float>(radius * 2.34f, radius * 2.34f).withCentre(visualCentre);
    const auto rimBounds = juce::Rectangle<float>(radius * 2.06f, radius * 2.06f).withCentre(visualCentre);
    const auto innerCoreScale = 1.90f;
    const auto innerCoreBounds = juce::Rectangle<float>(radius * innerCoreScale, radius * innerCoreScale).withCentre(visualCentre);

    g.setGradientFill(juce::ColourGradient(state.accent.withAlpha(0.026f + e * 0.020f + signal * 0.030f + lift * 0.060f), visualCentre.x, visualCentre.y,
                                           juce::Colours::transparentBlack, outerHaloBounds.getRight(), outerHaloBounds.getBottom(), true));
    g.fillEllipse(outerHaloBounds);

    const auto aura = rimBounds.expanded(radius * (0.012f + hover * 0.012f - press * 0.008f));
    g.setGradientFill(juce::ColourGradient(state.accent2.withAlpha(0.040f + breath * 0.050f + signal * 0.046f + hover * 0.032f),
                                           visualCentre.x,
                                           visualCentre.y,
                                           juce::Colours::transparentBlack,
                                           aura.getRight(),
                                           aura.getBottom(),
                                           true));
    g.fillEllipse(aura);

    juce::ignoreUnused(layer);

    {
        juce::Graphics::ScopedSaveState saved(g);
        juce::Path orbClip;
        orbClip.addEllipse(outerHaloBounds);
        g.reduceClipRegion(orbClip);

        const auto liquidCore = innerCoreBounds.expanded(signal * radius * 0.004f - press * radius * 0.003f);
        const auto coreWhite = state.warmMode ? 0.052f : 0.080f;
        const auto coreAccent = state.warmMode ? 0.074f : 0.118f;
        const auto coreInk = state.warmMode ? 0.135f : 0.220f;
        juce::ColourGradient coreGlow(juce::Colours::white.withAlpha(coreWhite + breath * 0.030f + signal * 0.044f + hover * 0.020f),
                                      centre.x,
                                      visualCentre.y - radius * 0.025f,
                                      state.ink.withAlpha(coreInk + press * 0.038f),
                                      liquidCore.getRight(),
                                      liquidCore.getBottom(),
                                      true);
        coreGlow.addColour(0.34, state.accent.withAlpha(coreAccent + breath * 0.036f + signal * 0.064f + hover * 0.028f));
        coreGlow.addColour(0.74, juce::Colours::black.withAlpha((state.warmMode ? 0.040f : 0.066f) + press * 0.034f));
        g.setGradientFill(coreGlow);
        g.fillEllipse(liquidCore);

        const auto innerShadow = innerCoreBounds.expanded(radius * 0.020f);
        g.setGradientFill(juce::ColourGradient(juce::Colours::transparentBlack,
                                               visualCentre.x - radius * 0.08f,
                                               visualCentre.y - radius * 0.08f,
                                               juce::Colours::black.withAlpha((state.warmMode ? 0.070f : 0.145f) + press * 0.042f),
                                               visualCentre.x + radius * 0.42f,
                                               visualCentre.y + radius * 0.44f,
                                               true));
        g.fillEllipse(innerShadow);

    }

    const auto outerLife = rimBounds.expanded(radius * (0.006f + breath * 0.004f + signal * 0.006f + hover * 0.004f - press * 0.003f));
    g.setColour(state.accent.withAlpha(0.082f + breath * 0.042f + signal * 0.050f + transient * 0.020f + hover * 0.034f - press * 0.018f));
    g.drawEllipse(outerLife, 0.58f + signal * 0.18f + hover * 0.22f);

    juce::Path thinRim;
    thinRim.addEllipse(rimBounds.reduced(radius * (0.010f + press * 0.006f)));
    g.setColour(state.accent.withAlpha(0.38f + e * 0.100f + signal * 0.092f + transient * 0.052f + breath * 0.078f + hover * 0.145f - press * 0.055f));
    g.strokePath(thinRim, juce::PathStrokeType(1.10f + e * 0.28f + signal * 0.28f + transient * 0.22f + hover * 0.42f - press * 0.16f,
                                               juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.112f + e * 0.038f + breath * 0.046f + hover * 0.045f - press * 0.026f),
                                           rimBounds.getX() + radius * 0.42f,
                                           rimBounds.getY() + radius * 0.18f,
                                           juce::Colours::transparentWhite,
                                           centre.x,
                                           centre.y,
                                           true));
    g.fillEllipse(rimBounds.reduced(radius * (0.16f + press * 0.014f)));
}

void drawMeterPanel(juce::Graphics& g, const MeterChromeState& state)
{
    auto b = state.panelBounds.reduced(8.0f, 6.0f);
    b = b.withTrimmedBottom(b.getHeight() * 0.18f);
    const auto e = energy(state.chrome);
    const auto radius = juce::jlimit(12.0f, 24.0f, b.getHeight() * 0.24f);
    const auto accent = state.hot ? juce::Colour::fromRGB(255, 78, 58)
                                  : state.warning ? juce::Colour::fromRGB(255, 204, 73)
                                                  : state.chrome.accent;

    if (state.drawPanelBackground)
    {
        g.setColour(accent.withAlpha(0.050f + e * 0.018f));
        g.fillRoundedRectangle(b.expanded(5.0f, 3.0f), radius + 5.0f);
        g.setColour(juce::Colours::black.withAlpha(0.18f));
        g.fillRoundedRectangle(b.translated(0.0f, 5.0f).expanded(2.0f, 1.5f), radius + 4.0f);

        g.setGradientFill(juce::ColourGradient(deepGlass(state.chrome.warmMode).withAlpha(0.40f), b.getX(), b.getY(),
                                               state.chrome.accent.withAlpha(0.088f + e * 0.038f), b.getRight(), b.getBottom(), false));
        g.fillRoundedRectangle(b, radius);
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.064f + e * 0.014f), b.getCentreX(), b.getY(),
                                               juce::Colours::transparentWhite, b.getCentreX(), b.getY() + b.getHeight() * 0.58f, false));
        g.fillRoundedRectangle(b.reduced(3.0f, 3.0f), radius - 3.0f);
        drawLiquidSheen(g, state.chrome, b.reduced(3.0f, 3.0f), radius - 3.0f, 0.68f, 0.44f);
        g.setColour(juce::Colours::white.withAlpha(0.25f + e * 0.045f));
        g.drawRoundedRectangle(b.reduced(1.0f), radius, 1.05f);
        g.setColour(accent.withAlpha(0.44f + e * 0.120f));
        g.drawRoundedRectangle(b.reduced(2.0f), radius - 1.0f, 0.85f);
        g.setColour(juce::Colours::white.withAlpha(0.15f));
        g.drawLine(b.getX() + radius, b.getY() + 2.0f, b.getRight() - radius, b.getY() + 2.0f, 0.85f);
    }

    auto content = b.reduced(18.0f, 8.0f);
    auto header = content.removeFromTop(18.0f);
    g.setFont(juce::FontOptions(10.2f, juce::Font::bold));
    const auto peakBadgeWidth = juce::jlimit(52.0f, 88.0f, g.getCurrentFont().getStringWidthFloat(state.peakText) + 18.0f);
    const auto labelArea = header.removeFromLeft(120.0f);
    const auto liveArea = header.removeFromRight(peakBadgeWidth).reduced(0.0f, 1.0f);

    g.setColour(state.chrome.text.withAlpha(0.88f));
    g.setFont(juce::FontOptions(12.6f, juce::Font::bold));
    g.drawText(state.name == "IN" ? "INPUT" : "OUTPUT", labelArea.toNearestInt(), juce::Justification::centredLeft);

    g.setGradientFill(juce::ColourGradient(state.chrome.ink.withAlpha(0.38f), liveArea.getX(), liveArea.getY(),
                                           accent.withAlpha(0.080f), liveArea.getRight(), liveArea.getBottom(), false));
    g.fillRoundedRectangle(liveArea, 7.0f);
    g.setColour(juce::Colours::white.withAlpha(0.13f));
    g.drawRoundedRectangle(liveArea.reduced(0.5f), 7.0f, 0.65f);
    g.setColour((state.hot ? accent : state.chrome.text).withAlpha(state.hot ? 0.96f : 0.76f));
    g.setFont(juce::FontOptions(10.2f, juce::Font::bold));
    g.drawText(state.peakText, liveArea.reduced(7.0f, 0.0f).toNearestInt(), juce::Justification::centredRight);

    const auto meter = juce::Rectangle<float>(content.getX() + 6.0f,
                                              content.getY() + 3.5f,
                                              content.getWidth() - 12.0f,
                                              10.0f);
    if (state.drawTrackBackground)
    {
        g.setColour(state.chrome.ink.withAlpha(0.58f));
        g.fillRoundedRectangle(meter.expanded(8.0f, 6.0f), 9.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.42f), meter.getX(), meter.getY(),
                                               juce::Colours::white.withAlpha(0.095f), meter.getX(), meter.getBottom(), false));
        g.fillRoundedRectangle(meter.expanded(2.0f, 2.0f), 6.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.155f), meter.getX(), meter.getY(),
                                               state.chrome.ink.withAlpha(0.30f), meter.getRight(), meter.getBottom(), false));
        g.fillRoundedRectangle(meter, 5.0f);
    }

    const auto fillRight = juce::jmap(state.peakNorm, meter.getX(), meter.getRight());
    if (fillRight > meter.getX() + 1.0f)
    {
        const auto fill = meter.withRight(fillRight);
        g.setColour(accent.withAlpha(0.18f));
        g.fillRoundedRectangle(fill.expanded(0.0f, 4.5f), 7.0f);
        g.setGradientFill(juce::ColourGradient(accent.withAlpha(0.88f), fill.getX(), fill.getY(),
                                               juce::Colours::white.withAlpha(0.55f), fill.getRight(), fill.getBottom(), false));
        g.fillRoundedRectangle(fill, 5.0f);
    }

    if (state.drawTrackBackground)
    {
        g.setColour(juce::Colours::white.withAlpha(0.16f));
        g.drawRoundedRectangle(meter.reduced(0.5f), 5.0f, 0.55f);
    }

    const auto thumbX = juce::jmap(state.thumbNorm, meter.getX(), meter.getRight());
    const auto thumb = juce::Rectangle<float>(8.0f, 24.0f).withCentre({ thumbX, meter.getCentreY() });
    g.setColour(accent.withAlpha(0.18f));
    g.fillRoundedRectangle(thumb.expanded(3.0f, 2.0f), 7.0f);
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.46f), thumb.getX(), thumb.getY(),
                                           accent.withAlpha(0.18f), thumb.getRight(), thumb.getBottom(), false));
    g.fillRoundedRectangle(thumb, 5.0f);
    g.setColour(accent.withAlpha(0.56f));
    g.drawRoundedRectangle(thumb.expanded(1.5f), 6.0f, 0.85f);

    drawMeterScale(g, meter, state.chrome.text, state.trimDbToNorm);
}
}
