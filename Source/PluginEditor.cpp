#include "PluginEditor.h"
#include "Core/SuperVoxPreset.h"
#include "Parameters/SuperVoxParameters.h"
#include "UI/SuperVoxChrome.h"
#include "UI/SuperVoxUILayoutAdapter.h"
#include "UI/SuperVoxVisualScene.h"
#include "BinaryData.h"

#include <cmath>

namespace
{
constexpr auto pi = juce::MathConstants<float>::pi;
constexpr auto twoPi = juce::MathConstants<float>::twoPi;
#if SHOW_BLUEPRINT_OVERLAY
constexpr float blueprintOverlayAlpha = 0.30f;
#endif
constexpr int compactEditorWidth = 1180;
constexpr int compactEditorHeight = 664;
constexpr int topStripCropHeight = 24;
constexpr int compactDefaultHeight = compactEditorHeight - topStripCropHeight;
constexpr double generatedLayoutAspectRatio = 16.0 / 9.0;
constexpr int presetCommandSaveId = 10001;
constexpr int presetCommandOpenFolderId = 10002;
constexpr int userPresetItemIdBase = 20000;
constexpr auto generatedStaticChromeProperty = "generatedStaticChrome";
constexpr auto goPercentageReferenceText = "100%";

juce::Font makeGoPercentageFont(juce::Rectangle<float> textBounds,
                                float baseHeight,
                                float uniformScale)
{
    const auto horizontalInset = juce::jmax(0.5f, 2.0f * uniformScale);
    const auto verticalInset = juce::jmax(0.5f, 1.0f * uniformScale);
    const auto innerBounds = textBounds.reduced(horizontalInset, verticalInset);
    const juce::Font baseFont(juce::FontOptions(baseHeight, juce::Font::bold));
    const auto referenceBounds = juce::GlyphArrangement::getStringBounds(baseFont,
                                                                          goPercentageReferenceText);

    if (innerBounds.isEmpty() || referenceBounds.isEmpty())
        return baseFont;

    const auto widthFit = innerBounds.getWidth() / referenceBounds.getWidth();
    const auto heightFit = innerBounds.getHeight() / referenceBounds.getHeight();
    const auto fitScale = juce::jmin(1.0f, widthFit, heightFit) * 0.98f;
    return baseFont.withHeight(baseHeight * fitScale);
}

void drawGoPercentage(juce::Graphics& g,
                      const juce::String& percentage,
                      juce::Rectangle<int> textBounds,
                      float baseHeight,
                      float uniformScale)
{
    const auto bounds = textBounds.toFloat();
    const auto horizontalInset = juce::jmax(0.5f, 2.0f * uniformScale);
    const auto verticalInset = juce::jmax(0.5f, 1.0f * uniformScale);
    const auto innerBounds = bounds.reduced(horizontalInset, verticalInset);
    const auto font = makeGoPercentageFont(bounds, baseHeight, uniformScale);

    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText(font, percentage, 0.0f, 0.0f);
    const auto glyphBounds = glyphs.getBoundingBox(0, glyphs.getNumGlyphs(), true);
    glyphs.moveRangeOfGlyphs(0,
                            glyphs.getNumGlyphs(),
                            innerBounds.getCentreX() - glyphBounds.getCentreX(),
                            innerBounds.getCentreY() - glyphBounds.getCentreY());

    juce::Graphics::ScopedSaveState saved(g);
    g.reduceClipRegion(textBounds);
    glyphs.draw(g);
}

juce::String cn(const char* text)
{
    return juce::String(juce::CharPointer_UTF8(text));
}

juce::Colour sunsetGold() { return juce::Colour::fromRGB(255, 214, 92); }
juce::Colour sunsetCyan() { return juce::Colour::fromRGB(94, 224, 255); }
juce::Colour ink() { return juce::Colour::fromRGB(4, 18, 35); }
juce::Colour text() { return juce::Colour::fromRGB(255, 255, 250); }
juce::Colour muted() { return juce::Colour::fromRGB(215, 237, 255); }
juce::Colour cyberBlue() { return juce::Colour::fromRGB(42, 164, 255); }
juce::Colour musicGold() { return juce::Colour::fromRGB(255, 203, 86); }
juce::Colour warmRose() { return juce::Colour::fromRGB(255, 236, 180); }

struct PresetPopupInfo
{
    juce::String description;
};

PresetPopupInfo findPresetPopupInfo(const juce::String& itemText)
{
    const auto matchesPresetName = [&itemText] (const auto& preset)
    {
        return itemText == juce::String(preset.displayNameEn)
            || itemText == juce::String(juce::CharPointer_UTF8(preset.displayNameCn));
    };

    for (const auto& preset : supervox::core::kStreamerPresets)
        if (matchesPresetName(preset))
            return { juce::String(juce::CharPointer_UTF8(preset.descriptionCn)) };

    for (const auto& preset : supervox::core::kMusicPresets)
        if (matchesPresetName(preset))
            return { juce::String(juce::CharPointer_UTF8(preset.descriptionCn)) };

    return {};
}

void drawChevronIcon(juce::Graphics& g,
                     juce::Rectangle<float> bounds,
                     bool pointsRight,
                     juce::Colour colour,
                     float stroke = 1.55f)
{
    const auto size = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.48f;
    const auto c = bounds.getCentre();
    const auto lineWeight = juce::jmax(1.35f, stroke * 0.82f);
    const auto tipX = c.x + (pointsRight ? size * 0.36f : -size * 0.36f);
    const auto tailX = c.x + (pointsRight ? -size * 0.34f : size * 0.34f);
    const auto neckX = c.x + (pointsRight ? size * 0.10f : -size * 0.10f);
    const auto headBackX = c.x + (pointsRight ? size * 0.12f : -size * 0.12f);

    juce::Path arrow;
    arrow.startNewSubPath(tailX, c.y);
    arrow.lineTo(neckX, c.y);

    if (pointsRight)
    {
        arrow.startNewSubPath(headBackX, c.y - size * 0.24f);
        arrow.lineTo(tipX, c.y);
        arrow.lineTo(headBackX, c.y + size * 0.24f);
    }
    else
    {
        arrow.startNewSubPath(headBackX, c.y - size * 0.24f);
        arrow.lineTo(tipX, c.y);
        arrow.lineTo(headBackX, c.y + size * 0.24f);
    }

    const auto glow = colour.interpolatedWith(juce::Colours::white, 0.36f);
    g.setColour(glow.withAlpha(0.16f));
    g.strokePath(arrow, juce::PathStrokeType(lineWeight + 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour(colour.withAlpha(0.76f));
    g.strokePath(arrow, juce::PathStrokeType(lineWeight, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    auto highlight = arrow;
    highlight.applyTransform(juce::AffineTransform::translation(0.0f, -0.75f));
    g.setColour(juce::Colours::white.withAlpha(0.30f));
    g.strokePath(highlight, juce::PathStrokeType(juce::jmax(0.55f, lineWeight * 0.38f),
                                                juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));
}

juce::Rectangle<int> scaleRect(juce::Rectangle<int> canvas,
                               float x,
                               float y,
                               float w,
                               float h) noexcept
{
    return {
        canvas.getX() + juce::roundToInt(canvas.getWidth() * x),
        canvas.getY() + juce::roundToInt(canvas.getHeight() * y),
        juce::roundToInt(canvas.getWidth() * w),
        juce::roundToInt(canvas.getHeight() * h)
    };
}

void styleCombo(juce::ComboBox& box)
{
    box.setJustificationType(juce::Justification::centred);
    box.setColour(juce::ComboBox::backgroundColourId, ink().withAlpha(0.16f));
    box.setColour(juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha(0.35f));
    box.setColour(juce::ComboBox::textColourId, text().withAlpha(0.99f));
    box.setColour(juce::PopupMenu::backgroundColourId, ink().withAlpha(0.96f));
    box.setColour(juce::PopupMenu::textColourId, text().withAlpha(0.88f));
    box.setColour(juce::PopupMenu::highlightedTextColourId, text().withAlpha(0.96f));
    box.setColour(juce::PopupMenu::highlightedBackgroundColourId, sunsetCyan().withAlpha(0.24f));
}

void stylePopupColours(juce::ComboBox& box, juce::Colour accent)
{
    box.setColour(juce::PopupMenu::backgroundColourId, ink().withAlpha(0.96f));
    box.setColour(juce::PopupMenu::textColourId, text().withAlpha(0.88f));
    box.setColour(juce::PopupMenu::highlightedTextColourId, text().withAlpha(0.97f));
    box.setColour(juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha(0.25f));
}

void styleButton(juce::Button& button)
{
    button.setColour(juce::TextButton::buttonColourId, ink().withAlpha(0.10f));
    button.setColour(juce::TextButton::buttonOnColourId, sunsetGold().withAlpha(0.95f));
    button.setColour(juce::TextButton::textColourOffId, text());
    button.setColour(juce::TextButton::textColourOnId, ink());
    button.setColour(juce::ToggleButton::textColourId, text());
    button.setColour(juce::ToggleButton::tickColourId, sunsetGold());
    button.setColour(juce::ToggleButton::tickDisabledColourId, muted().withAlpha(0.55f));
}

void setBoolParameter(juce::AudioProcessorValueTreeState& apvts, const char* parameterId, bool enabled)
{
    if (auto* parameter = apvts.getParameter(parameterId))
    {
        const auto target = enabled ? 1.0f : 0.0f;
        if (std::abs(parameter->getValue() - target) < 0.0001f)
            return;

        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(target);
        parameter->endChangeGesture();
    }
}

void setPlainParameter(juce::AudioProcessorValueTreeState& apvts, const char* parameterId, float plainValue)
{
    if (auto* parameter = apvts.getParameter(parameterId))
    {
        const auto target = juce::jlimit(0.0f, 1.0f, parameter->convertTo0to1(plainValue));
        if (std::abs(parameter->getValue() - target) < 0.0001f)
            return;

        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(target);
        parameter->endChangeGesture();
    }
}

int parseRouteDescription(const juce::var& description) noexcept
{
    const auto textValue = description.toString();
    if (! textValue.startsWith("route:"))
        return -1;

    return juce::jlimit(0, 4, textValue.fromFirstOccurrenceOf("route:", false, false).getIntValue());
}

juce::Rectangle<int> removeSection(juce::Rectangle<int>& area, float fraction, int gap) noexcept
{
    const auto h = juce::roundToInt(static_cast<float>(area.getHeight()) * fraction);
    auto section = area.removeFromTop(h);
    area.removeFromTop(gap);
    return section;
}

void styleSlider(juce::Slider& slider)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setRotaryParameters(pi * 1.20f, pi * 2.80f, true);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 18);
    slider.setColour(juce::Slider::rotarySliderFillColourId, sunsetGold());
    slider.setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour::fromRGB(63, 139, 183).withAlpha(0.62f));
    slider.setColour(juce::Slider::trackColourId, sunsetGold());
    slider.setColour(juce::Slider::backgroundColourId, ink().withAlpha(0.28f));
    slider.setColour(juce::Slider::thumbColourId, sunsetGold());
    slider.setColour(juce::Slider::textBoxTextColourId, text().withAlpha(0.98f));
    slider.setColour(juce::Slider::textBoxBackgroundColourId, ink().withAlpha(0.30f));
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::white.withAlpha(0.24f));
    slider.setMouseDragSensitivity(190);
}

void styleSliderTheme(juce::Slider& slider, juce::Colour accent, juce::Colour accent2)
{
    const auto warmTheme = accent.getRed() > accent.getBlue();
    const auto calmAccent = accent.interpolatedWith(text(), warmTheme ? 0.30f : 0.25f);
    const auto calmAccent2 = accent2.interpolatedWith(text(), warmTheme ? 0.35f : 0.32f);
    const auto shell = ink().interpolatedWith(calmAccent, warmTheme ? 0.068f : 0.082f);
    slider.setColour(juce::Slider::rotarySliderFillColourId, calmAccent);
    slider.setColour(juce::Slider::rotarySliderOutlineColourId, calmAccent2.withAlpha(warmTheme ? 0.34f : 0.32f));
    slider.setColour(juce::Slider::trackColourId, calmAccent2);
    slider.setColour(juce::Slider::backgroundColourId, shell.withAlpha(0.28f));
    slider.setColour(juce::Slider::thumbColourId, calmAccent);
    slider.setColour(juce::Slider::textBoxTextColourId, text().withAlpha(0.96f));
    slider.setColour(juce::Slider::textBoxBackgroundColourId, shell.withAlpha(0.40f));
    slider.setColour(juce::Slider::textBoxOutlineColourId, calmAccent.withAlpha(warmTheme ? 0.16f : 0.15f));
}

void styleHorizontalFader(juce::Slider& slider)
{
    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour(juce::Slider::trackColourId, sunsetCyan().withAlpha(0.98f));
    slider.setColour(juce::Slider::backgroundColourId, ink().withAlpha(0.24f));
    slider.setColour(juce::Slider::thumbColourId, juce::Colours::white.withAlpha(0.95f));
    slider.setMouseDragSensitivity(220);
}

void makeTransparentHitSlider(juce::Slider& slider)
{
    slider.setColour(juce::Slider::trackColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::backgroundColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::thumbColourId, juce::Colours::transparentBlack);
}

float dbToMeterNorm(float db) noexcept
{
    if (db <= -60.0f)
        return 0.0f;

    return juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f);
}

float trimDbToFaderNorm(float db) noexcept
{
    if (db <= -59.95f)
        return 0.0f;

    return juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 72.0f);
}

juce::String formatTrimDb(float value)
{
    if (value <= -59.95f)
        return "-inf dB";

    return (value >= 0.0f ? "+" : "") + juce::String(value, 1) + " dB";
}

struct GoTypographyFace
{
    juce::String name;
    juce::String style;
};

GoTypographyFace getGoTypographyFace()
{
    static const auto selectedFace = []()
    {
        const auto names = juce::Font::findAllTypefaceNames();
        const std::array<GoTypographyFace, 9> candidates {{
            { "SF Pro Rounded", "Semibold" },
            { ".AppleSystemUIFontRounded", "Semibold" },
            { "Avenir Next", "Demi Bold" },
            { "Avenir Next Rounded", "Demi Bold" },
            { "Avenir", "Heavy" },
            { "Helvetica Neue", "Medium" },
            { "Arial Rounded MT Bold", "Regular" },
            { juce::Font::getDefaultSansSerifFontName(), "Bold" },
            { "Arial", "Bold" }
        }};

        for (const auto& candidate : candidates)
            if (names.contains(candidate.name, true))
                return candidate;

        return GoTypographyFace {};
    }();

    return selectedFace;
}

juce::Font makeGoTypographyFont(float height, float tracking = 0.0f)
{
    const auto face = getGoTypographyFace();
    auto options = face.name.isNotEmpty()
        ? juce::FontOptions(face.name, face.style, height)
        : juce::FontOptions(height, juce::Font::bold);

    return juce::Font(options.withKerningFactor(tracking));
}

#if SHOW_BLUEPRINT_OVERLAY
juce::File findBlueprintRoot()
{
    const std::array<juce::File, 4> candidates {{
        juce::File("/Users/warsx/X-Lee/plugin design by xlee/Super Vox/ui/3/Blueprints"),
        juce::File("/Users/warsx/X-Lee/plugin design by xlee/Super Vox/ui/Folder3/Blueprints"),
        juce::File::getCurrentWorkingDirectory().getChildFile("Resources/UIConcept/Blueprints"),
        juce::File::getCurrentWorkingDirectory().getParentDirectory().getChildFile("Resources/UIConcept/Blueprints")
    }};

    for (const auto& candidate : candidates)
        if (candidate.isDirectory())
            return candidate;

    return candidates.front();
}
#endif

juce::Image loadBinaryImage(const char* data, int size)
{
    if (data == nullptr || size <= 0)
        return {};

    return juce::ImageFileFormat::loadFrom(data, static_cast<size_t>(size));
}

void drawAlphaOverlay(juce::Graphics& g, const juce::Image& image, juce::Rectangle<float> bounds, float opacity)
{
    if (! image.isValid() || bounds.isEmpty())
        return;

    juce::Graphics::ScopedSaveState saved(g);
    g.setOpacity(juce::jlimit(0.0f, 1.0f, opacity));
    g.drawImage(image, bounds, juce::RectanglePlacement::stretchToFit, false);
}

void drawNineSliceAlphaOverlay(juce::Graphics& g,
                               const juce::Image& image,
                               juce::Rectangle<float> bounds,
                               float opacity,
                               int sourceSliceX,
                               int sourceSliceY)
{
    if (! image.isValid() || bounds.isEmpty())
        return;

    auto dest = bounds.getSmallestIntegerContainer();
    if (dest.getWidth() < 4 || dest.getHeight() < 4)
        return;

    const auto iw = image.getWidth();
    const auto ih = image.getHeight();
    const auto sx = juce::jlimit(2, juce::jmax(2, iw / 2 - 1), sourceSliceX);
    const auto sy = juce::jlimit(2, juce::jmax(2, ih / 2 - 1), sourceSliceY);
    const auto dx = juce::jmin(sx, juce::jmax(2, dest.getWidth() / 2 - 1));
    const auto dy = juce::jmin(sy, juce::jmax(2, dest.getHeight() / 2 - 1));

    const auto srcMidW = juce::jmax(1, iw - sx * 2);
    const auto srcMidH = juce::jmax(1, ih - sy * 2);
    const auto dstMidW = juce::jmax(1, dest.getWidth() - dx * 2);
    const auto dstMidH = juce::jmax(1, dest.getHeight() - dy * 2);

    auto draw = [&] (int dx0, int dy0, int dw, int dh, int sx0, int sy0, int sw, int sh)
    {
        if (dw > 0 && dh > 0 && sw > 0 && sh > 0)
            g.drawImage(image, dx0, dy0, dw, dh, sx0, sy0, sw, sh, false);
    };

    juce::Graphics::ScopedSaveState saved(g);
    g.setOpacity(juce::jlimit(0.0f, 1.0f, opacity));

    const auto x = dest.getX();
    const auto y = dest.getY();
    const auto r = dest.getRight();
    const auto b = dest.getBottom();

    draw(x, y, dx, dy, 0, 0, sx, sy);
    draw(x + dx, y, dstMidW, dy, sx, 0, srcMidW, sy);
    draw(r - dx, y, dx, dy, iw - sx, 0, sx, sy);

    draw(x, y + dy, dx, dstMidH, 0, sy, sx, srcMidH);
    draw(x + dx, y + dy, dstMidW, dstMidH, sx, sy, srcMidW, srcMidH);
    draw(r - dx, y + dy, dx, dstMidH, iw - sx, sy, sx, srcMidH);

    draw(x, b - dy, dx, dy, 0, ih - sy, sx, sy);
    draw(x + dx, b - dy, dstMidW, dy, sx, ih - sy, srcMidW, sy);
    draw(r - dx, b - dy, dx, dy, iw - sx, ih - sy, sx, sy);
}

}

SuperVoxAudioProcessorEditor::RouteDragHandle::RouteDragHandle(SuperVoxAudioProcessorEditor& ownerIn, int moduleIdIn)
    : owner(ownerIn), moduleId(moduleIdIn)
{
    setInterceptsMouseClicks(true, false);
}

void SuperVoxAudioProcessorEditor::RouteDragHandle::paint(juce::Graphics& g)
{
    if (! highlighted)
        return;

    const auto b = getLocalBounds().toFloat().reduced(3.0f);
    g.setColour(owner.getModeAccent().withAlpha(0.28f));
    g.drawRoundedRectangle(b, 22.0f, 2.0f);
}

void SuperVoxAudioProcessorEditor::RouteDragHandle::mouseDown(const juce::MouseEvent&)
{
    draggingStarted = false;
}

void SuperVoxAudioProcessorEditor::RouteDragHandle::mouseDrag(const juce::MouseEvent& event)
{
    if (draggingStarted || event.getDistanceFromDragStart() < 4)
        return;

    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this))
    {
        draggingStarted = true;
        container->startDragging(juce::String("route:") + juce::String(moduleId), this, juce::ScaledImage(), false, nullptr, &event.source);
    }
}

void SuperVoxAudioProcessorEditor::RouteDragHandle::mouseUp(const juce::MouseEvent&)
{
    draggingStarted = false;
}

bool SuperVoxAudioProcessorEditor::RouteDragHandle::isInterestedInDragSource(const SourceDetails& details)
{
    return details.description.toString().startsWith("route:");
}

void SuperVoxAudioProcessorEditor::RouteDragHandle::itemDragEnter(const SourceDetails&)
{
    highlighted = true;
    repaint();
}

void SuperVoxAudioProcessorEditor::RouteDragHandle::itemDragExit(const SourceDetails&)
{
    highlighted = false;
    repaint();
}

void SuperVoxAudioProcessorEditor::RouteDragHandle::itemDropped(const SourceDetails& details)
{
    highlighted = false;
    draggingStarted = false;
    owner.handleRouteDrop(parseRouteDescription(details.description), owner.getRouteSlotForModule(moduleId));
    repaint();
}

void SuperVoxAudioProcessorEditor::RotaryLookAndFeel::drawRotarySlider(juce::Graphics& g,
                                                                       int x,
                                                                       int y,
                                                                       int width,
                                                                       int height,
                                                                       float sliderPos,
                                                                       float rotaryStartAngle,
                                                                       float rotaryEndAngle,
                                                                       juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                               static_cast<float>(width), static_cast<float>(height)).reduced(6.0f);
    const auto radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    const auto accent = slider.findColour(juce::Slider::rotarySliderFillColourId);
    const auto accent2 = slider.findColour(juce::Slider::trackColourId);

    if (slider.getName() != "GO_MACRO")
    {
        const auto knobArea = bounds.withTrimmedBottom(12.0f);
        const auto smallRadius = juce::jmin(knobArea.getWidth(), knobArea.getHeight()) * 0.5f;
        const auto knob = juce::Rectangle<float>(smallRadius * 1.36f, smallRadius * 1.36f).withCentre(knobArea.getCentre());
        const auto knobCentre = knob.getCentre();
        const auto trackRadius = juce::jmax(8.0f, knob.getWidth() * 0.56f);
        const auto arcStroke = juce::jlimit(2.2f, 4.0f, knob.getWidth() * 0.078f);
        const auto warmTint = accent.interpolatedWith(juce::Colour::fromRGB(255, 232, 184), 0.34f);
        const auto glassCore = ink().interpolatedWith(warmTint, 0.16f);

        for (int i = 0; i < 4; ++i)
        {
            g.setColour(accent.withAlpha(0.038f - static_cast<float>(i) * 0.007f));
            g.fillEllipse(knob.expanded(2.8f + static_cast<float>(i) * 3.8f));
        }

        g.setColour(juce::Colours::black.withAlpha(0.20f));
        g.fillEllipse(knob.translated(0.0f, 3.0f).expanded(1.6f));
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.19f), knob.getX() + knob.getWidth() * 0.26f, knob.getY(),
                                               juce::Colours::black.withAlpha(0.31f), knob.getRight(), knob.getBottom(), true));
        g.fillEllipse(knob.expanded(0.8f));
        g.setGradientFill(juce::ColourGradient(warmTint.withAlpha(0.34f), knob.getX(), knob.getY(),
                                               glassCore.withAlpha(0.64f), knob.getRight(), knob.getBottom(), false));
        g.fillEllipse(knob.reduced(2.2f));
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.20f), knob.getX() + knob.getWidth() * 0.32f, knob.getY() + knob.getHeight() * 0.16f,
                                               glassCore.withAlpha(0.08f), knob.getCentreX(), knob.getCentreY(), true));
        g.fillEllipse(knob.reduced(6.0f));
        g.setGradientFill(juce::ColourGradient(glassCore.withAlpha(0.30f), knob.getCentreX(), knob.getY() + knob.getHeight() * 0.20f,
                                               juce::Colours::black.withAlpha(0.16f), knob.getCentreX(), knob.getBottom(), true));
        g.fillEllipse(knob.reduced(9.0f));
        g.setGradientFill(juce::ColourGradient(juce::Colours::transparentBlack, knob.getCentreX(), knob.getY() + knob.getHeight() * 0.28f,
                                               juce::Colours::black.withAlpha(0.20f), knob.getCentreX(), knob.getBottom(), false));
        g.fillEllipse(knob.reduced(3.2f));

        const auto warmKnob = accent.getRed() > accent.getBlue();
        drawAlphaOverlay(g, warmKnob ? owner->goldUi2KnobCenterOverlay : owner->blueUi2KnobCenterOverlay,
                         knob.reduced(4.6f), 0.92f);
        drawAlphaOverlay(g, warmKnob ? owner->goldUi2KnobRingOverlay : owner->blueUi2KnobRingOverlay,
                         knob.expanded(1.8f), 0.88f);
        if (knob.getWidth() >= 46.0f)
            drawAlphaOverlay(g, owner->ui2OutputKnobOverlay, knob.reduced(2.0f), 0.34f);

        juce::Path track;
        track.addCentredArc(knobCentre.x, knobCentre.y, trackRadius, trackRadius, 0.0f,
                            rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(juce::Colours::black.withAlpha(0.34f));
        g.strokePath(track, juce::PathStrokeType(arcStroke + 1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(juce::Colours::white.withAlpha(0.080f));
        g.strokePath(track, juce::PathStrokeType(arcStroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path value;
        value.addCentredArc(knobCentre.x, knobCentre.y, trackRadius, trackRadius, 0.0f,
                            rotaryStartAngle, angle, true);
        g.setColour(accent.withAlpha(0.105f));
        g.strokePath(value, juce::PathStrokeType(arcStroke + 2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setGradientFill(juce::ColourGradient(accent.withAlpha(0.78f), knob.getX(), knob.getY(),
                                               accent2.withAlpha(0.50f), knob.getRight(), knob.getBottom(), false));
        g.strokePath(value, juce::PathStrokeType(arcStroke + 0.45f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const auto marker = knobCentre + juce::Point<float>(std::cos(angle - pi * 0.5f), std::sin(angle - pi * 0.5f)) * (trackRadius - 5.0f);
        g.setColour(juce::Colours::white.withAlpha(0.84f));
        g.fillEllipse(marker.x - 2.0f, marker.y - 2.0f, 4.0f, 4.0f);
        g.setColour(accent.withAlpha(0.38f));
        g.drawEllipse(marker.x - 3.4f, marker.y - 3.4f, 6.8f, 6.8f, 0.70f);
        g.setColour(accent.withAlpha(0.30f));
        g.drawEllipse(knob.reduced(0.8f), 1.0f);
        g.setColour(juce::Colours::white.withAlpha(0.27f));
        g.drawEllipse(knob.reduced(4.2f), 0.85f);
        juce::ignoreUnused(slider);
        return;
    }

    const auto active = juce::jlimit(0.0f, 1.0f, sliderPos);

    for (int i = 0; i < 7; ++i)
    {
        const auto grow = 7.0f + static_cast<float>(i) * (9.0f + active * 4.0f);
        g.setColour(accent.withAlpha((0.090f + active * 0.075f) * (1.0f - static_cast<float>(i) * 0.115f)));
        g.fillEllipse(bounds.expanded(grow));
    }

    g.setColour(juce::Colours::white.withAlpha(0.28f + active * 0.18f));
    g.drawEllipse(bounds.reduced(3.0f), 1.4f);
    g.setColour(accent.withAlpha(0.32f + active * 0.28f));
    g.drawEllipse(bounds.reduced(8.0f), 1.2f);
    g.setColour(accent2.withAlpha(0.16f + active * 0.20f));
    g.drawEllipse(bounds.reduced(15.0f), 0.9f);

    for (int i = 0; i < 10; ++i)
    {
        const auto n = static_cast<float>(i) / 9.0f;
        const auto y = bounds.getY() + radius * (1.18f + n * 0.42f);
        const auto span = radius * (0.62f + std::sin(n * twoPi) * 0.18f);
        juce::Path filament;
        filament.startNewSubPath(centre.x - span, y);
        filament.cubicTo(centre.x - span * 0.25f, y - radius * (0.14f + n * 0.05f),
                         centre.x + span * 0.22f, y + radius * 0.08f,
                         centre.x + span, y - radius * 0.04f);
        g.setColour((i & 1 ? accent2 : accent).withAlpha(0.11f + active * 0.16f));
        g.strokePath(filament, juce::PathStrokeType(0.7f + active * 0.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    juce::Path track;
    track.addCentredArc(centre.x, centre.y, radius - 14.0f, radius - 14.0f, 0.0f,
                        rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(juce::Colours::white.withAlpha(0.26f));
    g.strokePath(track, juce::PathStrokeType(8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc(centre.x, centre.y, radius - 14.0f, radius - 14.0f, 0.0f,
                        rotaryStartAngle, angle, true);
    g.setGradientFill(juce::ColourGradient(accent, bounds.getX(), bounds.getY(),
                                           juce::Colours::white.withAlpha(0.96f), bounds.getRight(), bounds.getBottom(), false));
    g.strokePath(value, juce::PathStrokeType(10.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const auto pointer = centre + juce::Point<float>(std::cos(angle - pi * 0.5f), std::sin(angle - pi * 0.5f)) * (radius - 29.0f);
    g.setColour(text().withAlpha(0.96f));
    g.fillEllipse(pointer.x - 4.5f, pointer.y - 4.5f, 9.0f, 9.0f);

    juce::ignoreUnused(slider);
}

void SuperVoxAudioProcessorEditor::RotaryLookAndFeel::drawButtonBackground(juce::Graphics& g,
                                                                           juce::Button& button,
                                                                           const juce::Colour& backgroundColour,
                                                                           bool shouldDrawButtonAsHighlighted,
                                                                           bool shouldDrawButtonAsDown)
{
    juce::ignoreUnused(backgroundColour);
    if (static_cast<bool>(button.getProperties().getWithDefault(generatedStaticChromeProperty, false)))
        return;

    const auto b = button.getLocalBounds().toFloat().reduced(1.0f);
    const auto on = button.getToggleState();
    const auto forceActiveVisual = static_cast<bool>(button.getProperties().getWithDefault("forceActiveVisual", false));
    const auto visualOn = on || forceActiveVisual;
    const auto navButton = button.getName() == "ADVANCED_NAV";
    if (navButton)
    {
        const auto radius = b.getHeight() * 0.45f;
        const auto navAlpha = shouldDrawButtonAsDown ? 0.092f : shouldDrawButtonAsHighlighted ? 0.068f : 0.036f;
        const auto accent = button.findColour(juce::TextButton::buttonOnColourId);

        g.setColour(ink().withAlpha(0.010f));
        g.fillRoundedRectangle(b.translated(0.0f, 1.2f).expanded(0.4f, 0.1f), radius + 1.0f);
        g.setColour(accent.withAlpha(shouldDrawButtonAsHighlighted ? 0.030f : 0.012f));
        g.fillRoundedRectangle(b.expanded(0.7f, 0.4f), radius + 1.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(navAlpha),
                                               b.getX(),
                                               b.getY(),
                                               ink().withAlpha(navAlpha * 0.18f),
                                               b.getRight(),
                                               b.getBottom(),
                                               false));
        g.fillRoundedRectangle(b, radius);
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.115f + (shouldDrawButtonAsHighlighted ? 0.040f : 0.0f)),
                                               b.getCentreX(),
                                               b.getY(),
                                               juce::Colours::transparentWhite,
                                               b.getCentreX(),
                                               b.getCentreY(),
                                               false));
        g.fillRoundedRectangle(b.reduced(2.0f), radius - 1.0f);
        g.setColour(juce::Colours::white.withAlpha(0.205f + (shouldDrawButtonAsHighlighted ? 0.045f : 0.0f)));
        g.drawRoundedRectangle(b.reduced(0.5f), radius, 0.72f);
        g.setColour(accent.withAlpha(0.082f + (shouldDrawButtonAsHighlighted ? 0.035f : 0.0f)));
        g.drawRoundedRectangle(b.reduced(1.5f), radius - 1.0f, 0.55f);
        return;
    }

    const auto interaction = shouldDrawButtonAsDown ? 1.0f : shouldDrawButtonAsHighlighted ? 0.58f : 0.0f;
    const auto alpha = visualOn ? 0.50f : shouldDrawButtonAsDown ? 0.405f : shouldDrawButtonAsHighlighted ? 0.335f : 0.19f;
    const auto accent = on ? button.findColour(juce::TextButton::buttonOnColourId) : sunsetCyan();

    g.setColour(ink().withAlpha(0.155f));
    g.fillRoundedRectangle(b.translated(0.0f, shouldDrawButtonAsDown ? 1.8f : 2.8f).expanded(1.4f, 0.7f), b.getHeight() * 0.45f);
    g.setColour(accent.withAlpha(alpha * (0.23f + interaction * 0.115f)));
    g.fillRoundedRectangle(b.expanded(1.3f, 0.7f), b.getHeight() * 0.45f);
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(alpha * (0.62f + interaction * 0.08f)), b.getX(), b.getY(),
                                           ink().withAlpha(alpha * (1.18f - interaction * 0.18f)), b.getRight(), b.getBottom(), false));
    g.fillRoundedRectangle(b, b.getHeight() * 0.45f);
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha((visualOn ? 0.36f : 0.19f) + interaction * 0.035f), b.getCentreX(), b.getY(),
                                           juce::Colours::transparentWhite, b.getCentreX(), b.getCentreY(), false));
    g.fillRoundedRectangle(b.reduced(2.0f), b.getHeight() * 0.40f);
    g.setGradientFill(juce::ColourGradient(juce::Colours::transparentBlack, b.getCentreX(), b.getY() + b.getHeight() * 0.30f,
                                           juce::Colours::black.withAlpha(visualOn ? 0.13f : 0.08f), b.getCentreX(), b.getBottom(), false));
    g.fillRoundedRectangle(b.reduced(2.0f), b.getHeight() * 0.40f);
    g.setColour(juce::Colours::white.withAlpha(visualOn ? 0.58f : shouldDrawButtonAsHighlighted ? 0.37f : 0.26f));
    g.drawRoundedRectangle(b.reduced(0.5f), b.getHeight() * 0.45f, 0.85f);
    g.setColour(accent.withAlpha(visualOn ? 0.64f : shouldDrawButtonAsHighlighted ? 0.42f : 0.30f));
    g.drawLine(b.getX() + b.getHeight() * 0.48f, b.getY() + 1.0f,
               b.getRight() - b.getHeight() * 0.48f, b.getY() + 1.0f, 0.9f);
    g.setColour(juce::Colours::black.withAlpha(0.16f));
    g.drawLine(b.getX() + b.getHeight() * 0.48f, b.getBottom() - 1.0f,
               b.getRight() - b.getHeight() * 0.48f, b.getBottom() - 1.0f, 0.8f);
}

void SuperVoxAudioProcessorEditor::RotaryLookAndFeel::drawButtonText(juce::Graphics& g,
                                                                     juce::TextButton& button,
                                                                     bool shouldDrawButtonAsHighlighted,
                                                                     bool shouldDrawButtonAsDown)
{
    juce::ignoreUnused(shouldDrawButtonAsDown);
    const auto generatedChrome = static_cast<bool>(button.getProperties().getWithDefault(generatedStaticChromeProperty, false));
    const auto h = static_cast<float>(button.getHeight());
    const auto visualOn = button.getToggleState()
        || static_cast<bool>(button.getProperties().getWithDefault("forceActiveVisual", false));

    if (button.getName() == "ADVANCED_NAV" || button.getName() == "BACK_NAV")
    {
        if (generatedChrome && button.getName() == "ADVANCED_NAV")
            return;

        const auto iconBounds = button.getLocalBounds().toFloat().reduced(button.getHeight() * 0.26f, button.getHeight() * 0.18f);
        const auto iconColour = (visualOn ? ink() : text()).withAlpha(shouldDrawButtonAsHighlighted ? 0.96f : 0.84f);
        drawChevronIcon(g, iconBounds, button.getName() == "ADVANCED_NAV", iconColour, 1.75f);
        return;
    }

    g.setFont(juce::FontOptions(juce::jlimit(11.1f, 13.1f, h * 0.36f), juce::Font::bold));
    g.setColour((visualOn ? ink() : text()).withAlpha(generatedChrome ? 0.88f : (shouldDrawButtonAsHighlighted ? 0.96f : 0.88f)));
    g.drawText(button.getButtonText(), button.getLocalBounds().reduced(8, 3), juce::Justification::centred);
}

void SuperVoxAudioProcessorEditor::RotaryLookAndFeel::drawToggleButton(juce::Graphics& g,
                                                                       juce::ToggleButton& button,
                                                                       bool shouldDrawButtonAsHighlighted,
                                                                       bool shouldDrawButtonAsDown)
{
    const auto b = button.getLocalBounds().toFloat().reduced(1.0f);
    const auto on = button.getToggleState();
    const auto generatedChrome = static_cast<bool>(button.getProperties().getWithDefault(generatedStaticChromeProperty, false));

    if (generatedChrome)
    {
        if (button.getName() == "GLOBAL_MUTE_BUTTON")
            return;

        const auto halfW = b.getWidth() * 0.5f;
        g.setFont(juce::FontOptions(juce::jlimit(10.9f, 12.7f, b.getHeight() * 0.35f), juce::Font::bold));
        g.setColour(text().withAlpha(on ? 0.62f : 0.96f));
        g.drawText("EN", b.withWidth(halfW).toNearestInt(), juce::Justification::centred);
        g.setColour(text().withAlpha(on ? 0.96f : 0.62f));
        g.drawText(cn(reinterpret_cast<const char*> (u8"中文")),
                   b.withX(b.getCentreX()).withWidth(halfW).toNearestInt(),
                   juce::Justification::centred);
        return;
    }

    const auto muteButton = button.getName() == "GLOBAL_MUTE_BUTTON";
    const auto accent = on ? (muteButton ? juce::Colour::fromRGB(255, 76, 88) : sunsetGold()) : sunsetCyan();
    const auto alpha = on ? 0.48f : shouldDrawButtonAsDown ? 0.36f : shouldDrawButtonAsHighlighted ? 0.30f : 0.20f;

    if (button.getName() == "LANGUAGE_SWITCH")
    {
        const auto radius = b.getHeight() * 0.45f;
        g.setColour(ink().withAlpha(0.10f));
        g.fillRoundedRectangle(b.translated(0.0f, 2.0f), radius);
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.12f), b.getX(), b.getY(),
                                               sunsetCyan().withAlpha(0.10f), b.getRight(), b.getBottom(), false));
        g.fillRoundedRectangle(b, radius);
        g.setColour(sunsetCyan().withAlpha(0.28f));
        g.drawRoundedRectangle(b.reduced(0.5f), radius, 1.0f);

        const auto halfW = b.getWidth() * 0.5f;
        const auto selected = juce::Rectangle<float>(halfW - 5.0f, b.getHeight() - 7.0f)
            .withPosition(on ? b.getCentreX() + 3.0f : b.getX() + 3.0f, b.getY() + 3.5f);
        g.setGradientFill(juce::ColourGradient((on ? sunsetGold() : sunsetCyan()).withAlpha(0.46f),
                                               selected.getX(), selected.getY(),
                                               juce::Colours::white.withAlpha(0.16f),
                                               selected.getRight(), selected.getBottom(), false));
        g.fillRoundedRectangle(selected, selected.getHeight() * 0.45f);

        g.setFont(juce::FontOptions(juce::jlimit(10.9f, 12.7f, b.getHeight() * 0.35f), juce::Font::bold));
        g.setColour(text().withAlpha(on ? 0.62f : 0.96f));
        g.drawText("EN", b.withWidth(halfW).toNearestInt(), juce::Justification::centred);
        g.setColour(text().withAlpha(on ? 0.96f : 0.62f));
        g.drawText(cn(reinterpret_cast<const char*> (u8"中文")),
                   b.withX(b.getCentreX()).withWidth(halfW).toNearestInt(),
                   juce::Justification::centred);
        return;
    }

    g.setColour(ink().withAlpha(0.07f));
    g.fillRoundedRectangle(b.translated(0.0f, 2.0f), b.getHeight() * 0.42f);
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(alpha), b.getX(), b.getY(),
                                           accent.withAlpha(alpha * 0.86f), b.getRight(), b.getBottom(), false));
    g.fillRoundedRectangle(b, b.getHeight() * 0.45f);
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(on ? 0.30f : 0.16f), b.getCentreX(), b.getY(),
                                           juce::Colours::transparentWhite, b.getCentreX(), b.getCentreY(), false));
    g.fillRoundedRectangle(b.reduced(2.0f), b.getHeight() * 0.40f);
    g.setColour(juce::Colours::white.withAlpha(on ? 0.70f : 0.42f));
    g.drawRoundedRectangle(b.reduced(0.5f), b.getHeight() * 0.45f, 1.0f);
    g.setColour(accent.withAlpha(on ? 0.58f : 0.34f));
    g.drawLine(b.getX() + b.getHeight() * 0.44f, b.getY() + 1.0f,
               b.getRight() - b.getHeight() * 0.44f, b.getY() + 1.0f, 1.2f);

    g.setFont(juce::FontOptions(juce::jlimit(10.9f, 13.0f, b.getHeight() * 0.36f), juce::Font::bold));
    g.setColour(on ? ink().withAlpha(0.92f) : text().withAlpha(shouldDrawButtonAsHighlighted ? 0.96f : 0.90f));
    g.drawText(button.getButtonText(), button.getLocalBounds().reduced(7, 3), juce::Justification::centred);
}

void SuperVoxAudioProcessorEditor::RotaryLookAndFeel::drawComboBox(juce::Graphics& g,
                                                                   int width,
                                                                   int height,
                                                                   bool isButtonDown,
                                                                   int buttonX,
                                                                   int buttonY,
                                                                   int buttonW,
                                                                   int buttonH,
                                                                   juce::ComboBox& box)
{
    juce::ignoreUnused(isButtonDown, buttonX, buttonY, buttonW, buttonH, box);
    if (static_cast<bool>(box.getProperties().getWithDefault(generatedStaticChromeProperty, false)))
        return;

    const auto b = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(1.0f);
    const auto accent = sunsetCyan();
    g.setColour(ink().withAlpha(0.18f));
    g.fillRoundedRectangle(b.translated(0.0f, 3.0f).expanded(1.4f, 0.7f), b.getHeight() * 0.45f);
    g.setColour(accent.withAlpha(0.045f));
    g.fillRoundedRectangle(b.expanded(1.1f, 0.5f), b.getHeight() * 0.43f);
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.082f), b.getX(), b.getY(),
                                           ink().withAlpha(0.26f), b.getRight(), b.getBottom(), false));
    g.fillRoundedRectangle(b, b.getHeight() * 0.42f);
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.165f), b.getCentreX(), b.getY(),
                                           juce::Colours::transparentWhite, b.getCentreX(), b.getCentreY(), false));
    g.fillRoundedRectangle(b.reduced(2.0f), b.getHeight() * 0.38f);
    g.setGradientFill(juce::ColourGradient(juce::Colours::transparentBlack, b.getCentreX(), b.getY() + b.getHeight() * 0.34f,
                                           juce::Colours::black.withAlpha(0.070f), b.getCentreX(), b.getBottom(), false));
    g.fillRoundedRectangle(b.reduced(2.0f), b.getHeight() * 0.38f);
    g.setColour(accent.withAlpha(0.38f));
    g.drawRoundedRectangle(b.reduced(0.5f), b.getHeight() * 0.42f, 0.9f);
    g.setColour(juce::Colours::white.withAlpha(0.22f));
    g.drawLine(b.getX() + b.getHeight() * 0.45f, b.getY() + 1.0f,
               b.getRight() - b.getHeight() * 0.45f, b.getY() + 1.0f, 1.0f);
    g.setColour(juce::Colours::black.withAlpha(0.13f));
    g.drawLine(b.getX() + b.getHeight() * 0.45f, b.getBottom() - 1.0f,
               b.getRight() - b.getHeight() * 0.45f, b.getBottom() - 1.0f, 0.8f);

    juce::Path arrow;
    const auto cx = b.getRight() - 18.0f;
    const auto cy = b.getCentreY();
    arrow.startNewSubPath(cx - 4.0f, cy - 2.0f);
    arrow.lineTo(cx, cy + 3.0f);
    arrow.lineTo(cx + 4.0f, cy - 2.0f);
    g.setColour(text().withAlpha(0.74f));
    g.strokePath(arrow, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Label* SuperVoxAudioProcessorEditor::RotaryLookAndFeel::createComboBoxTextBox(juce::ComboBox& box)
{
    auto* label = new juce::Label({}, {});
    label->setInterceptsMouseClicks(false, false);
    label->setJustificationType(juce::Justification::centred);
    label->setMinimumHorizontalScale((box.getName() == "PRESET_SELECTOR" || box.getName() == "MODE_SELECTOR") ? 0.96f : 0.78f);
    label->setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    label->setColour(juce::Label::textColourId, juce::Colours::white.withAlpha(1.0f));
    label->setColour(juce::Label::textWhenEditingColourId, juce::Colours::white.withAlpha(1.0f));
    return label;
}

juce::Font SuperVoxAudioProcessorEditor::RotaryLookAndFeel::getComboBoxFont(juce::ComboBox& box)
{
    if (box.getName() == "PRESET_SELECTOR" || box.getName() == "MODE_SELECTOR")
        return juce::FontOptions(juce::jlimit(18.2f, 21.6f, static_cast<float>(box.getHeight()) * 0.550f), juce::Font::bold);

    return juce::FontOptions(juce::jlimit(11.4f, 14.4f, static_cast<float>(box.getHeight()) * 0.335f), juce::Font::bold);
}

void SuperVoxAudioProcessorEditor::RotaryLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    const auto isTopSelector = box.getName() == "PRESET_SELECTOR" || box.getName() == "MODE_SELECTOR";
    if (! isTopSelector)
    {
        juce::LookAndFeel_V4::positionComboBoxText(box, label);
        return;
    }

    label.setBounds(1, 0, box.getWidth() - 30, box.getHeight());
    label.setFont(getComboBoxFont(box));
    label.setJustificationType(juce::Justification::centred);
    label.setMinimumHorizontalScale(0.96f);
    label.setColour(juce::Label::textColourId, box.findColour(juce::ComboBox::textColourId).withAlpha(1.0f));
    label.setColour(juce::Label::textWhenEditingColourId, box.findColour(juce::ComboBox::textColourId).withAlpha(1.0f));
}

juce::PopupMenu::Options SuperVoxAudioProcessorEditor::RotaryLookAndFeel::getOptionsForComboBoxPopupMenu(juce::ComboBox& box,
                                                                                                         juce::Label& label)
{
    const auto isPresetPopup = box.getName() == "PRESET_SELECTOR";
    return juce::PopupMenu::Options()
        .withTargetComponent(&box)
        .withParentComponent(box.getTopLevelComponent())
        .withItemThatMustBeVisible(box.getSelectedId())
        .withInitiallySelectedItem(box.getSelectedId())
        .withMinimumWidth(box.getWidth() + (isPresetPopup ? 34 : 0))
        .withMaximumNumColumns(1)
        .withStandardItemHeight(label.getHeight() + (isPresetPopup ? 4 : 0));
}

void SuperVoxAudioProcessorEditor::RotaryLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    const auto full = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    const auto b = full.reduced(0.5f);
    const auto accent = findColour(juce::PopupMenu::highlightedBackgroundColourId).withAlpha(0.50f);

    g.fillAll(juce::Colours::transparentBlack);
    g.setColour(ink().withAlpha(0.23f));
    g.fillRoundedRectangle(b.translated(0.0f, 3.0f).expanded(1.0f), 12.0f);
    g.setColour(accent.withAlpha(0.055f));
    g.fillRoundedRectangle(b.expanded(1.0f, 0.6f), 11.5f);
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.070f), b.getX(), b.getY(),
                                           ink().withAlpha(0.34f), b.getRight(), b.getBottom(), false));
    g.fillRoundedRectangle(b.reduced(1.0f), 10.0f);
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.095f), b.getCentreX(), b.getY() + 1.0f,
                                           juce::Colours::transparentWhite, b.getCentreX(), b.getCentreY(), false));
    g.fillRoundedRectangle(b.reduced(2.0f), 9.0f);
    g.setGradientFill(juce::ColourGradient(juce::Colours::transparentBlack, b.getCentreX(), b.getY() + b.getHeight() * 0.46f,
                                           juce::Colours::black.withAlpha(0.105f), b.getCentreX(), b.getBottom(), false));
    g.fillRoundedRectangle(b.reduced(2.0f), 9.0f);
    g.setColour(accent.withAlpha(0.26f));
    g.drawRoundedRectangle(b.reduced(0.7f), 10.5f, 0.9f);
    g.setColour(juce::Colours::white.withAlpha(0.19f));
    g.drawLine(b.getX() + 12.0f, b.getY() + 1.0f, b.getRight() - 12.0f, b.getY() + 1.0f, 0.9f);
    g.setColour(juce::Colours::black.withAlpha(0.16f));
    g.drawLine(b.getX() + 12.0f, b.getBottom() - 1.0f, b.getRight() - 12.0f, b.getBottom() - 1.0f, 0.8f);
}

void SuperVoxAudioProcessorEditor::RotaryLookAndFeel::drawPopupMenuBackgroundWithOptions(juce::Graphics& g,
                                                                                         int width,
                                                                                         int height,
                                                                                         const juce::PopupMenu::Options&)
{
    drawPopupMenuBackground(g, width, height);
}

void SuperVoxAudioProcessorEditor::RotaryLookAndFeel::drawPopupMenuItem(juce::Graphics& g,
                                                                        const juce::Rectangle<int>& area,
                                                                        bool isSeparator,
                                                                        bool isActive,
                                                                        bool isHighlighted,
                                                                        bool isTicked,
                                                                        bool hasSubMenu,
                                                                        const juce::String& itemText,
                                                                        const juce::String& shortcutKeyText,
                                                                        const juce::Drawable* icon,
                                                                        const juce::Colour* textColour)
{
    juce::ignoreUnused(shortcutKeyText);

    auto itemArea = area.reduced(7, 2);
    const auto accent = findColour(juce::PopupMenu::highlightedBackgroundColourId).withAlpha(0.92f);
    const auto baseText = textColour != nullptr ? *textColour : findColour(juce::PopupMenu::textColourId);

    if (isSeparator)
    {
        g.setColour(juce::Colours::white.withAlpha(0.13f));
        g.drawLine(static_cast<float>(itemArea.getX() + 5), static_cast<float>(itemArea.getCentreY()),
                   static_cast<float>(itemArea.getRight() - 5), static_cast<float>(itemArea.getCentreY()), 1.0f);
        return;
    }

    {
        const auto h = itemArea.toFloat();
        const auto rowAlpha = isHighlighted && isActive ? 0.205f : isTicked ? 0.148f : 0.095f;
        g.setColour(ink().withAlpha(isHighlighted ? 0.34f : 0.31f));
        g.fillRoundedRectangle(h.translated(0.0f, 1.0f), 7.5f);
        g.setColour(ink().withAlpha(isHighlighted ? 0.255f : 0.185f));
        g.fillRoundedRectangle(h.reduced(2.0f, 1.5f), 6.5f);
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(rowAlpha),
                                               h.getX(), h.getY(),
                                               accent.withAlpha(rowAlpha * 0.82f),
                                               h.getRight(), h.getBottom(), false));
        g.fillRoundedRectangle(h, 7.5f);
        g.setColour(juce::Colours::white.withAlpha(isHighlighted ? 0.23f : 0.105f));
        g.drawRoundedRectangle(h.reduced(0.5f), 7.5f, isHighlighted ? 0.78f : 0.46f);
    }

    if (isHighlighted && isActive)
    {
        const auto h = itemArea.toFloat();
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.120f), h.getX(), h.getY(),
                                               accent.withAlpha(0.28f), h.getRight(), h.getBottom(), false));
        g.fillRoundedRectangle(h, 7.0f);
        g.setColour(accent.withAlpha(0.32f));
        g.drawRoundedRectangle(h.reduced(0.5f), 7.0f, 0.8f);
    }

    auto textArea = itemArea.reduced(12, 0);
    if (icon != nullptr)
    {
        const auto iconBounds = itemArea.removeFromLeft(20).toFloat().reduced(2.0f);
        icon->drawWithin(g, iconBounds, juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize, 0.82f);
        textArea.removeFromLeft(8);
    }

    const auto pipe = itemText.indexOfChar('|') >= 0 ? itemText.indexOfChar('|') : itemText.indexOfChar(juce::juce_wchar(0xff5c));
    const auto nameText = pipe >= 0 ? itemText.substring(0, pipe).trim() : itemText;
    const auto detailText = pipe >= 0 ? itemText.substring(pipe + 1).trim() : juce::String();
    const auto primaryColour = textColour != nullptr ? baseText
                                                     : (isHighlighted ? findColour(juce::PopupMenu::highlightedTextColourId) : baseText);

    g.setColour(juce::Colours::black.withAlpha(0.32f));
    g.setFont(getPopupMenuFont());
    g.drawFittedText(nameText, textArea.translated(0, 1), juce::Justification::centredLeft, 1, 0.92f);
    g.setColour(primaryColour.withAlpha(isActive ? (isHighlighted ? 1.0f : 0.985f) : 0.52f));
    if (detailText.isNotEmpty() && textArea.getHeight() >= 22)
    {
        auto primary = textArea.removeFromTop(juce::roundToInt(static_cast<float>(textArea.getHeight()) * 0.56f) + 2);
        auto secondary = textArea.withTrimmedTop(0);
        g.drawFittedText(nameText, primary, juce::Justification::centredLeft, 1, 0.92f);
        g.setFont(juce::FontOptions(11.5f, juce::Font::plain));
        g.setColour(primaryColour.withAlpha(isActive ? (isHighlighted ? 0.82f : 0.68f) : 0.38f));
        g.drawFittedText(detailText, secondary, juce::Justification::centredLeft, 1, 0.84f);
    }
    else
    {
        g.drawFittedText(nameText, textArea, juce::Justification::centredLeft, 1, 0.92f);
    }

    if (hasSubMenu)
    {
        juce::Path arrow;
        const auto cx = static_cast<float>(itemArea.getRight() - 11);
        const auto cy = static_cast<float>(itemArea.getCentreY());
        arrow.startNewSubPath(cx - 2.0f, cy - 4.0f);
        arrow.lineTo(cx + 3.0f, cy);
        arrow.lineTo(cx - 2.0f, cy + 4.0f);
        g.setColour(baseText.withAlpha(0.58f));
        g.strokePath(arrow, juce::PathStrokeType(1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

juce::PopupMenu::Options SuperVoxAudioProcessorEditor::SafePresetLookAndFeel::getOptionsForComboBoxPopupMenu(juce::ComboBox& box,
                                                                                                             juce::Label& label)
{
    return RotaryLookAndFeel::getOptionsForComboBoxPopupMenu(box, label)
        .withStandardItemHeight(42)
        .withMinimumWidth(box.getWidth() + 34);
}

void SuperVoxAudioProcessorEditor::SafePresetLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    RotaryLookAndFeel::positionComboBoxText(box, label);

    if (box.getName() != "PRESET_SELECTOR")
        return;

    const auto colour = box.findColour(juce::ComboBox::textColourId).withAlpha(1.0f);
    label.setColour(juce::Label::textColourId, colour);
    label.setColour(juce::Label::textWhenEditingColourId, colour);
}

void SuperVoxAudioProcessorEditor::SafePresetLookAndFeel::drawPopupMenuItem(juce::Graphics& g,
                                                                            const juce::Rectangle<int>& area,
                                                                            bool isSeparator,
                                                                            bool isActive,
                                                                            bool isHighlighted,
                                                                            bool isTicked,
                                                                            bool hasSubMenu,
                                                                            const juce::String& itemText,
                                                                            const juce::String& shortcutKeyText,
                                                                            const juce::Drawable* icon,
                                                                            const juce::Colour* textColour)
{
    const auto info = findPresetPopupInfo(itemText);
    const auto renderedText = info.description.isNotEmpty() ? itemText + " | " + info.description : itemText;
    RotaryLookAndFeel::drawPopupMenuItem(g,
                                         area,
                                         isSeparator,
                                         isActive,
                                         isHighlighted,
                                         isTicked,
                                         hasSubMenu,
                                         renderedText,
                                         shortcutKeyText,
                                         icon,
                                         textColour);
}

void SuperVoxAudioProcessorEditor::SafePresetLookAndFeel::drawLabel(juce::Graphics& g, juce::Label& label)
{
    if (auto* parentCombo = dynamic_cast<juce::ComboBox*>(label.getParentComponent()))
    {
        if (parentCombo->getName() == "PRESET_SELECTOR")
        {
            const auto colour = parentCombo->findColour(juce::ComboBox::textColourId).withAlpha(1.0f);
            label.setColour(juce::Label::textColourId, colour);
            label.setColour(juce::Label::textWhenEditingColourId, colour);
        }
    }

    RotaryLookAndFeel::drawLabel(g, label);
}

juce::Font SuperVoxAudioProcessorEditor::RotaryLookAndFeel::getPopupMenuFont()
{
    return juce::FontOptions(13.8f, juce::Font::bold);
}

int SuperVoxAudioProcessorEditor::RotaryLookAndFeel::getPopupMenuBorderSize()
{
    return 0;
}

int SuperVoxAudioProcessorEditor::RotaryLookAndFeel::getPopupMenuBorderSizeWithOptions(const juce::PopupMenu::Options&)
{
    return 0;
}

void SuperVoxAudioProcessorEditor::RotaryLookAndFeel::preparePopupMenuWindow(juce::Component& menuWindow)
{
    menuWindow.setOpaque(false);
}

void SuperVoxAudioProcessorEditor::RotaryLookAndFeel::drawLabel(juce::Graphics& g, juce::Label& label)
{
    const auto bounds = label.getLocalBounds();
    const auto textArea = bounds.reduced(3, 1);
    const auto isValueCapsule = label.isEditable()
        || label.findColour(juce::Label::backgroundColourId).getAlpha() > 0
        || label.findColour(juce::Label::outlineColourId).getAlpha() > 0;

    if (isValueCapsule)
    {
        const auto b = bounds.toFloat().reduced(1.0f, 1.2f);
        const auto radius = juce::jlimit(5.0f, 9.0f, b.getHeight() * 0.42f);
        auto accent = label.findColour(juce::Label::outlineColourId);
        if (accent.getAlpha() == 0)
            accent = sunsetCyan().withAlpha(0.30f);

        g.setColour(juce::Colours::black.withAlpha(0.30f));
        g.fillRoundedRectangle(b.translated(0.0f, 1.7f).expanded(0.8f, 0.2f), radius + 1.2f);

        const auto glow = accent.withMultipliedAlpha(0.42f);
        g.setColour(glow.withAlpha(0.036f));
        g.fillRoundedRectangle(b.expanded(2.0f, 0.8f), radius + 2.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.076f), b.getX(), b.getY(),
                                               ink().interpolatedWith(accent, 0.12f).withAlpha(0.46f),
                                               b.getRight(), b.getBottom(), false));
        g.fillRoundedRectangle(b, radius);
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.052f), b.getCentreX(), b.getY(),
                                               juce::Colours::transparentWhite, b.getCentreX(), b.getCentreY(), false));
        g.fillRoundedRectangle(b.reduced(1.2f), radius - 1.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colours::transparentBlack, b.getCentreX(), b.getCentreY(),
                                               juce::Colours::black.withAlpha(0.16f), b.getCentreX(), b.getBottom(), false));
        g.fillRoundedRectangle(b.reduced(1.2f), radius - 1.0f);

        g.setColour(juce::Colours::white.withAlpha(0.13f));
        g.drawRoundedRectangle(b.reduced(0.5f), radius, 0.70f);
        g.setColour(accent.withAlpha(0.12f));
        g.drawRoundedRectangle(b.reduced(1.3f), radius - 1.0f, 0.70f);
        g.setColour(juce::Colours::white.withAlpha(0.10f));
        g.drawLine(b.getX() + radius, b.getY() + 0.8f, b.getRight() - radius, b.getY() + 0.8f, 0.75f);
    }

    const auto* parentCombo = dynamic_cast<juce::ComboBox*>(label.getParentComponent());
    const auto isTopSelectorLabel = parentCombo != nullptr
        && (parentCombo->getName() == "PRESET_SELECTOR" || parentCombo->getName() == "MODE_SELECTOR");

    if (isTopSelectorLabel)
    {
        g.setColour(juce::Colours::black.withAlpha(0.34f));
        g.setFont(getLabelFont(label));
        g.drawFittedText(label.getText(), textArea.translated(0, 1), label.getJustificationType(), 1, 0.92f);
    }

    g.setColour((isTopSelectorLabel ? label.findColour(juce::Label::textColourId) : label.findColour(juce::Label::textColourId))
                    .withAlpha(isTopSelectorLabel ? 1.0f : (isValueCapsule ? 0.91f : 0.72f)));
    g.setFont(getLabelFont(label));
    g.drawFittedText(label.getText(), textArea, label.getJustificationType(), 1, isValueCapsule ? 0.96f : 0.92f);
}

juce::Font SuperVoxAudioProcessorEditor::RotaryLookAndFeel::getLabelFont(juce::Label& label)
{
    if (label.isEditable()
        || label.findColour(juce::Label::backgroundColourId).getAlpha() > 0
        || label.findColour(juce::Label::outlineColourId).getAlpha() > 0)
        return juce::FontOptions(12.0f, juce::Font::bold);

    return juce::FontOptions(10.7f, juce::Font::bold);
}

void SuperVoxAudioProcessorEditor::RotaryLookAndFeel::drawLinearSlider(juce::Graphics& g,
                                                                       int x,
                                                                       int y,
                                                                       int width,
                                                                       int height,
                                                                       float sliderPos,
                                                                       float minSliderPos,
                                                                       float maxSliderPos,
                                                                       const juce::Slider::SliderStyle style,
                                                                       juce::Slider& slider)
{
    juce::ignoreUnused(minSliderPos, maxSliderPos, style);
    if (static_cast<bool>(slider.getProperties().getWithDefault(generatedStaticChromeProperty, false)))
        return;

    const auto sliderBounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                     static_cast<float>(width), static_cast<float>(height)).reduced(2.0f);
    const auto trackH = juce::jlimit(4.0f, 13.0f, sliderBounds.getHeight() * 0.22f);
    const auto track = juce::Rectangle<float>(sliderBounds.getX() + 9.0f,
                                              sliderBounds.getCentreY() - trackH * 0.5f,
                                              sliderBounds.getWidth() - 18.0f,
                                              trackH);

    const auto accent = slider.findColour(juce::Slider::trackColourId);
    g.setColour(ink().withAlpha(0.28f));
    g.fillRoundedRectangle(track.expanded(2.5f, 4.5f), trackH);
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.22f), track.getX(), track.getY(),
                                           ink().withAlpha(0.34f), track.getRight(), track.getBottom(), false));
    g.fillRoundedRectangle(track.expanded(0.0f, 1.8f), trackH * 0.62f);
    g.setColour(juce::Colours::white.withAlpha(0.20f));
    g.fillRoundedRectangle(track, trackH * 0.5f);
    const auto clampedSliderPos = juce::jlimit(track.getX(), track.getRight(), sliderPos);
    const auto value = track.withRight(clampedSliderPos);
    g.setGradientFill(juce::ColourGradient(accent.withAlpha(0.98f), value.getX(), value.getY(),
                                           juce::Colours::white.withAlpha(0.92f), value.getRight(), value.getBottom(), false));
    g.fillRoundedRectangle(value, trackH * 0.5f);
    g.setColour(juce::Colours::white.withAlpha(0.26f));
    g.drawRoundedRectangle(track, trackH * 0.5f, 1.0f);
    g.setColour(juce::Colours::white.withAlpha(0.90f));
    const auto thumbW = slider.getName() == "SPACE_MINI" ? 10.5f : 8.5f;
    const auto thumbCentreX = juce::jlimit(track.getX() + thumbW * 0.5f,
                                           track.getRight() - thumbW * 0.5f,
                                           clampedSliderPos);
    g.fillRoundedRectangle(thumbCentreX - thumbW * 0.5f, track.getCentreY() - 8.5f, thumbW, 17.0f, thumbW * 0.45f);
    g.setColour(accent.withAlpha(0.45f));
    g.drawRoundedRectangle(thumbCentreX - thumbW * 0.5f - 3.0f, track.getCentreY() - 11.5f, thumbW + 6.0f, 23.0f, 8.0f, 1.0f);
}

SuperVoxAudioProcessorEditor::SuperVoxAudioProcessorEditor(SuperVoxAudioProcessor& p)
    : AudioProcessorEditor(&p),
      voxProcessor(p),
      modeAttachment(voxProcessor.getApvts(), supervox::params::MODE_SELECT, modeSelector),
      beastAttachment(voxProcessor.getApvts(), supervox::params::BEAST_MODE, beastModeButton),
      languageAttachment(voxProcessor.getApvts(), supervox::params::LANGUAGE_CN, languageButton),
      goAttachment(voxProcessor.getApvts(), supervox::params::GO_AMOUNT, goSlider),
      spaceMiniAttachment(voxProcessor.getApvts(), supervox::params::SPACE_AMOUNT, spaceMiniSlider),
      inputGainAttachment(voxProcessor.getApvts(), supervox::params::INPUT_GAIN_DB, inputGainSlider),
      outputGainAttachment(voxProcessor.getApvts(), supervox::params::OUTPUT_GAIN_DB, outputGainSlider),
      advancedInputGainAttachment(voxProcessor.getApvts(), supervox::params::INPUT_GAIN_DB, advancedInputGainSlider),
      advancedOutputGainAttachment(voxProcessor.getApvts(), supervox::params::OUTPUT_GAIN_DB, advancedOutputGainSlider),
      globalMuteAttachment(voxProcessor.getApvts(), supervox::params::GLOBAL_INPUT_MUTE, globalMuteButton),
      delayModeAttachment(voxProcessor.getApvts(), supervox::params::DELAY_MODE, delayModeSelector),
      spaceRoutingAttachment(voxProcessor.getApvts(), supervox::params::SPACE_ROUTING, spaceRoutingSelector),
      delayLeftDivisionAttachment(voxProcessor.getApvts(), supervox::params::DELAY_LEFT_DIVISION, delayLeftDivisionSelector),
      delayRightDivisionAttachment(voxProcessor.getApvts(), supervox::params::DELAY_RIGHT_DIVISION, delayRightDivisionSelector),
      eqEnableAttachment(voxProcessor.getApvts(), supervox::params::EQ_ENABLE, eqEnableButton),
      compEnableAttachment(voxProcessor.getApvts(), supervox::params::COMP_ENABLE, compEnableButton),
      compSmartAttachment(voxProcessor.getApvts(), supervox::params::COMP_SMART, compSmartButton),
      eqSmartAttachment(voxProcessor.getApvts(), supervox::params::EQ_SMART, eqSmartButton),
      airExciterAttachment(voxProcessor.getApvts(), supervox::params::AIR_EXCITER_ENABLE, airExciterButton),
      reverbSmartAttachment(voxProcessor.getApvts(), supervox::params::REVERB_SMART, reverbSmartButton),
      delaySmartAttachment(voxProcessor.getApvts(), supervox::params::DELAY_SMART, delaySmartButton),
      delayBpmSyncAttachment(voxProcessor.getApvts(), supervox::params::DELAY_BPM_SYNC, delayBpmSyncButton),
      compThresholdAttachment(voxProcessor.getApvts(), supervox::params::COMP_THRESHOLD, compThresholdSlider),
      compRatioAttachment(voxProcessor.getApvts(), supervox::params::COMP_RATIO, compRatioSlider),
      compAttackAttachment(voxProcessor.getApvts(), supervox::params::COMP_ATTACK, compAttackSlider),
      compReleaseAttachment(voxProcessor.getApvts(), supervox::params::COMP_RELEASE, compReleaseSlider),
      compAttackHelperAttachment(voxProcessor.getApvts(), supervox::params::PARALLEL_COMP_ATTACK, compAttackHelperSlider),
      compReleaseHelperAttachment(voxProcessor.getApvts(), supervox::params::PARALLEL_COMP_RELEASE, compReleaseHelperSlider),
      compGainAttachment(voxProcessor.getApvts(), supervox::params::COMP_GAIN, compGainSlider),
      eqFrequencyAttachment(voxProcessor.getApvts(), supervox::params::EQ_FREQUENCY, eqFrequencySlider),
      eqGainAttachment(voxProcessor.getApvts(), supervox::params::EQ_GAIN, eqGainSlider),
      eq1FreqAttachment(voxProcessor.getApvts(), supervox::params::EQ1_FREQ, eq1FreqSlider),
      eq2FreqAttachment(voxProcessor.getApvts(), supervox::params::EQ2_FREQ, eq2FreqSlider),
      eq3FreqAttachment(voxProcessor.getApvts(), supervox::params::EQ3_FREQ, eq3FreqSlider),
      eq4FreqAttachment(voxProcessor.getApvts(), supervox::params::EQ4_FREQ, eq4FreqSlider),
      eq5FreqAttachment(voxProcessor.getApvts(), supervox::params::EQ5_FREQ, eq5FreqSlider),
      eq1GainAttachment(voxProcessor.getApvts(), supervox::params::EQ1_GAIN, eq1GainSlider),
      eq2GainAttachment(voxProcessor.getApvts(), supervox::params::EQ2_GAIN, eq2GainSlider),
      eq3GainAttachment(voxProcessor.getApvts(), supervox::params::EQ3_GAIN, eq3GainSlider),
      eq4GainAttachment(voxProcessor.getApvts(), supervox::params::EQ4_GAIN, eq4GainSlider),
      eq5GainAttachment(voxProcessor.getApvts(), supervox::params::EQ5_GAIN, eq5GainSlider),
      airFreqAttachment(voxProcessor.getApvts(), supervox::params::AIR_FREQ, airFreqSlider),
      airMixAttachment(voxProcessor.getApvts(), supervox::params::AIR_MIX, airMixSlider),
      smartEqMixAttachment(voxProcessor.getApvts(), supervox::params::SMART_EQ_MIX, smartEqMixSlider),
      crushAttachment(voxProcessor.getApvts(), supervox::params::CRUSH_AMOUNT, crushSlider),
      colorDriveAttachment(voxProcessor.getApvts(), supervox::params::COLOR_DRIVE, colorDriveSlider),
      parallelCompAttachment(voxProcessor.getApvts(), supervox::params::PARALLEL_COMP_AMOUNT, parallelCompSlider),
      widenerAttachment(voxProcessor.getApvts(), supervox::params::WIDENER_AMOUNT, widenerSlider),
      wideRateAttachment(voxProcessor.getApvts(), supervox::params::WIDE_RATE, wideRateSlider),
      spaceAttachment(voxProcessor.getApvts(), supervox::params::SPACE_AMOUNT, spaceSlider),
      reverbMixAttachment(voxProcessor.getApvts(), supervox::params::REVERB_MIX, reverbMixSlider),
      reverbLengthAttachment(voxProcessor.getApvts(), supervox::params::REVERB_LENGTH, reverbLengthSlider),
      reverbPredelayAttachment(voxProcessor.getApvts(), supervox::params::REVERB_PREDELAY, reverbPredelaySlider),
      reverbHighCutAttachment(voxProcessor.getApvts(), supervox::params::REVERB_HIGHCUT, reverbHighCutSlider),
      reverbLowCutAttachment(voxProcessor.getApvts(), supervox::params::REVERB_LOWCUT, reverbLowCutSlider),
      reverbDampHighAttachment(voxProcessor.getApvts(), supervox::params::REVERB_DAMP_HIGH, reverbDampHighSlider),
      reverbDampLowAttachment(voxProcessor.getApvts(), supervox::params::REVERB_DAMP_LOW, reverbDampLowSlider),
      delayAmountAttachment(voxProcessor.getApvts(), supervox::params::DELAY_AMOUNT, delayAmountSlider),
      delayLeftAttachment(voxProcessor.getApvts(), supervox::params::DELAY_LEFT_MS, delayLeftSlider),
      delayRightAttachment(voxProcessor.getApvts(), supervox::params::DELAY_RIGHT_MS, delayRightSlider),
      delayFeedbackAttachment(voxProcessor.getApvts(), supervox::params::DELAY_FEEDBACK, delayFeedbackSlider)
{
    const auto editorOpenStartMs = juce::Time::getMillisecondCounterHiRes();
    rotaryLookAndFeel.setOwner(this);
    safePresetLookAndFeel.setOwner(this);
    setLookAndFeel(&rotaryLookAndFeel);

    configureMainControls();
    configureLayer2Controls();
    const auto controlsReadyMs = juce::Time::getMillisecondCounterHiRes();
    loadReferenceLayers();
    const auto referenceLayersReadyMs = juce::Time::getMillisecondCounterHiRes();
    supervox::ui::primeVisualMotionAssets();
    const auto motionPrimeReadyMs = juce::Time::getMillisecondCounterHiRes();
#if SHOW_BLUEPRINT_OVERLAY
    loadBlueprintOverlays();
#endif
    lastLanguageState = isChinese();
    refreshControlsFromApvts();
    updateLanguageText();
    updateViewVisibility();

    setResizable(true, true);
    setResizeLimits(compactEditorWidth, compactEditorHeight, 1920, 1080);
    if (auto* constrainer = getConstrainer())
        constrainer->setFixedAspectRatio(generatedLayoutAspectRatio);
    setSize(compactEditorWidth, compactEditorHeight);
    prepareGeneratedStaticScenes(supervox::ui::SuperVoxUILayoutAdapter(getLocalBounds()).getScale());
    prepareGeneratedStaticChrome(supervox::ui::SuperVoxUILayoutAdapter(getLocalBounds()).getScale());
    prepareGeneratedGoSprite(supervox::ui::SuperVoxUILayoutAdapter(getLocalBounds()).getScale());
    prepareGeneratedSpaceSprites(supervox::ui::SuperVoxUILayoutAdapter(getLocalBounds()).getScale());
    prepareGeneratedMotion(supervox::ui::SuperVoxUILayoutAdapter(getLocalBounds()).getScale());
    const supervox::ui::SuperVoxUILayoutAdapter generatedLayout(getLocalBounds());
    phase9Ui1Ready = generatedLayout.isValid()
        && generatedStaticScenesReady
        && generatedStaticChromeReady
        && generatedGoSpriteReady
        && generatedSpaceSpritesReady;
    if (! phase9Ui1Ready)
    {
        juce::Logger::writeToLog("Super Vox Phase 9 UI1 resource contract failed; legacy UI1 fallback is disabled.");
        for (auto* component : mainViewComponents)
            component->setVisible(false);
    }
#if JUCE_DEBUG
    jassert(phase9Ui1Ready);
#endif

    goSlider.addMouseListener(this, false);
    for (auto* component : { static_cast<juce::Component*>(&modeSelector),
                             static_cast<juce::Component*>(&presetSelector),
                             static_cast<juce::Component*>(&beastModeButton),
                             static_cast<juce::Component*>(&languageButton),
                             static_cast<juce::Component*>(&globalMuteButton),
                             static_cast<juce::Component*>(&advancedButton),
                             static_cast<juce::Component*>(&spaceMiniSlider) })
        component->addMouseListener(this, false);
    startTimerHz(30);

    const auto editorOpenTotalMs = juce::Time::getMillisecondCounterHiRes() - editorOpenStartMs;
    if (editorOpenTotalMs > 120.0)
    {
        juce::Logger::writeToLog("Super Vox editor open timings ms: controls="
            + juce::String(controlsReadyMs - editorOpenStartMs, 1)
            + " referenceLayers=" + juce::String(referenceLayersReadyMs - controlsReadyMs, 1)
            + " motionPrime=" + juce::String(motionPrimeReadyMs - referenceLayersReadyMs, 1)
            + " total=" + juce::String(editorOpenTotalMs, 1));
    }
}

SuperVoxAudioProcessorEditor::~SuperVoxAudioProcessorEditor()
{
    isDestroying = true;
    stopTimer();
    generatedMotionRuntime.clear();
    cancelPendingUpdate();
    supervox::ui::shutdownVisualMotionAssets();
    clearPendingPresetAction();
    modeSelector.hidePopup();
    presetSelector.hidePopup();
    modeSelector.onChange = nullptr;
    presetSelector.onChange = nullptr;
    advancedButton.onClick = nullptr;
    backButton.onClick = nullptr;
    tubeMod1Button.onClick = nullptr;
    tubeMod2Button.onClick = nullptr;
    delayBpmSyncButton.onClick = nullptr;
    tapTempoButton.onClick = nullptr;
    presetSelector.setLookAndFeel(nullptr);
    safePresetLookAndFeel.setOwner(nullptr);
    rotaryLookAndFeel.setOwner(nullptr);
    goSlider.removeMouseListener(this);
    for (auto* component : { static_cast<juce::Component*>(&modeSelector),
                             static_cast<juce::Component*>(&presetSelector),
                             static_cast<juce::Component*>(&beastModeButton),
                             static_cast<juce::Component*>(&languageButton),
                             static_cast<juce::Component*>(&globalMuteButton),
                             static_cast<juce::Component*>(&advancedButton),
                             static_cast<juce::Component*>(&spaceMiniSlider) })
        component->removeMouseListener(this);
    goSlider.setLookAndFeel(nullptr);
    setLookAndFeel(nullptr);
}

void SuperVoxAudioProcessorEditor::configureMainControls()
{
    styleCombo(modeSelector);
    styleCombo(presetSelector);
    modeSelector.setName("MODE_SELECTOR");
    presetSelector.setName("PRESET_SELECTOR");
    presetSelector.setLookAndFeel(&safePresetLookAndFeel);
    modeSelector.setColour(juce::ComboBox::textColourId, juce::Colours::white.withAlpha(1.0f));
    modeSelector.onChange = [this]
    {
        if (suppressPresetCallbacks || isDestroying)
            return;

        const auto modeIndex = juce::jlimit(0, 1, modeSelector.getSelectedId() - 1);
        queuePresetAction({ PendingPresetActionType::switchMode,
                            modeSelector.getSelectedId(),
                            0,
                            modeIndex,
                            isChinese() });
    };
    presetSelector.onChange = [this]
    {
        if (suppressPresetCallbacks || isDestroying)
            return;

        const auto selectedId = presetSelector.getSelectedId();
        const auto modeIndex = juce::jmax(0, modeSelector.getSelectedId() - 1);
        if (selectedId == presetCommandSaveId)
        {
            queuePresetAction({ PendingPresetActionType::saveUserPreset, selectedId, 0, modeIndex, isChinese() });
        }
        else if (selectedId == presetCommandOpenFolderId)
        {
            queuePresetAction({ PendingPresetActionType::openPresetFolder, selectedId, 0, modeIndex, isChinese() });
        }
        else if (selectedId >= userPresetItemIdBase)
        {
            queuePresetAction({ PendingPresetActionType::selectUserPreset,
                                selectedId,
                                selectedId - userPresetItemIdBase,
                                modeIndex,
                                isChinese() });
        }
        else
        {
            queuePresetAction({ PendingPresetActionType::selectFactoryPreset,
                                selectedId,
                                selectedId - 1,
                                modeIndex,
                                isChinese() });
        }
    };

    styleCombo(delayModeSelector);
    styleCombo(spaceRoutingSelector);
    styleCombo(delayLeftDivisionSelector);
    styleCombo(delayRightDivisionSelector);
    for (auto* box : { &delayModeSelector, &spaceRoutingSelector, &delayLeftDivisionSelector, &delayRightDivisionSelector })
        box->setScrollWheelEnabled(false);
    rebuildLocalizedChoices();

    styleButton(beastModeButton);
    beastModeButton.getProperties().set("forceActiveVisual", true);
    beastModeButton.setClickingTogglesState(true);
    styleButton(languageButton);
    languageButton.setName("LANGUAGE_SWITCH");
    languageButton.setClickingTogglesState(true);
    styleButton(advancedButton);
    advancedButton.setName("ADVANCED_NAV");
    styleButton(backButton);
    backButton.setName("BACK_NAV");
    styleButton(globalMuteButton);
    globalMuteButton.setName("GLOBAL_MUTE_BUTTON");
    globalMuteButton.setClickingTogglesState(true);
    globalMuteButton.onStateChange = [this]
    {
        const supervox::ui::SuperVoxUILayoutAdapter adapter(getLocalBounds());
        using BoundsKind = supervox::ui::SuperVoxUILayoutAdapter::BoundsKind;
        if (const auto bounds = adapter.getComponentBounds("muteModule", BoundsKind::visual))
            repaint(bounds->expanded(4));
        else
            repaint(globalMuteButton.getBounds().expanded(4));
    };
    advancedButton.onClick = nullptr;
    advancedButton.setWantsKeyboardFocus(false);
    backButton.onClick = [this]
    {
        isAdvancedView = false;
        updateViewVisibility();
        resized();
        repaint();
    };

    goSlider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    goSlider.setName("GO_MACRO");
    goSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    goSlider.setRotaryParameters(pi * 1.18f, pi * 2.82f, true);
    goSlider.setOpaque(false);
    goSlider.setWantsKeyboardFocus(false);
    goSlider.setScrollWheelEnabled(false);
    makeTransparentHitSlider(goSlider);
    styleHorizontalFader(spaceMiniSlider);
    spaceMiniSlider.setName("SPACE_MINI");
    styleHorizontalFader(inputGainSlider);
    styleHorizontalFader(outputGainSlider);
    makeTransparentHitSlider(inputGainSlider);
    makeTransparentHitSlider(outputGainSlider);
    inputGainSlider.setAlpha(0.0f);
    outputGainSlider.setAlpha(0.0f);
    goValueLabel.setJustificationType(juce::Justification::centred);
    goValueLabel.setColour(juce::Label::textColourId, text());
    inputLevelLabel.setJustificationType(juce::Justification::centred);
    inputLevelLabel.setColour(juce::Label::textColourId, text().withAlpha(0.84f));
    inputLevelLabel.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    outputLevelLabel.setJustificationType(juce::Justification::centred);
    outputLevelLabel.setColour(juce::Label::textColourId, text().withAlpha(0.84f));
    outputLevelLabel.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);

    for (auto* c : { static_cast<juce::Component*>(&modeSelector), static_cast<juce::Component*>(&presetSelector),
                     static_cast<juce::Component*>(&beastModeButton),
                     static_cast<juce::Component*>(&languageButton), static_cast<juce::Component*>(&advancedButton),
	                     static_cast<juce::Component*>(&goSlider), static_cast<juce::Component*>(&spaceMiniSlider),
	                     static_cast<juce::Component*>(&inputGainSlider), static_cast<juce::Component*>(&outputGainSlider),
                         static_cast<juce::Component*>(&globalMuteButton),
	                     static_cast<juce::Component*>(&goValueLabel), static_cast<juce::Component*>(&inputLevelLabel),
	                     static_cast<juce::Component*>(&outputLevelLabel) })
    {
        addAndMakeVisible(c);
        mainViewComponents.push_back(c);
    }
}

void SuperVoxAudioProcessorEditor::configureLayer2Controls()
{
    auto addSlider = [this] (juce::Slider& slider, const juce::String& name)
    {
        styleSlider(slider);
        auto label = std::make_unique<juce::Label>();
        label->setText(name, juce::dontSendNotification);
        label->setJustificationType(juce::Justification::centred);
        label->setFont(juce::FontOptions(10.8f, juce::Font::bold));
        label->setColour(juce::Label::textColourId, text().withAlpha(0.92f));
        label->setInterceptsMouseClicks(false, false);
        layer2Sliders.push_back(&slider);
        layer2Labels.push_back(label.get());
        addAndMakeVisible(slider);
        addAndMakeVisible(*label);
        ownedLabels.push_back(std::move(label));
    };

    addSlider(eq1FreqSlider, "F1");
    addSlider(eq1GainSlider, "G1");
    addSlider(eq2FreqSlider, "F2");
    addSlider(eq2GainSlider, "G2");
    addSlider(eq3FreqSlider, "F3");
    addSlider(eq3GainSlider, "G3");
    addSlider(eq4FreqSlider, "F4");
    addSlider(eq4GainSlider, "G4");
    addSlider(eq5FreqSlider, "F5");
    addSlider(eq5GainSlider, "G5");
    for (auto* slider : { &eq1FreqSlider, &eq2FreqSlider, &eq3FreqSlider, &eq4FreqSlider, &eq5FreqSlider })
        slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 84, 18);
    addSlider(compThresholdSlider, "Thr");
    addSlider(compRatioSlider, "Ratio");
    addSlider(compAttackSlider, "Atk");
    addSlider(compReleaseSlider, "Rel");
    addSlider(compGainSlider, "Gain");
    addSlider(airFreqSlider, "Freq");
    addSlider(airMixSlider, "Mix");
    addSlider(smartEqMixSlider, "Mix");
    addSlider(colorDriveSlider, "Mix");
    addSlider(spaceSlider, "Space");
    addSlider(widenerSlider, "Wide");
    addSlider(parallelCompSlider, "Comp");
    addSlider(crushSlider, "Tube");
    addSlider(reverbMixSlider, "Mix");
    addSlider(reverbPredelaySlider, "Pre");
    addSlider(reverbLengthSlider, "Decay");
    addSlider(reverbHighCutSlider, "HCut");
    addSlider(reverbLowCutSlider, "LCut");
    addSlider(reverbDampHighSlider, "HHz");
    addSlider(reverbDampLowSlider, "LHz");
    addSlider(delayAmountSlider, "Delay");
    addSlider(delayLeftSlider, "Left");
    addSlider(delayRightSlider, "Right");
    addSlider(delayFeedbackSlider, "FB");
    addSlider(wideRateSlider, "Rate");
    addSlider(compAttackHelperSlider, "Atk");
    addSlider(compReleaseHelperSlider, "Rel");
    addSlider(advancedInputGainSlider, "IN");
    addSlider(advancedOutputGainSlider, "OUT");
    compAttackSlider.setTextValueSuffix(" ms");
    compReleaseSlider.setTextValueSuffix(" ms");
    compAttackHelperSlider.setTextValueSuffix(" ms");
    compReleaseHelperSlider.setTextValueSuffix(" ms");
    compGainSlider.setTextValueSuffix(" dB");

    styleButton(eqEnableButton);
    styleButton(compEnableButton);
    styleButton(compSmartButton);
    styleButton(eqSmartButton);
    styleButton(airExciterButton);
    styleButton(reverbSmartButton);
    styleButton(delaySmartButton);
    styleButton(delayBpmSyncButton);
    styleButton(tubeMod1Button);
    styleButton(tubeMod2Button);
    styleButton(tapTempoButton);
    tubeMod1Button.setClickingTogglesState(false);
    tubeMod2Button.setClickingTogglesState(false);
    tubeMod1Button.onClick = [this] { setTubeCrushMode(false); };
    tubeMod2Button.onClick = [this] { setTubeCrushMode(true); };
    delayBpmSyncButton.setClickingTogglesState(true);
    delayBpmSyncButton.onClick = [this]
    {
        resized();
        repaint();
    };
    tapTempoButton.onClick = [this]
    {
        const auto nowMs = juce::Time::getMillisecondCounterHiRes();
        if (lastTapMs > 0.0)
        {
            const auto intervalMs = nowMs - lastTapMs;
            if (intervalMs > 220.0 && intervalMs < 2000.0)
            {
                displayedTapBpm = juce::jlimit(30.0f, 300.0f, static_cast<float>(60000.0 / intervalMs));
                voxProcessor.setTapTempoBpm(displayedTapBpm);
            }
        }
        lastTapMs = nowMs;
        updateLanguageText();
    };
    delayLeftSlider.setTextValueSuffix(" ms");
    delayRightSlider.setTextValueSuffix(" ms");
    for (auto* c : { static_cast<juce::Component*>(&backButton),
                     static_cast<juce::Component*>(&delayModeSelector),
                     static_cast<juce::Component*>(&spaceRoutingSelector),
                     static_cast<juce::Component*>(&delayLeftDivisionSelector),
                     static_cast<juce::Component*>(&delayRightDivisionSelector),
                     static_cast<juce::Component*>(&eqEnableButton), static_cast<juce::Component*>(&compEnableButton),
                     static_cast<juce::Component*>(&compSmartButton), static_cast<juce::Component*>(&eqSmartButton),
                     static_cast<juce::Component*>(&airExciterButton), static_cast<juce::Component*>(&reverbSmartButton),
                     static_cast<juce::Component*>(&delaySmartButton), static_cast<juce::Component*>(&delayBpmSyncButton),
                     static_cast<juce::Component*>(&tubeMod1Button),
                     static_cast<juce::Component*>(&tubeMod2Button), static_cast<juce::Component*>(&tapTempoButton) })
    {
        addAndMakeVisible(c);
        layer2Components.push_back(c);
    }

    for (std::size_t i = 0; i < routeDragHandles.size(); ++i)
    {
        routeDragHandles[i] = std::make_unique<RouteDragHandle>(*this, static_cast<int>(i));
        addAndMakeVisible(*routeDragHandles[i]);
        layer2Components.push_back(routeDragHandles[i].get());
    }

    for (auto* c : layer2Sliders)
        layer2Components.push_back(c);
    for (auto* c : layer2Labels)
        layer2Components.push_back(c);

    updateViewVisibility();
}

void SuperVoxAudioProcessorEditor::paint(juce::Graphics& g)
{
    if (! phase9Ui1Ready)
    {
        g.fillAll(juce::Colours::black);
        return;
    }

    const auto go = smoothedGo;
    const auto layout = getTargetLayout();
    const auto generatedSceneLayout = getGeneratedStaticSceneLayout();
    const auto generatedSceneActive = ! isAdvancedView
        && generatedStaticScenesReady
        && supervox::ui::isGeneratedStaticSceneLayoutValid(generatedSceneLayout);
    const auto& generatedScene = usesWarmModeVisuals() ? goldGeneratedStaticScene
                                                       : blueGeneratedStaticScene;

    if (generatedSceneActive)
        supervox::ui::drawGeneratedStaticSceneBackground(g, generatedScene, generatedSceneLayout);

    renderSunsetLayer(g, layout.canvas, go, visualPhase, generatedSceneActive);

    if (generatedSceneActive)
        supervox::ui::drawGeneratedStaticScenePanels(g, generatedScene, generatedSceneLayout);

    const auto generatedChromeActive = generatedSceneActive && generatedStaticChromeReady;
    if (generatedChromeActive)
        drawGeneratedStaticChrome(g, usesWarmModeVisuals());

    if (isAdvancedView)
    {
        drawAdvancedPanel(g, layout.canvas);
#if SHOW_BLUEPRINT_OVERLAY
        drawBlueprintOverlay(g);
#endif
        return;
    }

    const auto energy = juce::jlimit(0.0f, 1.0f, go * 0.78f + audioEnv * 0.24f + peakEnv * 0.22f);

    auto header = layout.titleBlock;
    g.setColour(text().withAlpha(0.78f));
    g.setFont(juce::FontOptions(static_cast<float>(juce::jlimit(11, 13, header.getHeight() / 6)), juce::Font::bold));
    g.drawText("SUPER AUDIO", header.removeFromTop(juce::roundToInt(header.getHeight() * 0.23f)), juce::Justification::centred);
    g.setColour(text().withAlpha(0.90f));
    g.setFont(juce::FontOptions(juce::jlimit(30.0f, 42.0f, static_cast<float>(header.getHeight()) / 1.70f),
                                juce::Font::bold | juce::Font::italic));
    g.drawText("Super Vox", header.removeFromTop(juce::roundToInt(header.getHeight() * 0.54f)), juce::Justification::centred);
    g.setColour(text().withAlpha(0.68f));
    g.setFont(juce::FontOptions(static_cast<float>(juce::jlimit(10, 12, header.getHeight() / 4)), juce::Font::bold));
    g.drawText(isChinese() ? cn(reinterpret_cast<const char*>(u8"一键获得更专业的主播声音。")) : "One Click. Better Voice.",
               header.removeFromTop(18), juce::Justification::centred);

    const auto topRail = layout.modeRow.reduced(0, juce::roundToInt(layout.modeRow.getHeight() * 0.12f)).toFloat()
        .expanded(static_cast<float>(layout.modeRow.getWidth()) * 0.015f,
                  static_cast<float>(layout.modeRow.getHeight()) * 0.05f);
    if (! generatedSceneActive)
        supervox::ui::drawModeRail(g, getChromeState(), topRail, 0.82f + energy * 0.12f);

    const auto sliderOrbBounds = goSlider.getBounds().toFloat().reduced(10.0f);
    const auto visualOrbDiameter = juce::jmin(sliderOrbBounds.getWidth(), sliderOrbBounds.getHeight()) * 0.88f;
    auto orbBounds = juce::Rectangle<float>(visualOrbDiameter, visualOrbDiameter)
        .withCentre(sliderOrbBounds.getCentre().translated(0.0f, visualOrbDiameter * 0.020f));
    auto generatedGoDrawn = false;
    if (generatedChromeActive && generatedGoSpriteReady)
    {
        const supervox::ui::SuperVoxUILayoutAdapter adapter(getLocalBounds());
        using BoundsKind = supervox::ui::SuperVoxUILayoutAdapter::BoundsKind;
        if (const auto target = adapter.getComponentBounds("goOrb", BoundsKind::visual))
        {
            const auto diameter = static_cast<float>(juce::jmin(target->getWidth(), target->getHeight()));
            const auto squareTarget = juce::Rectangle<float>(diameter, diameter)
                                          .withCentre(target->toFloat().getCentre());
            generatedGoDrawn = drawGeneratedGoSprite(g, squareTarget);
            if (generatedGoDrawn)
                orbBounds = squareTarget;
        }
    }

    if (!generatedGoDrawn)
        supervox::ui::drawGoOrb(g, getChromeState(), orbBounds, {});

    drawGoTypography(g, orbBounds);

    g.setFont(juce::FontOptions(juce::jlimit(12.5f, 15.0f, orbBounds.getHeight() * 0.065f), juce::Font::bold));
    g.setColour(text().withAlpha(0.78f));
    const auto goDiameter = juce::jmin(orbBounds.getWidth(), orbBounds.getHeight());
    const auto goCentre = orbBounds.getCentre();
    const auto innerCoreDiameter = goDiameter * (usesWarmModeVisuals() ? 0.59f : 0.64f);
    const auto innerCoreBounds = juce::Rectangle<float>(innerCoreDiameter, innerCoreDiameter).withCentre(goCentre.translated(0.0f, goDiameter * 0.009f));
    g.drawText("Super Vox Macro",
               innerCoreBounds.toNearestInt()
                              .withY(juce::roundToInt(innerCoreBounds.getY() + innerCoreBounds.getHeight() * 0.49f))
                              .withHeight(22),
               juce::Justification::centred);
    g.setColour(text().withAlpha(0.88f));
    const auto goPercentageBaseHeight = juce::jlimit(24.0f, 31.0f, orbBounds.getHeight() * 0.132f);
    auto goValueBounds = innerCoreBounds.toNearestInt()
                                      .withY(juce::roundToInt(innerCoreBounds.getY() + innerCoreBounds.getHeight() * 0.68f))
                                      .withHeight(32);
    auto goPercentageScale = 1.0f;
    if (generatedChromeActive)
    {
        const supervox::ui::SuperVoxUILayoutAdapter adapter(getLocalBounds());
        using BoundsKind = supervox::ui::SuperVoxUILayoutAdapter::BoundsKind;
        goValueBounds = adapter.getComponentBounds("goValue", BoundsKind::text).value_or(goValueBounds);
        goPercentageScale = adapter.isValid() ? adapter.getScale() : 1.0f;
    }
    drawGoPercentage(g,
                     juce::String(static_cast<int>(std::round(go * 100.0f))) + "%",
                     goValueBounds,
                     goPercentageBaseHeight,
                     goPercentageScale);

    if (generatedChromeActive && generatedSpaceSpritesReady)
    {
        const supervox::ui::SuperVoxUILayoutAdapter adapter(getLocalBounds());
        using BoundsKind = supervox::ui::SuperVoxUILayoutAdapter::BoundsKind;
        if (const auto target = adapter.getComponentBounds("spaceKnob", BoundsKind::visual))
        {
            const auto diameter = static_cast<float>(juce::jmin(target->getWidth(), target->getHeight()));
            const auto squareTarget = juce::Rectangle<float>(diameter, diameter)
                                          .withCentre(target->toFloat().getCentre());
            drawGeneratedSpaceSprite(g, usesWarmModeVisuals(), squareTarget);
        }
    }

    const auto spaceGlass = layout.spaceCard;
    if (! generatedSceneActive)
        drawGlassCard(g, spaceGlass, {}, 0.82f + energy * 0.12f);
    auto spaceHeader = spaceGlass.reduced(20, 8).removeFromTop(20);
    auto spaceTitleBounds = spaceHeader.removeFromLeft(spaceHeader.getWidth() / 2);
    auto spaceValueBounds = spaceHeader;
    if (generatedChromeActive)
    {
        const supervox::ui::SuperVoxUILayoutAdapter adapter(getLocalBounds());
        using BoundsKind = supervox::ui::SuperVoxUILayoutAdapter::BoundsKind;
        spaceTitleBounds = adapter.getComponentBounds("spaceTitle", BoundsKind::text).value_or(spaceTitleBounds);
        spaceValueBounds = adapter.getComponentBounds("spaceValue", BoundsKind::text).value_or(spaceValueBounds);
    }
    g.setColour(text().withAlpha(0.90f));
    g.setFont(juce::FontOptions(14.2f, juce::Font::bold));
    g.drawText(getText("Space", reinterpret_cast<const char*>(u8"空间 Space")), spaceTitleBounds,
               juce::Justification::centredLeft);
    g.setColour(text().withAlpha(0.74f));
    g.setFont(juce::FontOptions(12.4f, juce::Font::bold));
    g.drawText(juce::String(static_cast<int>(std::round(spaceMiniSlider.getValue() * 100.0))) + "%",
               spaceValueBounds, juce::Justification::centred);

    const auto layer2Card = layout.layer2Card;
    if (! generatedSceneActive)
    {
        drawGlassCard(g, layer2Card, {}, 0.62f + energy * 0.08f);

        const auto cardFrame = layer2Card.toFloat().reduced(1.0f);
        const auto cardRadius = juce::jlimit(18.0f, 34.0f, cardFrame.getHeight() * 0.23f);
        g.setColour(juce::Colours::white.withAlpha(0.145f));
        g.drawRoundedRectangle(cardFrame, cardRadius, 0.82f);
        g.setColour(getModeAccent().withAlpha(0.070f));
        g.drawRoundedRectangle(cardFrame.reduced(1.8f), cardRadius - 1.8f, 0.58f);
        g.setColour(juce::Colours::white.withAlpha(0.150f));
        g.drawLine(cardFrame.getX() + cardRadius,
                   cardFrame.getY() + 1.0f,
                   cardFrame.getRight() - cardRadius,
                   cardFrame.getY() + 1.0f,
                   0.65f);

        const auto glassButton = layout.layer2Button.toFloat();
        const auto accent = getModeAccent();
        const auto buttonRadius = glassButton.getHeight() * 0.50f;

        g.setColour(ink().withAlpha(0.018f));
        g.fillRoundedRectangle(glassButton.translated(0.0f, 2.4f).expanded(1.4f, 0.8f), buttonRadius + 2.0f);
        g.setColour(juce::Colours::white.withAlpha(0.018f + energy * 0.006f));
        g.fillRoundedRectangle(glassButton.expanded(0.8f, 0.4f), buttonRadius + 1.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.058f),
                                               glassButton.getX(), glassButton.getY(),
                                               ink().withAlpha(0.020f),
                                               glassButton.getRight(), glassButton.getBottom(),
                                               false));
        g.fillRoundedRectangle(glassButton, buttonRadius);
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.155f),
                                               glassButton.getCentreX(), glassButton.getY(),
                                               juce::Colours::transparentWhite,
                                               glassButton.getCentreX(), glassButton.getY() + glassButton.getHeight() * 0.46f,
                                               false));
        g.fillRoundedRectangle(glassButton.reduced(2.0f), buttonRadius - 2.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colours::transparentWhite,
                                               glassButton.getCentreX(), glassButton.getY() + glassButton.getHeight() * 0.48f,
                                               ink().withAlpha(0.018f),
                                               glassButton.getCentreX(), glassButton.getBottom(),
                                               false));
        g.fillRoundedRectangle(glassButton.reduced(3.0f), buttonRadius - 3.0f);
        g.setColour(juce::Colours::white.withAlpha(0.360f));
        g.drawRoundedRectangle(glassButton.reduced(0.5f), buttonRadius, 0.88f);
        g.setColour(accent.withAlpha(0.145f));
        g.drawRoundedRectangle(glassButton.reduced(1.6f), buttonRadius - 1.5f, 0.66f);
        g.setColour(juce::Colours::white.withAlpha(0.225f));
        g.drawLine(glassButton.getX() + buttonRadius * 0.70f,
                   glassButton.getY() + 1.2f,
                   glassButton.getRight() - buttonRadius * 0.70f,
                   glassButton.getY() + 1.2f,
                   0.78f);
    }

    g.setColour(text().withAlpha(0.88f));
    g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    auto l2Text = layer2Card.reduced(18, 10);
    g.drawText(getText("Advanced Panel", reinterpret_cast<const char*>(u8"进入高级面板")),
               l2Text.removeFromTop(l2Text.getHeight() / 2), juce::Justification::centred);
    g.drawText("Layer 2", l2Text, juce::Justification::centred);

    drawMeterFader(g, inputGainSlider, "IN", voxProcessor.getInputPeakDb(), displayedInputPeakDb, false, generatedChromeActive);
    drawMeterFader(g, outputGainSlider, "OUT", voxProcessor.getOutputPeakDb(), displayedOutputPeakDb, true, generatedChromeActive);

    juce::ignoreUnused(goValueLabel);

#if SHOW_BLUEPRINT_OVERLAY
    drawBlueprintOverlay(g);
#endif
}

void SuperVoxAudioProcessorEditor::paintOverChildren(juce::Graphics& g)
{
    drawAiEnhanceTextShimmer(g);
    drawGeneratedSliderOverlays(g);
}

void SuperVoxAudioProcessorEditor::drawGoTypography(juce::Graphics& g, juce::Rectangle<float> orbBounds)
{
    const auto diameter = juce::jmin(orbBounds.getWidth(), orbBounds.getHeight());
    const auto accent = getModeAccent();
    const auto goFont = makeGoTypographyFont(juce::jlimit(40.0f, 55.0f, diameter * 0.242f), 0.024f);
    const auto bangFont = makeGoTypographyFont(goFont.getHeight() * 0.70f, 0.060f);
    const auto goText = juce::String("GO");
    const auto bangText = juce::String("!!!");
    const auto gap = diameter * 0.020f;
    const auto goW = goFont.getStringWidthFloat(goText);
    const auto bangW = bangFont.getStringWidthFloat(bangText);
    const auto totalW = goW + gap + bangW;
    const auto innerCoreDiameter = diameter * (usesWarmModeVisuals() ? 0.59f : 0.64f);
    const auto innerCoreBounds = juce::Rectangle<float>(innerCoreDiameter, innerCoreDiameter).withCentre(orbBounds.getCentre().translated(0.0f, diameter * 0.009f));
    const auto baselineY = innerCoreBounds.getY() + innerCoreBounds.getHeight() * 0.345f;
    const auto startX = innerCoreBounds.getCentreX() - totalW * 0.5f;
    const auto textH = goFont.getHeight() * 1.15f;
    const auto goBounds = juce::Rectangle<float>(startX, baselineY - textH * 0.50f, goW + 4.0f, textH);
    const auto bangBounds = juce::Rectangle<float>(startX + goW + gap, baselineY - textH * 0.435f, bangW + 4.0f, textH * 0.92f);

    auto drawTextPair = [&] (juce::Colour colour, juce::Point<float> offset)
    {
        g.setColour(colour);
        g.setFont(goFont);
        g.drawText(goText, goBounds.translated(offset.x, offset.y), juce::Justification::centredLeft, false);
        g.setFont(bangFont);
        g.drawText(bangText, bangBounds.translated(offset.x, offset.y), juce::Justification::centredLeft, false);
    };

    drawTextPair(accent.withAlpha(usesWarmModeVisuals() ? 0.15f : 0.18f), { 0.0f, diameter * 0.010f });
    drawTextPair(accent.withAlpha(usesWarmModeVisuals() ? 0.10f : 0.13f), { 0.0f, diameter * 0.019f });
    drawTextPair(juce::Colours::white.withAlpha(0.13f), { 0.0f, -diameter * 0.005f });
    drawTextPair(juce::Colour::fromRGB(244, 238, 224).withAlpha(0.96f), {});
}

void SuperVoxAudioProcessorEditor::drawAiEnhanceTextShimmer(juce::Graphics& g)
{
    if (isAdvancedView || ! beastModeButton.isVisible())
        return;

    const auto visualActive = beastModeButton.getToggleState()
        || static_cast<bool>(beastModeButton.getProperties().getWithDefault("forceActiveVisual", false));
    if (! visualActive)
        return;

    const auto label = beastModeButton.getButtonText();
    if (! label.containsIgnoreCase("AI") && ! label.containsChar(juce::juce_wchar(0x589e)))
        return;

    const auto buttonBounds = beastModeButton.getBounds();
    const auto textBounds = buttonBounds.toFloat().reduced(buttonBounds.getHeight() * 0.30f,
                                                           buttonBounds.getHeight() * 0.23f);
    if (textBounds.isEmpty())
        return;

    juce::Graphics::ScopedSaveState saved(g);
    g.reduceClipRegion(textBounds.toNearestInt());

    const auto warmMode = usesWarmModeVisuals();
    const auto accent = warmMode ? juce::Colour::fromRGB(255, 211, 104)
                                 : juce::Colour::fromRGB(76, 232, 255);
    const auto bright = warmMode ? juce::Colour::fromRGB(255, 244, 190)
                                 : juce::Colour::fromRGB(214, 252, 255);
    const auto fontSize = juce::jlimit(11.1f, 13.1f, static_cast<float>(buttonBounds.getHeight()) * 0.36f);
    const juce::Font font(juce::FontOptions(fontSize, juce::Font::bold));
    juce::GlyphArrangement glyphs;
    glyphs.addFittedText(font,
                         label,
                         textBounds.getX(),
                         textBounds.getY(),
                         textBounds.getWidth(),
                         textBounds.getHeight(),
                         juce::Justification::centred,
                         1,
                         0.92f);

    juce::Path textPath;
    glyphs.createPath(textPath);
    if (textPath.isEmpty())
        return;

    g.reduceClipRegion(textPath);

    g.setColour(accent.withAlpha(warmMode ? 0.94f : 0.90f));
    g.fillPath(textPath);
    g.setColour(bright.withAlpha(warmMode ? 0.28f : 0.24f));
    g.fillPath(textPath);

    const auto sweepW = textBounds.getWidth() * 0.72f;
    const auto travel = textBounds.getWidth() + sweepW * 1.18f;
    const auto now = static_cast<float>(juce::Time::getMillisecondCounterHiRes() * 0.001);
    const auto loop = std::fmod(now * (warmMode ? 1.18f : 1.08f), 1.0f);
    const auto alpha = warmMode ? 1.0f : 1.0f;
    const auto drawSweep = [&] (float phaseOffset, float opacity)
    {
        const auto x = textBounds.getX() - sweepW * 0.82f + std::fmod((loop + phaseOffset) * travel, travel);
        const auto shimmer = juce::Rectangle<float>(x, textBounds.getY(), sweepW, textBounds.getHeight());
        juce::ColourGradient sweep(juce::Colours::transparentWhite, shimmer.getX(), shimmer.getCentreY(),
                                   accent.withAlpha(alpha * opacity), shimmer.getCentreX(), shimmer.getCentreY(), false);
        sweep.addColour(0.32, accent.brighter(0.70f).withAlpha(0.95f * opacity));
        sweep.addColour(0.50, bright.withAlpha(1.0f * opacity));
        sweep.addColour(0.68, accent.withAlpha(0.96f * opacity));
        sweep.addColour(1.0, juce::Colours::transparentWhite);
        g.setGradientFill(sweep);
        g.fillRect(textBounds);
    };

    drawSweep(0.00f, 1.0f);
    drawSweep(0.23f, 0.72f);
    drawSweep(0.46f, 0.96f);
}

juce::Rectangle<int> SuperVoxAudioProcessorEditor::getGoEnergyRepaintBounds() const
{
    return goSlider.getBounds().expanded(juce::jmax(54, juce::roundToInt(goSlider.getWidth() * 0.45f)));
}

void SuperVoxAudioProcessorEditor::mouseEnter(const juce::MouseEvent& event)
{
    if (isPrimaryStateComponent(event.eventComponent))
    {
        repaintPrimaryStateComponent(event.eventComponent);
        return;
    }

    if (event.eventComponent == &goSlider)
    {
        goOrbHovered = true;
        repaint(getGoEnergyRepaintBounds());
    }
}

void SuperVoxAudioProcessorEditor::mouseExit(const juce::MouseEvent& event)
{
    if (isPrimaryStateComponent(event.eventComponent))
    {
        repaintPrimaryStateComponent(event.eventComponent);
        return;
    }

    if (event.eventComponent == &goSlider)
    {
        goOrbHovered = false;
        goOrbPressed = false;
        repaint(getGoEnergyRepaintBounds());
    }
}

void SuperVoxAudioProcessorEditor::mouseDown(const juce::MouseEvent& event)
{
    if (isPrimaryStateComponent(event.eventComponent))
    {
        repaintPrimaryStateComponent(event.eventComponent);
        return;
    }

    if (event.eventComponent == &goSlider)
    {
        goOrbPressed = true;
        repaint(getGoEnergyRepaintBounds());
    }
}

void SuperVoxAudioProcessorEditor::mouseUp(const juce::MouseEvent& event)
{
    if (isPrimaryStateComponent(event.eventComponent))
    {
        repaintPrimaryStateComponent(event.eventComponent);
        return;
    }

    if (event.eventComponent == &goSlider)
    {
        goOrbPressed = false;
        repaint(getGoEnergyRepaintBounds());
        return;
    }

    juce::ignoreUnused(event);
}

void SuperVoxAudioProcessorEditor::resized()
{
    refreshRouteOrderFromParameters();
    const auto layout = getTargetLayout();

    const auto modeGap = juce::jmax(10, juce::roundToInt(layout.modeRow.getWidth() * 0.0185f));
    const auto totalModeW = juce::roundToInt(layout.modeRow.getWidth() * 0.880f);
    const auto modeInsetX = juce::jmax(2, juce::roundToInt(layout.modeRow.getWidth() * 0.0045f));
    const auto modeInsetY = juce::jmax(2, juce::roundToInt(layout.modeRow.getHeight() * 0.135f));
    auto modeWork = juce::Rectangle<int>(totalModeW, layout.modeRow.getHeight()).withCentre(layout.modeRow.getCentre()).reduced(modeInsetX, modeInsetY);
    const auto modeW = (modeWork.getWidth() - modeGap * 3) / 4;
    const auto modeButtonInset = juce::jmax(1, juce::roundToInt(layout.modeRow.getHeight() * 0.035f));
    modeSelector.setBounds(modeWork.removeFromLeft(modeW).reduced(modeButtonInset));
    modeWork.removeFromLeft(modeGap);
    presetSelector.setBounds(modeWork.removeFromLeft(modeW).reduced(modeButtonInset));
    modeWork.removeFromLeft(modeGap);
    beastModeButton.setBounds(modeWork.removeFromLeft(modeW).reduced(modeButtonInset));
    modeWork.removeFromLeft(modeGap);
    languageButton.setBounds(modeWork.removeFromLeft(modeW).reduced(modeButtonInset));

    goSlider.setBounds(layout.goOrb);
    goValueLabel.setBounds(layout.goValue);
    spaceMiniSlider.setBounds(layout.spaceSlider);
    advancedButton.setBounds(layout.layer2Button);
    inputGainSlider.setBounds(layout.inputSlider);
    inputLevelLabel.setBounds(layout.inputLabel);
    outputGainSlider.setBounds(layout.outputSlider);
    outputLevelLabel.setBounds(layout.outputLabel);
    globalMuteButton.setBounds(layout.globalMuteButton);

    const supervox::ui::SuperVoxUILayoutAdapter generatedLayout(getLocalBounds());
    if (generatedLayout.isValid())
    {
        using BoundsKind = supervox::ui::SuperVoxUILayoutAdapter::BoundsKind;
        const auto setGeneratedBounds = [&generatedLayout] (juce::Component& component,
                                                            std::string_view componentId,
                                                            BoundsKind kind)
        {
            if (const auto bounds = generatedLayout.getComponentBounds(componentId, kind))
                component.setBounds(*bounds);
        };

        setGeneratedBounds(modeSelector, "musicModeSegment", BoundsKind::interaction);
        setGeneratedBounds(presetSelector, "airSmoothSegment", BoundsKind::interaction);
        setGeneratedBounds(beastModeButton, "latencySegment", BoundsKind::interaction);
        setGeneratedBounds(languageButton, "languageSegment", BoundsKind::interaction);
        setGeneratedBounds(goSlider, "goOrb", BoundsKind::interaction);
        setGeneratedBounds(goValueLabel, "goValue", BoundsKind::text);
        setGeneratedBounds(inputGainSlider, "inputMeterTrack", BoundsKind::interaction);
        setGeneratedBounds(inputLevelLabel, "inputValue", BoundsKind::text);
        setGeneratedBounds(outputGainSlider, "outputMeterTrack", BoundsKind::interaction);
        setGeneratedBounds(outputLevelLabel, "outputValue", BoundsKind::text);
        const auto meterValueFontHeight = juce::jmax(10.0f, 16.0f * generatedLayout.getScale());
        inputLevelLabel.setFont(juce::FontOptions(meterValueFontHeight, juce::Font::bold));
        outputLevelLabel.setFont(juce::FontOptions(meterValueFontHeight, juce::Font::bold));
        setGeneratedBounds(globalMuteButton, "muteSwitchTrack", BoundsKind::interaction);
        setGeneratedBounds(spaceMiniSlider, "spaceKnob", BoundsKind::interaction);
        setGeneratedBounds(advancedButton, "advancedDropdown", BoundsKind::interaction);

#if JUCE_DEBUG
        const auto assertCircle = [&generatedLayout] (std::string_view componentId, BoundsKind kind)
        {
            const auto bounds = generatedLayout.getComponentBounds(componentId, kind);
            if (!bounds.has_value())
            {
                jassertfalse;
                return;
            }
            jassert(bounds->getWidth() == bounds->getHeight());
        };
        assertCircle("powerButton", BoundsKind::interaction);
        assertCircle("goOrb", BoundsKind::visual);
        assertCircle("spaceKnob", BoundsKind::bounds);
        assertCircle("muteSwitchThumb", BoundsKind::bounds);
        assertCircle("inputPeakDot", BoundsKind::bounds);
        assertCircle("outputPeakDot", BoundsKind::bounds);
#endif
    }

    if (layer2Labels.size() < 39)
        return;

    auto panelBounds = layout.advancedPanel;
    const auto scale = juce::jlimit(0.78f, 1.32f, juce::jmin(getWidth() / 1220.0f, getHeight() / 700.0f));
    auto scaled = [scale] (float value) { return juce::roundToInt(value * scale); };
    backButton.setBounds(panelBounds.getX() + scaled(16.0f), panelBounds.getY() + scaled(14.0f), scaled(100.0f), scaled(34.0f));

    std::array<juce::Rectangle<int>, 5> moduleCards {};
    for (int slot = 0; slot < 5; ++slot)
    {
        const auto module = routeOrder[static_cast<std::size_t>(slot)];
        const auto card = getTopRouteSlotBounds(slot);
        auto controlCard = card.reduced(scaled(8.0f), scaled(8.0f));
        controlCard.removeFromTop(scaled(24.0f));
        moduleCards[static_cast<std::size_t>(module)] = controlCard.reduced(0, scaled(4.0f));
        if (routeDragHandles[static_cast<std::size_t>(module)] != nullptr)
            routeDragHandles[static_cast<std::size_t>(module)]->setBounds(card.reduced(scaled(8.0f), scaled(8.0f)));
    }

    auto eqCard = moduleCards[0];
    auto compCard = moduleCards[1];
    auto airCard = moduleCards[2];
    auto smartCard = moduleCards[3];
    auto tapeCard = moduleCards[4];

    auto eqButtons = eqCard.removeFromTop(scaled(20.0f));
    eqEnableButton.setBounds(eqButtons.removeFromLeft(eqButtons.getWidth() / 2).reduced(2));
    eqSmartButton.setBounds(eqButtons.reduced(2));
    eqCard.removeFromTop(scaled(2.0f));
    auto eqBands = eqCard;
    std::array<juce::Slider*, 5> freqSliders {{ &eq1FreqSlider, &eq2FreqSlider, &eq3FreqSlider, &eq4FreqSlider, &eq5FreqSlider }};
    std::array<juce::Slider*, 5> gainSliders {{ &eq1GainSlider, &eq2GainSlider, &eq3GainSlider, &eq4GainSlider, &eq5GainSlider }};
    for (int i = 0; i < 5; ++i)
    {
        auto column = eqBands.removeFromLeft(eqBands.getWidth() / (5 - i)).reduced(2, 0);
        auto freqBounds = column.removeFromTop(column.getHeight() / 2).reduced(1, 0);
        layoutSliderWithLabel(*freqSliders[static_cast<std::size_t>(i)],
                              *layer2Labels[static_cast<std::size_t>(i * 2)],
                              freqBounds.expanded(scaled(5.0f), 0));
        layoutSliderWithLabel(*gainSliders[static_cast<std::size_t>(i)],
                              *layer2Labels[static_cast<std::size_t>(i * 2 + 1)],
                              column.reduced(1, 0));
    }

    auto compButtons = compCard.removeFromTop(scaled(20.0f));
    compEnableButton.setBounds(compButtons.removeFromLeft(compButtons.getWidth() / 2).reduced(2));
    compSmartButton.setBounds(compButtons.reduced(2));
    compCard.removeFromTop(scaled(2.0f));
    auto compWork = compCard.reduced(scaled(2.0f), 0);
    auto compRow1 = compWork.removeFromTop(compWork.getHeight() / 2);
    auto compRow2 = compWork;
    layoutSliderWithLabel(compThresholdSlider, *layer2Labels[10], compRow1.removeFromLeft(compRow1.getWidth() / 2).reduced(4, 0));
    layoutSliderWithLabel(compRatioSlider, *layer2Labels[11], compRow1.reduced(4, 0));
    layoutSliderWithLabel(compAttackSlider, *layer2Labels[12], compRow2.removeFromLeft(compRow2.getWidth() / 3).reduced(3, 0));
    layoutSliderWithLabel(compReleaseSlider, *layer2Labels[13], compRow2.removeFromLeft(compRow2.getWidth() / 2).reduced(3, 0));
    layoutSliderWithLabel(compGainSlider, *layer2Labels[14], compRow2.reduced(3, 0));

    airExciterButton.setBounds(airCard.removeFromTop(scaled(22.0f)).reduced(2));
    airCard.removeFromTop(scaled(6.0f));
    auto airRow = airCard.removeFromTop(juce::jmax(1, airCard.getHeight()));
    layoutSliderWithLabel(airFreqSlider, *layer2Labels[15], airRow.removeFromLeft(airRow.getWidth() / 2).reduced(3));
    layoutSliderWithLabel(airMixSlider, *layer2Labels[16], airRow.reduced(3));
    layoutSliderWithLabel(smartEqMixSlider, *layer2Labels[17], smartCard.reduced(scaled(12.0f), scaled(18.0f)));
    layoutSliderWithLabel(colorDriveSlider, *layer2Labels[18], tapeCard.reduced(scaled(12.0f), scaled(18.0f)));

    auto shapeCol = layout.advancedColumns[0].reduced(scaled(10.0f), scaled(8.0f));
    shapeCol.removeFromTop(scaled(34.0f));
    shapeCol.reduce(0, scaled(8.0f));
    auto spaceCol = layout.advancedColumns[1].reduced(scaled(10.0f), scaled(8.0f));
    spaceCol.removeFromTop(scaled(34.0f));
    spaceCol.reduce(0, scaled(8.0f));
    auto effectsCol = layout.advancedColumns[2].reduced(scaled(10.0f), scaled(8.0f));
    effectsCol.removeFromTop(scaled(34.0f));
    effectsCol.reduce(0, scaled(8.0f));
    auto outputCol = layout.advancedColumns[3].reduced(scaled(10.0f), scaled(8.0f));
    outputCol.removeFromTop(scaled(34.0f));
    outputCol.reduce(0, scaled(8.0f));
    const auto sectionGap = scaled(7.0f);
    const auto subHeaderH = scaled(20.0f);
    auto subContent = [subHeaderH, scaled] (juce::Rectangle<int> card)
    {
        card.reduce(scaled(9.0f), scaled(4.0f));
        card.removeFromTop(subHeaderH);
        return card;
    };

    auto sendsCard = subContent(shapeCol);
    auto sendsTop = sendsCard.removeFromTop((sendsCard.getHeight() - scaled(6.0f)) / 2);
    sendsCard.removeFromTop(scaled(6.0f));
    layoutSliderWithLabel(parallelCompSlider, *layer2Labels[21], sendsTop.removeFromLeft(sendsTop.getWidth() / 2).reduced(4, 0));
    layoutSliderWithLabel(widenerSlider, *layer2Labels[20], sendsTop.reduced(4, 0));
    layoutSliderWithLabel(spaceSlider, *layer2Labels[19], sendsCard.removeFromLeft(sendsCard.getWidth() / 2).reduced(4, 0));
    layoutSliderWithLabel(crushSlider, *layer2Labels[22], sendsCard.reduced(4, 0));

    auto motionCard = subContent(effectsCol);
    auto motionTop = motionCard.removeFromTop(juce::roundToInt(motionCard.getHeight() * 0.54f));
    layoutSliderWithLabel(wideRateSlider, *layer2Labels[34], motionTop.removeFromLeft(motionTop.getWidth() / 3).reduced(4, 0));
    layoutSliderWithLabel(compAttackHelperSlider, *layer2Labels[35], motionTop.removeFromLeft(motionTop.getWidth() / 2).reduced(4, 0));
    layoutSliderWithLabel(compReleaseHelperSlider, *layer2Labels[36], motionTop.reduced(4, 0));
    motionCard.removeFromTop(scaled(8.0f));
    const auto tubeButtonH = scaled(34.0f);
    tubeMod1Button.setBounds(motionCard.removeFromTop(tubeButtonH).reduced(4, 2));
    motionCard.removeFromTop(scaled(7.0f));
    tubeMod2Button.setBounds(motionCard.removeFromTop(tubeButtonH).reduced(4, 2));

    auto delayOuter = removeSection(spaceCol, 0.555f, sectionGap);
    auto delayCard = subContent(delayOuter);
    auto delayTop = delayCard.removeFromTop(scaled(25.0f));
    delaySmartButton.setBounds(delayTop.removeFromLeft(scaled(76.0f)).reduced(2));
    delayTop.removeFromLeft(scaled(5.0f));
    delayBpmSyncButton.setBounds(delayTop.removeFromLeft(scaled(112.0f)).reduced(2));
    delayTop.removeFromLeft(scaled(5.0f));
    tapTempoButton.setBounds(delayTop.removeFromLeft(juce::jmin(scaled(78.0f), delayTop.getWidth())).reduced(2));
    delayCard.removeFromTop(scaled(2.0f));
    auto delayModeRow = delayCard.removeFromTop(scaled(27.0f));
    delayModeSelector.setBounds(delayModeRow.reduced(2));
    const auto bpmSync = delayBpmSyncButton.getToggleState();
    if (bpmSync)
    {
        delayCard.removeFromTop(scaled(3.0f));
        const auto slotW = delayCard.getWidth() / 4;
        auto delayAmountSlot = delayCard.removeFromLeft(slotW).reduced(5, 0);
        auto leftSlot = delayCard.removeFromLeft(slotW).reduced(5, 0);
        auto rightSlot = delayCard.removeFromLeft(slotW).reduced(5, 0);
        auto fbSlot = delayCard.reduced(5, 0);
        layoutSliderWithLabel(delayAmountSlider, *layer2Labels[30], delayAmountSlot);
        layer2Labels[31]->setBounds(leftSlot.removeFromTop(scaled(16.0f)));
        leftSlot.removeFromTop(scaled(18.0f));
        delayLeftDivisionSelector.setBounds(leftSlot.removeFromTop(scaled(28.0f)).reduced(1, 0));
        layer2Labels[32]->setBounds(rightSlot.removeFromTop(scaled(16.0f)));
        rightSlot.removeFromTop(scaled(18.0f));
        delayRightDivisionSelector.setBounds(rightSlot.removeFromTop(scaled(28.0f)).reduced(1, 0));
        layoutSliderWithLabel(delayFeedbackSlider, *layer2Labels[33], fbSlot);
    }
    else
    {
        delayCard.removeFromTop(scaled(3.0f));
        const auto slotW = delayCard.getWidth() / 4;
        auto delayAmountSlot = delayCard.removeFromLeft(slotW).reduced(4, 0);
        auto leftSlot = delayCard.removeFromLeft(slotW).reduced(4, 0);
        auto rightSlot = delayCard.removeFromLeft(slotW).reduced(4, 0);
        auto fbSlot = delayCard.reduced(4, 0);
        layoutSliderWithLabel(delayAmountSlider, *layer2Labels[30], delayAmountSlot);
        layoutSliderWithLabel(delayLeftSlider, *layer2Labels[31], leftSlot);
        layoutSliderWithLabel(delayRightSlider, *layer2Labels[32], rightSlot);
        layoutSliderWithLabel(delayFeedbackSlider, *layer2Labels[33], fbSlot);
    }

    auto reverbCard = subContent(spaceCol);
    auto reverbTop = reverbCard.removeFromTop(scaled(24.0f));
    reverbSmartButton.setBounds(reverbTop.removeFromLeft(scaled(76.0f)).reduced(2));
    reverbTop.removeFromLeft(scaled(6.0f));
    spaceRoutingSelector.setBounds(reverbTop.reduced(2));
    reverbCard.removeFromTop(scaled(1.0f));
    auto revSlots = reverbCard.withTrimmedBottom(scaled(8.0f));
    std::array<juce::Slider*, 7> revSliders {{ &reverbMixSlider, &reverbPredelaySlider, &reverbLengthSlider, &reverbHighCutSlider,
                                                &reverbLowCutSlider, &reverbDampHighSlider, &reverbDampLowSlider }};
    for (std::size_t i = 0; i < revSliders.size(); ++i)
    {
        auto slot = revSlots.removeFromLeft(revSlots.getWidth() / static_cast<int>(revSliders.size() - i));
        layoutSliderWithLabel(*revSliders[i], *layer2Labels[23 + i], slot.reduced(2, 0));
    }

    auto outputMeters = subContent(outputCol);
    auto outputTop = outputMeters.removeFromTop((outputMeters.getHeight() - scaled(10.0f)) / 2);
    outputMeters.removeFromTop(scaled(10.0f));
    layoutSliderWithLabel(advancedInputGainSlider, *layer2Labels[37], outputTop.reduced(8, 0));
    layoutSliderWithLabel(advancedOutputGainSlider, *layer2Labels[38], outputMeters.reduced(8, 0));

    for (auto* label : layer2Labels)
        label->toFront(false);
    for (auto* slider : layer2Sliders)
        slider->toFront(false);
    for (auto* button : { static_cast<juce::Component*>(&eqEnableButton), static_cast<juce::Component*>(&compEnableButton),
                          static_cast<juce::Component*>(&compSmartButton), static_cast<juce::Component*>(&eqSmartButton),
                          static_cast<juce::Component*>(&airExciterButton), static_cast<juce::Component*>(&reverbSmartButton),
                          static_cast<juce::Component*>(&delaySmartButton), static_cast<juce::Component*>(&delayBpmSyncButton),
                          static_cast<juce::Component*>(&tubeMod1Button),
                          static_cast<juce::Component*>(&tubeMod2Button), static_cast<juce::Component*>(&tapTempoButton),
                          static_cast<juce::Component*>(&delayModeSelector),
                          static_cast<juce::Component*>(&spaceRoutingSelector),
                          static_cast<juce::Component*>(&delayLeftDivisionSelector),
                          static_cast<juce::Component*>(&delayRightDivisionSelector),
                          static_cast<juce::Component*>(&backButton) })
        button->toFront(false);
    for (auto& handle : routeDragHandles)
        if (handle != nullptr)
            handle->toBack();

    for (auto* c : mainViewComponents)
        c->setVisible(! isAdvancedView);
    for (auto* c : layer2Components)
        c->setVisible(isAdvancedView);

    delayLeftDivisionSelector.setVisible(isAdvancedView && bpmSync);
    delayRightDivisionSelector.setVisible(isAdvancedView && bpmSync);
    delayLeftSlider.setVisible(isAdvancedView && ! bpmSync);
    delayRightSlider.setVisible(isAdvancedView && ! bpmSync);
    layer2Labels[31]->setVisible(isAdvancedView);
    layer2Labels[32]->setVisible(isAdvancedView);
}

float SuperVoxAudioProcessorEditor::smoothVisualValue(float current, float target, float attack, float release) noexcept
{
    return current + (target - current) * (target > current ? attack : release);
}

void SuperVoxAudioProcessorEditor::advanceMotionFoundation(float rmsTarget, float peakTarget, float goTarget)
{
    audioEnv = smoothVisualValue(audioEnv, rmsTarget, 0.23f, 0.070f);
    peakEnv = smoothVisualValue(peakEnv, peakTarget, 0.38f, 0.095f);
    smoothedGo += (goTarget - smoothedGo) * 0.18f;

    const auto modeSpeed = usesWarmModeVisuals() ? 1.12f : 1.34f;
    const auto visualDrive = juce::jlimit(0.0f, 1.0f, audioEnv * 0.70f + peakEnv * 0.45f);
    motionIdlePhase += (twoPi / (30.0f * 7.20f)) * (modeSpeed + visualDrive * 0.10f);
    motionSlowPhase += (twoPi / (30.0f * 17.50f)) * (modeSpeed + visualDrive * 0.08f);
    if (motionIdlePhase > twoPi)
        motionIdlePhase -= twoPi;
    if (motionSlowPhase > twoPi)
        motionSlowPhase -= twoPi;

    const auto visualEnergy = juce::jlimit(0.0f, 1.0f, 0.18f + audioEnv * 0.82f + peakEnv * 0.46f + smoothedGo * 0.10f);
    visualPhase += (usesWarmModeVisuals() ? 0.0105f : 0.0125f)
                 + smoothedGo * 0.0022f
                 + visualEnergy * (usesWarmModeVisuals() ? 0.0048f : 0.0058f);
    if (visualPhase > 10000.0f)
        visualPhase -= 10000.0f;

    goEnergyPhase = motionIdlePhase;
    goIdleBreath = 0.5f + 0.5f * std::sin(motionIdlePhase);
}

void SuperVoxAudioProcessorEditor::timerCallback()
{
    if (isDestroying)
        return;

    if (! isShowing())
        return;

    const auto meterDb = juce::jmax(voxProcessor.getInputMeterDb(), voxProcessor.getOutputMeterDb());
    const auto peakDb = juce::jmax(voxProcessor.getInputPeakDb(), voxProcessor.getOutputPeakDb());
    const auto rmsTarget = juce::jlimit(0.0f, 1.0f, (meterDb + 60.0f) / 42.0f);
    const auto peakTarget = juce::jlimit(0.0f, 1.0f, (peakDb + 38.0f) / 30.0f);
    advanceMotionFoundation(rmsTarget, peakTarget, getGoNormalised());
    prepareGeneratedMotion(supervox::ui::SuperVoxUILayoutAdapter(getLocalBounds()).getScale());
    compGrDb += (voxProcessor.getCompGainReductionDb() - compGrDb) * 0.18f;

    if (! isAdvancedView)
    {
        const auto pointerOverGo = goSlider.getScreenBounds().contains(juce::Desktop::getInstance().getMousePosition());
        if (goOrbHovered != pointerOverGo)
            goOrbHovered = pointerOverGo;
    }
    else
    {
        goOrbHovered = false;
        goOrbPressed = false;
    }

    goHoverVisual += ((goOrbHovered ? 1.0f : 0.0f) - goHoverVisual) * 0.16f;
    goPressVisual += ((goOrbPressed ? 1.0f : 0.0f) - goPressVisual) * 0.34f;

    airExciterButton.setAlpha(1.0f);
    airExciterButton.setEnabled(true);

    updateLanguageText();

    const auto inDb = voxProcessor.getInputPeakDb();
    const auto outDb = voxProcessor.getOutputPeakDb();
    auto updateDisplayedPeak = [this] (float targetDb, float& displayedDb, int& holdFrames)
    {
        const auto clampedTarget = juce::jlimit(-60.0f, 12.0f, targetDb);
        if (! meterDisplayInitialised)
        {
            displayedDb = clampedTarget;
            holdFrames = 0;
            return;
        }

        if (clampedTarget > displayedDb + 0.6f)
        {
            displayedDb = clampedTarget;
            holdFrames = 11;
            return;
        }

        if (holdFrames > 0)
        {
            --holdFrames;
            return;
        }

        displayedDb += (clampedTarget - displayedDb) * 0.075f;
        if (std::abs(displayedDb - clampedTarget) < 0.05f)
            displayedDb = clampedTarget;
    };
    updateDisplayedPeak(inDb, displayedInputPeakDb, inputPeakHoldFrames);
    updateDisplayedPeak(outDb, displayedOutputPeakDb, outputPeakHoldFrames);
    meterDisplayInitialised = true;

    const auto inputPeakText = displayedInputPeakDb <= -59.5f ? juce::String("-inf dB")
                                                               : juce::String(displayedInputPeakDb, 1) + " dB";
    const auto outputPeakText = displayedOutputPeakDb <= -59.5f ? juce::String("-inf dB")
                                                                 : juce::String(displayedOutputPeakDb, 1) + " dB";
    inputLevelLabel.setText(inputPeakText + "  |  " + getText("TRIM ", reinterpret_cast<const char*>(u8"微调 "))
                                + formatTrimDb(static_cast<float>(inputGainSlider.getValue())),
                            juce::dontSendNotification);
    outputLevelLabel.setText(outputPeakText + "  |  " + getText("TRIM ", reinterpret_cast<const char*>(u8"微调 "))
                                 + formatTrimDb(static_cast<float>(outputGainSlider.getValue())),
                             juce::dontSendNotification);
    inputLevelLabel.setColour(juce::Label::textColourId,
                              inDb > -0.2f ? sunsetGold()
                                           : inDb > -3.0f ? sunsetGold()
                                                          : text().withAlpha(0.58f));
    outputLevelLabel.setColour(juce::Label::textColourId,
                               outDb > -0.2f ? sunsetGold()
                                             : outDb > -3.0f ? sunsetGold()
                                                             : text().withAlpha(0.58f));

    if (isAdvancedView)
    {
        repaint();
    }
    else
    {
        const auto layout = getTargetLayout();
        repaint(layout.modeRow.expanded(12));
        repaint(layout.goOrb.expanded(juce::jmax(42, juce::roundToInt(layout.goOrb.getWidth() * 0.22f))));
        repaint(layout.spaceCard.expanded(8));
        repaint(layout.layer2Card.expanded(8));
        repaint(layout.inputCard.expanded(8));
        repaint(layout.outputCard.expanded(8));
    }
}

bool SuperVoxAudioProcessorEditor::isInterestedInDragSource(const juce::DragAndDropTarget::SourceDetails& details)
{
    return parseRouteDescription(details.description) >= 0;
}

void SuperVoxAudioProcessorEditor::itemDragMove(const juce::DragAndDropTarget::SourceDetails& details)
{
    highlightedDropSlot = isAdvancedView ? getRouteDropSlot(details.localPosition) : -1;
    repaint();
}

void SuperVoxAudioProcessorEditor::itemDragExit(const juce::DragAndDropTarget::SourceDetails&)
{
    highlightedDropSlot = -1;
    repaint();
}

void SuperVoxAudioProcessorEditor::itemDropped(const juce::DragAndDropTarget::SourceDetails& details)
{
    const auto sourceModule = parseRouteDescription(details.description);
    const auto targetSlot = getRouteDropSlot(details.localPosition);
    highlightedDropSlot = -1;

    if (sourceModule >= 0 && targetSlot >= 0)
        handleRouteDrop(sourceModule, targetSlot);

    repaint();
}

void SuperVoxAudioProcessorEditor::clearPendingPresetAction() noexcept
{
    pendingPresetAction = {};
    hasPendingPresetAction = false;
}

void SuperVoxAudioProcessorEditor::queuePresetAction(PendingPresetAction action)
{
    if (isDestroying)
        return;

    pendingPresetAction = action;
    hasPendingPresetAction = action.type != PendingPresetActionType::none;
    triggerAsyncUpdate();
}

void SuperVoxAudioProcessorEditor::handleAsyncUpdate()
{
    if (isDestroying)
        return;

    if (hasPendingPresetAction)
    {
        const auto action = pendingPresetAction;
        clearPendingPresetAction();

        const juce::ScopedValueSetter<bool> actionGuard(presetActionExecuting, true);
        executePendingPresetAction(action);
    }

    flushDeferredUiRefresh();
}

bool SuperVoxAudioProcessorEditor::canRefreshUiImmediately() const noexcept
{
    return ! isDestroying && ! presetActionExecuting;
}

void SuperVoxAudioProcessorEditor::requestPresetChoicesRebuild()
{
    presetMenuRebuildPending = true;
    if (canRefreshUiImmediately())
        triggerAsyncUpdate();
}

void SuperVoxAudioProcessorEditor::requestLocalizedChoicesRebuild()
{
    localizedChoicesRebuildPending = true;
    if (canRefreshUiImmediately())
        triggerAsyncUpdate();
}

void SuperVoxAudioProcessorEditor::requestControlsRefresh()
{
    controlsRefreshPending = true;
    repaintRefreshPending = true;
    if (canRefreshUiImmediately())
        triggerAsyncUpdate();
}

void SuperVoxAudioProcessorEditor::flushDeferredUiRefresh()
{
    if (! canRefreshUiImmediately())
        return;

    if (localizedChoicesRebuildPending)
    {
        localizedChoicesRebuildPending = false;
        presetMenuRebuildPending = false;
        rebuildLocalizedChoicesNow();
    }
    else if (presetMenuRebuildPending)
    {
        presetMenuRebuildPending = false;
        rebuildPresetChoicesNow();
    }

    if (controlsRefreshPending)
    {
        controlsRefreshPending = false;
        refreshControlsFromApvtsNow();
    }

    if (repaintRefreshPending)
    {
        repaintRefreshPending = false;
        updateLanguageText();
        resized();
        repaint();
    }
}

void SuperVoxAudioProcessorEditor::executePendingPresetAction(const PendingPresetAction& action)
{
    if (isDestroying)
        return;

    switch (action.type)
    {
        case PendingPresetActionType::switchMode:
        {
            voxProcessor.switchToMode(action.modeIndex);
            setPlainParameter(voxProcessor.getApvts(), supervox::params::LANGUAGE_CN, action.preserveLanguageCn ? 1.0f : 0.0f);
            requestPresetChoicesRebuild();
            requestControlsRefresh();
            break;
        }
        case PendingPresetActionType::saveUserPreset:
            presetSelector.setSelectedId(lastPresetSelectorId, juce::dontSendNotification);
            promptAndSaveUserPreset();
            break;
        case PendingPresetActionType::openPresetFolder:
            presetSelector.setSelectedId(lastPresetSelectorId, juce::dontSendNotification);
            openCurrentUserPresetFolder();
            break;
        case PendingPresetActionType::selectUserPreset:
        case PendingPresetActionType::selectFactoryPreset:
            handlePresetMenuSelection(action.selectedId);
            break;
        case PendingPresetActionType::none:
        default:
            break;
    }
}

void SuperVoxAudioProcessorEditor::updateLanguageText()
{
    if (isDestroying)
        return;

    const auto zh = isChinese();
    const auto popupAccent = getModeAccent();
    const auto accent = getModeAccent();
    const auto accent2 = getModeAccent2();
    for (auto* box : { &modeSelector,
                       static_cast<juce::ComboBox*>(&presetSelector),
                       &delayModeSelector,
                       &spaceRoutingSelector,
                       &delayLeftDivisionSelector,
                       &delayRightDivisionSelector })
        stylePopupColours(*box, popupAccent);

    for (auto* slider : layer2Sliders)
    {
        if (slider != nullptr)
            styleSliderTheme(*slider, accent, accent2);
    }

    for (auto* label : layer2Labels)
    {
        if (label != nullptr)
            label->setColour(juce::Label::textColourId, text().withAlpha(0.90f));
    }

    if (zh != lastLanguageState)
    {
        lastLanguageState = zh;
        requestLocalizedChoicesRebuild();
    }

    beastModeButton.setButtonText(beastModeButton.getToggleState()
                                      ? getText("Low Latency", reinterpret_cast<const char*>(u8"低延迟"))
                                      : getText("AI Enhance", reinterpret_cast<const char*>(u8"AI增强")));
    languageButton.setButtonText(cn(reinterpret_cast<const char*> (u8"EN / 中文")));
    advancedButton.setButtonText({});
    backButton.setButtonText({});
    eqEnableButton.setButtonText(getText("EQ", reinterpret_cast<const char*>(u8"均衡")));
    compEnableButton.setButtonText(getText("Comp", reinterpret_cast<const char*>(u8"压缩")));
    compSmartButton.setButtonText(getText("Smart Comp", reinterpret_cast<const char*>(u8"智能压缩")));
    eqSmartButton.setButtonText(getText("Smart EQ", reinterpret_cast<const char*>(u8"智能 EQ")));
    airExciterButton.setButtonText(getText("Air Exciter", reinterpret_cast<const char*>(u8"空气激励")));
    reverbSmartButton.setButtonText(getText("Smart", reinterpret_cast<const char*>(u8"智能")));
    delaySmartButton.setButtonText(getText("Smart", reinterpret_cast<const char*>(u8"智能")));
    delayBpmSyncButton.setButtonText(getText("BPM Sync", reinterpret_cast<const char*>(u8"BPM同步")));
    globalMuteButton.setButtonText(getText("Mute", reinterpret_cast<const char*>(u8"静音")));
    tubeMod1Button.setButtonText(getText("Mic Warmth", reinterpret_cast<const char*>(u8"麦克风暖味")));
    tubeMod2Button.setButtonText(getText("Crush Route", reinterpret_cast<const char*>(u8"压碎路由")));
    if (auto* tubeRoute = voxProcessor.getApvts().getRawParameterValue(supervox::params::TUBE_MOD2))
    {
        const auto crushRoute = tubeRoute->load(std::memory_order_relaxed) >= 0.5f;
        tubeMod1Button.setToggleState(! crushRoute, juce::dontSendNotification);
        tubeMod2Button.setToggleState(crushRoute, juce::dontSendNotification);
    }
    const auto tempoLabel = voxProcessor.hasHostTempo()
        ? juce::String(static_cast<int>(std::round(voxProcessor.getCurrentTempoBpm()))) + " BPM"
        : juce::String(static_cast<int>(std::round(displayedTapBpm))) + " TAP";
    tapTempoButton.setButtonText(tempoLabel);
}

void SuperVoxAudioProcessorEditor::rebuildLocalizedChoices()
{
    if (! canRefreshUiImmediately())
    {
        requestLocalizedChoicesRebuild();
        return;
    }

    rebuildLocalizedChoicesNow();
}

void SuperVoxAudioProcessorEditor::rebuildLocalizedChoicesNow()
{
    const juce::ScopedValueSetter<bool> callbackGuard(suppressPresetCallbacks, true);
    auto getParameterChoiceId = [this] (const char* parameterId, int fallbackId)
    {
        if (auto* value = voxProcessor.getApvts().getRawParameterValue(parameterId))
            return static_cast<int>(value->load(std::memory_order_relaxed) + 0.5f) + 1;

        return fallbackId;
    };

    const auto modeId = modeSelector.getSelectedId() > 0
        ? modeSelector.getSelectedId()
        : getParameterChoiceId(supervox::params::MODE_SELECT, 1);
    const auto delayId = delayModeSelector.getSelectedId() > 0
        ? delayModeSelector.getSelectedId()
        : getParameterChoiceId(supervox::params::DELAY_MODE, 1);
    const auto spaceRoutingId = spaceRoutingSelector.getSelectedId() > 0
        ? spaceRoutingSelector.getSelectedId()
        : getParameterChoiceId(supervox::params::SPACE_ROUTING, 1);
    const auto leftDivisionId = delayLeftDivisionSelector.getSelectedId() > 0
        ? delayLeftDivisionSelector.getSelectedId()
        : getParameterChoiceId(supervox::params::DELAY_LEFT_DIVISION, 2);
    const auto rightDivisionId = delayRightDivisionSelector.getSelectedId() > 0
        ? delayRightDivisionSelector.getSelectedId()
        : getParameterChoiceId(supervox::params::DELAY_RIGHT_DIVISION, 3);

    modeSelector.clear(juce::dontSendNotification);
    modeSelector.addItem(getText("Streamer Mode", reinterpret_cast<const char*>(u8"主播模式")), 1);
    modeSelector.addItem(getText("Music Mode", reinterpret_cast<const char*>(u8"音乐模式")), 2);
    modeSelector.setSelectedId(juce::jlimit(1, 2, modeId > 0 ? modeId : 1), juce::dontSendNotification);
    rebuildPresetChoicesNow();

    delayModeSelector.clear(juce::dontSendNotification);
    delayModeSelector.addItem(getText("Ping-Pong", reinterpret_cast<const char*>(u8"乒乓延迟")), 1);
    delayModeSelector.addItem(getText("Tape Stereo", reinterpret_cast<const char*>(u8"磁带立体声")), 2);
    delayModeSelector.addItem(getText("Mono", reinterpret_cast<const char*>(u8"单声道延迟")), 3);
    delayModeSelector.setSelectedId(delayId > 0 ? delayId : 1, juce::dontSendNotification);

    spaceRoutingSelector.clear(juce::dontSendNotification);
    spaceRoutingSelector.addItem(getText("Delay > Reverb", reinterpret_cast<const char*>(u8"延迟 > 混响")), 1);
    spaceRoutingSelector.addItem(getText("Reverb > Delay", reinterpret_cast<const char*>(u8"混响 > 延迟")), 2);
    spaceRoutingSelector.setSelectedId(spaceRoutingId > 0 ? spaceRoutingId : 1, juce::dontSendNotification);

    auto populateDivision = [] (juce::ComboBox& box, int previousId, int fallbackId)
    {
        box.clear(juce::dontSendNotification);
        box.addItem("1/4", 1);
        box.addItem("1/8", 2);
        box.addItem("1/8D", 3);
        box.addItem("1/8T", 4);
        box.addItem("1/16", 5);
        box.addItem("1/16D", 6);
        box.addItem("1/16T", 7);
        box.setSelectedId(previousId > 0 ? previousId : fallbackId, juce::dontSendNotification);
    };
    populateDivision(delayLeftDivisionSelector, leftDivisionId, 2);
    populateDivision(delayRightDivisionSelector, rightDivisionId, 3);
}

void SuperVoxAudioProcessorEditor::rebuildPresetChoices()
{
    if (! canRefreshUiImmediately())
    {
        requestPresetChoicesRebuild();
        return;
    }

    rebuildPresetChoicesNow();
}

void SuperVoxAudioProcessorEditor::rebuildPresetChoicesNow()
{
    const auto folderIndex = juce::jmax(0, modeSelector.getSelectedId() - 1);
    const auto& folder = supervox::core::getFolderByIndex(folderIndex);
    userPresetEntries = voxProcessor.getUserPresetsForMode(folderIndex);
    auto& selectedUserPresetName = selectedUserPresetNameByMode[static_cast<std::size_t>(juce::jlimit(0, 1, folderIndex))];
    selectedUserPresetName = voxProcessor.getCurrentUserPresetNameForMode(folderIndex);

    auto factoryId = 1;
    if (auto* preset = voxProcessor.getApvts().getRawParameterValue(supervox::params::PRESET_SELECT))
        factoryId += static_cast<int>(preset->load(std::memory_order_relaxed) + 0.5f);

    presetSelector.clear(juce::dontSendNotification);

    const auto saveLabel = getText("Save Current As User Preset...", reinterpret_cast<const char*>(u8"保存当前为我的预制..."));
    const auto openLabel = getText("Open Preset Folder...", reinterpret_cast<const char*>(u8"打开预设文件夹..."));
    presetSelector.addItem(saveLabel, presetCommandSaveId);
    presetSelector.addItem(openLabel, presetCommandOpenFolderId);
    presetSelector.addSeparator();
    presetSelector.addSectionHeading(getText("Factory Presets", reinterpret_cast<const char*>(u8"官方预制")));
    for (std::size_t i = 0; i < folder.presetCount; ++i)
    {
        const auto& preset = folder.presets[i];
        if (! preset.visibleInPresetMenu)
            continue;

        const auto itemId = static_cast<int>(i) + 1;
        presetSelector.addItem(getPresetDisplayText(preset), itemId);
    }

    if (! userPresetEntries.isEmpty())
    {
        presetSelector.addSeparator();
        presetSelector.addSectionHeading(getText("User Presets", reinterpret_cast<const char*>(u8"我的预制")));
        for (int i = 0; i < userPresetEntries.size(); ++i)
        {
            const auto name = userPresetEntries.getReference(i).name;
            const auto itemId = userPresetItemIdBase + i;
            presetSelector.addItem(name, itemId);
        }
    }

    const auto maxFactoryId = static_cast<int>(folder.presetCount);
    auto firstVisibleFactoryId = 1;
    for (std::size_t i = 0; i < folder.presetCount; ++i)
    {
        if (folder.presets[i].visibleInPresetMenu)
        {
            firstVisibleFactoryId = static_cast<int>(i) + 1;
            break;
        }
    }

    const auto isVisibleFactoryId = [&folder] (int itemId)
    {
        const auto presetIndex = itemId - 1;
        return presetIndex >= 0
            && presetIndex < static_cast<int>(folder.presetCount)
            && folder.presets[static_cast<std::size_t>(presetIndex)].visibleInPresetMenu;
    };

    auto selectedId = 0;
    if (selectedUserPresetName.isNotEmpty())
    {
        for (int i = 0; i < userPresetEntries.size(); ++i)
        {
            if (userPresetEntries.getReference(i).name == selectedUserPresetName)
            {
                selectedId = userPresetItemIdBase + i;
                break;
            }
        }
    }

    if (selectedId == 0)
    {
        selectedUserPresetName.clear();
        selectedId = juce::jlimit(1, maxFactoryId, factoryId);
        if (! isVisibleFactoryId(selectedId))
            selectedId = firstVisibleFactoryId;
    }

    lastPresetSelectorId = selectedId;
    presetSelector.setSelectedId(lastPresetSelectorId, juce::dontSendNotification);
    presetSelector.repaint();
}

void SuperVoxAudioProcessorEditor::handlePresetMenuSelection(int selectedId)
{
    if (selectedId == presetCommandSaveId)
    {
        presetSelector.setSelectedId(lastPresetSelectorId, juce::dontSendNotification);
        promptAndSaveUserPreset();
        return;
    }

    if (selectedId == presetCommandOpenFolderId)
    {
        presetSelector.setSelectedId(lastPresetSelectorId, juce::dontSendNotification);
        openCurrentUserPresetFolder();
        return;
    }

    if (selectedId >= userPresetItemIdBase)
    {
        const auto userIndex = selectedId - userPresetItemIdBase;
        if (userIndex >= 0 && userIndex < userPresetEntries.size())
        {
            const auto preserveLanguageCn = isChinese();
            juce::String error;
            if (voxProcessor.loadUserPreset(userPresetEntries.getReference(userIndex), error))
            {
                setPlainParameter(voxProcessor.getApvts(), supervox::params::LANGUAGE_CN, preserveLanguageCn ? 1.0f : 0.0f);
                const auto userMode = juce::jlimit(0, 1, userPresetEntries.getReference(userIndex).modeIndex);
                selectedUserPresetNameByMode[static_cast<std::size_t>(userMode)] = userPresetEntries.getReference(userIndex).name;
                lastPresetSelectorId = selectedId;
                presetSelector.setSelectedId(selectedId, juce::dontSendNotification);
                presetSelector.repaint();
                refreshAfterPresetLoad();
                return;
            }

            juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                                   "Super Vox",
                                                   error.isNotEmpty() ? error : "Could not load the selected user preset.");
        }

        presetSelector.setSelectedId(lastPresetSelectorId, juce::dontSendNotification);
        return;
    }

    if (selectedId >= 1)
    {
        const auto factoryIndex = selectedId - 1;
        const auto folderIndex = juce::jmax(0, modeSelector.getSelectedId() - 1);
        const auto& folder = supervox::core::getFolderByIndex(folderIndex);
        if (factoryIndex < 0
            || factoryIndex >= static_cast<int>(folder.presetCount)
            || ! folder.presets[static_cast<std::size_t>(factoryIndex)].visibleInPresetMenu)
        {
            presetSelector.setSelectedId(lastPresetSelectorId, juce::dontSendNotification);
            return;
        }

        const auto preserveLanguageCn = isChinese();
        setPlainParameter(voxProcessor.getApvts(), supervox::params::PRESET_SELECT, static_cast<float>(factoryIndex));
        voxProcessor.applyCurrentPresetToParameters();
        setPlainParameter(voxProcessor.getApvts(), supervox::params::LANGUAGE_CN, preserveLanguageCn ? 1.0f : 0.0f);
        const auto modeIndex = juce::jlimit(0, 1, modeSelector.getSelectedId() - 1);
        selectedUserPresetNameByMode[static_cast<std::size_t>(modeIndex)].clear();
        lastPresetSelectorId = selectedId;
        presetSelector.repaint();
        refreshAfterPresetLoad();
        return;
    }

    presetSelector.setSelectedId(lastPresetSelectorId, juce::dontSendNotification);
}

void SuperVoxAudioProcessorEditor::promptAndSaveUserPreset()
{
    juce::Component::SafePointer<SuperVoxAudioProcessorEditor> safeThis(this);
    auto alert = std::make_unique<juce::AlertWindow>("Save User Preset",
                                                    "Enter a name for the current Super Vox settings.",
                                                    juce::AlertWindow::NoIcon,
                                                    this);
    alert->addTextEditor("presetName", "User Preset", "Preset Name");
    alert->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    alert->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));

    auto* alertPtr = alert.get();
    alert->enterModalState(true,
        juce::ModalCallbackFunction::create([safeThis, alertPtr] (int result)
        {
            std::unique_ptr<juce::AlertWindow> ownedAlert(alertPtr);
            if (safeThis == nullptr)
                return;

            if (result != 1)
                return;

            const auto requestedName = ownedAlert->getTextEditorContents("presetName").trim();
            if (requestedName.isEmpty())
                return;

            const auto modeIndex = juce::jmax(0, safeThis->modeSelector.getSelectedId() - 1);
            safeThis->saveUserPresetWithName(requestedName, modeIndex, false);
        }),
        false);
    alert.release();
}

void SuperVoxAudioProcessorEditor::saveUserPresetWithName(const juce::String& requestedName,
                                                          int modeIndex,
                                                          bool allowOverwrite)
{
    if (! allowOverwrite && voxProcessor.userPresetNameExists(requestedName, modeIndex))
    {
        juce::Component::SafePointer<SuperVoxAudioProcessorEditor> safeThis(this);
        juce::AlertWindow::showOkCancelBox(juce::AlertWindow::WarningIcon,
                                           "Super Vox",
                                           "A preset with this name already exists. Replace it?",
                                           "Replace",
                                           "Cancel / Rename",
                                           this,
                                           juce::ModalCallbackFunction::create([safeThis, requestedName, modeIndex] (int result)
                                           {
                                               if (result == 1 && safeThis != nullptr)
                                                   safeThis->saveUserPresetWithName(requestedName, modeIndex, true);
                                           }));
        return;
    }

    juce::String savedName;
    juce::String error;
    if (! voxProcessor.saveCurrentUserPreset(requestedName, modeIndex, savedName, error, allowOverwrite))
    {
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                               "Super Vox",
                                               error.isNotEmpty() ? error : "Could not save the user preset.");
        return;
    }

    const juce::ScopedValueSetter<bool> guard(suppressPresetCallbacks, true);
    selectedUserPresetNameByMode[static_cast<std::size_t>(modeIndex == 1 ? 1 : 0)] = savedName;
    voxProcessor.markCurrentUserPresetSelection(modeIndex, savedName);
    rebuildPresetChoices();
    for (int i = 0; i < userPresetEntries.size(); ++i)
    {
        if (userPresetEntries.getReference(i).name == savedName)
        {
            lastPresetSelectorId = userPresetItemIdBase + i;
            presetSelector.setSelectedId(lastPresetSelectorId, juce::dontSendNotification);
            presetSelector.repaint();
            break;
        }
    }
}

void SuperVoxAudioProcessorEditor::openCurrentUserPresetFolder()
{
    const auto modeIndex = juce::jmax(0, modeSelector.getSelectedId() - 1);
    juce::String error;
    if (! voxProcessor.ensureUserPresetFolderForMode(modeIndex, error))
    {
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                               "Super Vox",
                                               error.isNotEmpty() ? error : "Could not create the user preset folder.");
        return;
    }

    voxProcessor.getUserPresetDirectoryForMode(modeIndex).revealToUser();
}

void SuperVoxAudioProcessorEditor::refreshControlsFromApvts()
{
    if (! canRefreshUiImmediately())
    {
        requestControlsRefresh();
        return;
    }

    refreshControlsFromApvtsNow();
}

void SuperVoxAudioProcessorEditor::refreshControlsFromApvtsNow()
{
    const juce::ScopedValueSetter<bool> callbackGuard(suppressPresetCallbacks, true);
    auto choiceId = [this] (const char* parameterId, int fallbackId)
    {
        if (auto* value = voxProcessor.getApvts().getRawParameterValue(parameterId))
            return static_cast<int>(value->load(std::memory_order_relaxed) + 0.5f) + 1;

        return fallbackId;
    };

    modeSelector.setSelectedId(juce::jlimit(1, 2, choiceId(supervox::params::MODE_SELECT, 1)), juce::dontSendNotification);
    delayModeSelector.setSelectedId(juce::jlimit(1, 3, choiceId(supervox::params::DELAY_MODE, 1)), juce::dontSendNotification);
    spaceRoutingSelector.setSelectedId(juce::jlimit(1, 2, choiceId(supervox::params::SPACE_ROUTING, 1)), juce::dontSendNotification);
    delayLeftDivisionSelector.setSelectedId(juce::jlimit(1, 7, choiceId(supervox::params::DELAY_LEFT_DIVISION, 2)), juce::dontSendNotification);
    delayRightDivisionSelector.setSelectedId(juce::jlimit(1, 7, choiceId(supervox::params::DELAY_RIGHT_DIVISION, 3)), juce::dontSendNotification);

    if (auto* language = voxProcessor.getApvts().getRawParameterValue(supervox::params::LANGUAGE_CN))
        languageButton.setToggleState(language->load(std::memory_order_relaxed) >= 0.5f, juce::dontSendNotification);

    rebuildLocalizedChoices();

    if (auto* tubeRoute = voxProcessor.getApvts().getRawParameterValue(supervox::params::TUBE_MOD2))
    {
        const auto crushRoute = tubeRoute->load(std::memory_order_relaxed) >= 0.5f;
        tubeMod1Button.setToggleState(! crushRoute, juce::dontSendNotification);
        tubeMod2Button.setToggleState(crushRoute, juce::dontSendNotification);
    }

    refreshRouteOrderFromParameters();
}

void SuperVoxAudioProcessorEditor::refreshAfterPresetLoad()
{
    if (! canRefreshUiImmediately())
    {
        requestControlsRefresh();
        return;
    }

    refreshAfterPresetLoadNow();
}

void SuperVoxAudioProcessorEditor::refreshAfterPresetLoadNow()
{
    refreshControlsFromApvtsNow();
    updateLanguageText();
    resized();
    repaint();
}

void SuperVoxAudioProcessorEditor::layoutSliderWithLabel(juce::Slider& slider,
                                                         juce::Label& label,
                                                         juce::Rectangle<int> bounds)
{
    label.setBounds(bounds.removeFromTop(16));
    slider.setBounds(bounds.reduced(0, 1));
    slider.toFront(false);
    label.toFront(false);
}

void SuperVoxAudioProcessorEditor::layoutFaderWithLabel(juce::Slider& slider,
                                                        juce::Label& label,
                                                        juce::Rectangle<int> bounds)
{
    label.setBounds(bounds.removeFromTop(22));
    bounds.removeFromTop(8);
    slider.setBounds(bounds.removeFromTop(44).reduced(4, 8));
    slider.toFront(false);
    label.toFront(false);
}

void SuperVoxAudioProcessorEditor::prepareGeneratedStaticScenes(float preferredScale)
{
    if (generatedStaticScenesPrepared)
        return;

    generatedStaticScenesPrepared = true;

    const auto loadTheme = [this, preferredScale] (std::string_view theme,
                                                    std::string_view backgroundId,
                                                    std::string_view stripId,
                                                    std::string_view modeCardId,
                                                    std::string_view footerId)
    {
        supervox::ui::GeneratedStaticSceneImages images;
        images.background = generatedAssetSkin.getImage(backgroundId, theme, "base", preferredScale);
        images.mainControlStrip = generatedAssetSkin.getImage(stripId, theme, "base", preferredScale);
        images.modeCard = generatedAssetSkin.getImage(modeCardId, theme, "base", preferredScale);
        images.footer = generatedAssetSkin.getImage(footerId, theme, "base", preferredScale);
        return images;
    };

    blueGeneratedStaticScene = loadTheme("blue",
                                         "ui_background_blue_base_2x",
                                         "main_control_strip_blue_base_2x",
                                         "mode_card_blue_base_2x",
                                         "footer_blue_base_2x");
    goldGeneratedStaticScene = loadTheme("gold",
                                         "ui_background_gold_base_2x",
                                         "main_control_strip_gold_base_2x",
                                         "mode_card_gold_base_2x",
                                         "footer_gold_base_2x");

    generatedStaticScenesReady = supervox::ui::isGeneratedStaticSceneComplete(blueGeneratedStaticScene)
        && supervox::ui::isGeneratedStaticSceneComplete(goldGeneratedStaticScene);

#if JUCE_DEBUG
    jassert(! supervox::ui::isGeneratedStaticSceneComplete({}));
    jassert(! generatedAssetSkin.getImage("missing_generated_static_scene_asset",
                                          "shared",
                                          "base",
                                          preferredScale).isValid());
#endif
}

void SuperVoxAudioProcessorEditor::prepareGeneratedStaticChrome(float preferredScale)
{
    if (generatedStaticChromePrepared)
        return;

    generatedStaticChromePrepared = true;

    const auto loadTheme = [this, preferredScale] (std::string_view theme,
                                                    std::string_view prefix)
    {
        GeneratedStaticChromeThemeImages images;
        const auto id = [prefix] (std::string_view component, std::string_view state)
        {
            return std::string(component) + "_" + std::string(prefix) + "_" + std::string(state) + "_2x";
        };
        images.powerIdle = generatedAssetSkin.getImage(id("power", "idle"), theme, "idle", preferredScale);
        images.undoIdle = generatedAssetSkin.getImage(id("undo", "idle"), theme, "idle", preferredScale);
        images.redoIdle = generatedAssetSkin.getImage(id("redo", "idle"), theme, "idle", preferredScale);
        images.muteOff = generatedAssetSkin.getImage(id("mute", "off"), theme, "off", preferredScale);
        images.muteOn = generatedAssetSkin.getImage(id("mute", "on"), theme, "on", preferredScale);
        images.muteDisabled = generatedAssetSkin.getImage(id("mute", "disabled"), theme, "disabled", preferredScale);
        images.inputMeterFill = generatedAssetSkin.getImage(id("input_meter_fill", "base"), theme, "base", preferredScale);
        images.outputMeterFill = generatedAssetSkin.getImage(id("output_meter_fill", "base"), theme, "base", preferredScale);
        images.inputPeakDot = generatedAssetSkin.getImage(id("input_peak_dot", "base"), theme, "base", preferredScale);
        images.outputPeakDot = generatedAssetSkin.getImage(id("output_peak_dot", "base"), theme, "base", preferredScale);
        return images;
    };

    blueGeneratedStaticChrome = loadTheme("blue", "blue");
    goldGeneratedStaticChrome = loadTheme("gold", "gold");
    generatedInputMeterTrack = generatedAssetSkin.getImage("input_meter_shared_base_2x", "shared", "base", preferredScale);
    generatedOutputMeterTrack = generatedAssetSkin.getImage("output_meter_shared_base_2x", "shared", "base", preferredScale);

    const auto complete = [] (const GeneratedStaticChromeThemeImages& images)
    {
        return images.powerIdle.isValid()
            && images.undoIdle.isValid()
            && images.redoIdle.isValid()
            && images.muteOff.isValid()
            && images.muteOn.isValid()
            && images.muteDisabled.isValid()
            && images.inputMeterFill.isValid()
            && images.outputMeterFill.isValid()
            && images.inputPeakDot.isValid()
            && images.outputPeakDot.isValid();
    };

    generatedStaticChromeReady = complete(blueGeneratedStaticChrome)
        && complete(goldGeneratedStaticChrome)
        && generatedInputMeterTrack.isValid()
        && generatedOutputMeterTrack.isValid();
    setGeneratedStaticChromeProperties(generatedStaticChromeReady);
}

void SuperVoxAudioProcessorEditor::prepareGeneratedGoSprite(float preferredScale)
{
    if (generatedGoSpritePrepared)
        return;

    generatedGoSpritePrepared = true;
    constexpr auto assetId = "go_orb_blue_frames60_10x6_2x";
    constexpr auto theme = "blueToGold";

    generatedGoSpriteSpec = generatedAssetSkin.getSpriteSpec(assetId, theme, preferredScale);
    if (!generatedGoSpriteSpec.has_value()
        || generatedGoSpriteSpec->pageCount <= 0
        || generatedGoSpriteSpec->pageCount > static_cast<int>(generatedGoSpritePages.size()))
    {
        generatedGoSpriteSpec.reset();
        return;
    }

    for (auto pageIndex = 0; pageIndex < generatedGoSpriteSpec->pageCount; ++pageIndex)
    {
        auto atlas = generatedAssetSkin.getSpriteAtlas(assetId, theme, preferredScale, pageIndex);
        if (!atlas.isValid())
        {
            generatedGoSpriteSpec.reset();
            generatedGoSpritePages.fill({});
            return;
        }

        generatedGoSpritePages[static_cast<std::size_t>(pageIndex)] = std::move(atlas);
    }

    generatedGoSpriteReady = true;
}

bool SuperVoxAudioProcessorEditor::drawGeneratedGoSprite(juce::Graphics& g,
                                                          juce::Rectangle<float> targetBounds)
{
    if (!generatedGoSpriteReady || !generatedGoSpriteSpec.has_value() || targetBounds.isEmpty())
        return false;

    const auto& spec = *generatedGoSpriteSpec;
    const auto normalized = juce::jlimit(0.0, 1.0,
        goSlider.valueToProportionOfLength(goSlider.getValue()));
    const auto frameIndex = juce::jlimit(0,
                                         spec.frameCount - 1,
                                         static_cast<int>(std::round(normalized * static_cast<double>(spec.frameCount - 1))));
    const auto source = generatedAssetSkin.getFrameSourceBounds(spec, frameIndex);
    if (!source.isValid() || source.pageIndex >= static_cast<int>(generatedGoSpritePages.size()))
        return false;

    const auto& atlas = generatedGoSpritePages[static_cast<std::size_t>(source.pageIndex)];
    if (!atlas.isValid())
        return false;

    const auto diameter = juce::jmin(targetBounds.getWidth(), targetBounds.getHeight());
    const auto squareTarget = juce::Rectangle<float>(diameter, diameter).withCentre(targetBounds.getCentre());
    const auto destination = squareTarget.toNearestInt();
    g.drawImage(atlas,
                destination.getX(), destination.getY(), destination.getWidth(), destination.getHeight(),
                source.bounds.getX(), source.bounds.getY(), source.bounds.getWidth(), source.bounds.getHeight(),
                false);
    return true;
}

void SuperVoxAudioProcessorEditor::prepareGeneratedSpaceSprites(float preferredScale)
{
    if (generatedSpaceSpritesPrepared)
        return;

    generatedSpaceSpritesPrepared = true;
    constexpr auto blueAssetId = "space_knob_shared_frames64_8x8_2x";
    constexpr auto goldAssetId = "space_knob_gold_frames64_8x8_2x";

    generatedSpaceBlueSpriteSpec = generatedAssetSkin.getSpriteSpec(blueAssetId, "blue", preferredScale);
    generatedSpaceGoldSpriteSpec = generatedAssetSkin.getSpriteSpec(goldAssetId, "gold", preferredScale);

    const auto specsMatch = generatedSpaceBlueSpriteSpec.has_value()
        && generatedSpaceGoldSpriteSpec.has_value()
        && generatedSpaceBlueSpriteSpec->scale == generatedSpaceGoldSpriteSpec->scale
        && generatedSpaceBlueSpriteSpec->frameCount == generatedSpaceGoldSpriteSpec->frameCount
        && generatedSpaceBlueSpriteSpec->columns == generatedSpaceGoldSpriteSpec->columns
        && generatedSpaceBlueSpriteSpec->rows == generatedSpaceGoldSpriteSpec->rows
        && generatedSpaceBlueSpriteSpec->pageCount == 1
        && generatedSpaceGoldSpriteSpec->pageCount == 1
        && generatedSpaceBlueSpriteSpec->frameWidth == generatedSpaceGoldSpriteSpec->frameWidth
        && generatedSpaceBlueSpriteSpec->frameHeight == generatedSpaceGoldSpriteSpec->frameHeight;

    if (specsMatch)
    {
        generatedSpaceBlueAtlas = generatedAssetSkin.getSpriteAtlas(blueAssetId, "blue", preferredScale);
        generatedSpaceGoldAtlas = generatedAssetSkin.getSpriteAtlas(goldAssetId, "gold", preferredScale);
        generatedSpaceSpritesReady = generatedSpaceBlueAtlas.isValid()
            && generatedSpaceGoldAtlas.isValid();
    }

    if (!generatedSpaceSpritesReady)
    {
        generatedSpaceBlueSpriteSpec.reset();
        generatedSpaceGoldSpriteSpec.reset();
        generatedSpaceBlueAtlas = {};
        generatedSpaceGoldAtlas = {};
        spaceMiniSlider.getProperties().set(generatedStaticChromeProperty, false);
        spaceMiniSlider.repaint();
    }
}

bool SuperVoxAudioProcessorEditor::drawGeneratedSpaceSprite(juce::Graphics& g,
                                                             bool warmMode,
                                                             juce::Rectangle<float> targetBounds)
{
    if (!generatedSpaceSpritesReady || targetBounds.isEmpty())
        return false;

    const auto& specOptional = warmMode ? generatedSpaceGoldSpriteSpec
                                        : generatedSpaceBlueSpriteSpec;
    const auto& atlas = warmMode ? generatedSpaceGoldAtlas : generatedSpaceBlueAtlas;
    if (!specOptional.has_value() || !atlas.isValid())
        return false;

    const auto& spec = *specOptional;
    const auto normalized = juce::jlimit(0.0, 1.0,
        spaceMiniSlider.valueToProportionOfLength(spaceMiniSlider.getValue()));
    const auto frameIndex = juce::jlimit(0,
                                         spec.frameCount - 1,
                                         static_cast<int>(std::round(normalized * static_cast<double>(spec.frameCount - 1))));
    const auto source = generatedAssetSkin.getFrameSourceBounds(spec, frameIndex);
    if (!source.isValid() || source.pageIndex != 0)
        return false;

    const auto diameter = juce::jmin(targetBounds.getWidth(), targetBounds.getHeight());
    const auto destination = juce::Rectangle<float>(diameter, diameter)
                                 .withCentre(targetBounds.getCentre())
                                 .toNearestInt();
    g.drawImage(atlas,
                destination.getX(), destination.getY(), destination.getWidth(), destination.getHeight(),
                source.bounds.getX(), source.bounds.getY(), source.bounds.getWidth(), source.bounds.getHeight(),
                false);
    return true;
}

void SuperVoxAudioProcessorEditor::setGeneratedStaticChromeProperties(bool enabled)
{
    for (auto* component : { static_cast<juce::Component*>(&modeSelector),
                             static_cast<juce::Component*>(&presetSelector),
                             static_cast<juce::Component*>(&beastModeButton),
                             static_cast<juce::Component*>(&languageButton),
                             static_cast<juce::Component*>(&advancedButton),
                             static_cast<juce::Component*>(&globalMuteButton),
                             static_cast<juce::Component*>(&spaceMiniSlider),
                             static_cast<juce::Component*>(&inputGainSlider),
                             static_cast<juce::Component*>(&outputGainSlider) })
    {
        component->getProperties().set(generatedStaticChromeProperty, enabled);
        component->repaint();
    }
}

void SuperVoxAudioProcessorEditor::drawGeneratedStaticChrome(juce::Graphics& g, bool warmMode)
{
    if (! generatedStaticChromeReady)
        return;

    const supervox::ui::SuperVoxUILayoutAdapter adapter(getLocalBounds());
    if (! adapter.isValid())
        return;

    using BoundsKind = supervox::ui::SuperVoxUILayoutAdapter::BoundsKind;
    const auto bounds = [&adapter] (std::string_view componentId)
    {
        return adapter.getComponentBounds(componentId, BoundsKind::visual).value_or(juce::Rectangle<int>());
    };
    const auto draw = [&g, &bounds] (const juce::Image& image, std::string_view componentId)
    {
        const auto target = bounds(componentId);
        if (image.isValid() && ! target.isEmpty())
            g.drawImage(image, target.toFloat(), juce::RectanglePlacement::fillDestination, false);
    };

    const auto& themed = warmMode ? goldGeneratedStaticChrome : blueGeneratedStaticChrome;
    const auto theme = warmMode ? std::string_view("gold") : std::string_view("blue");
    drawGeneratedInteractionState(g, modeSelector, "musicModeSegment",
                                  supervox::ui::VisualStateFamily::ordinaryButton,
                                  modeSelector.getSelectedId() > 0, theme, adapter);
    drawGeneratedInteractionState(g, presetSelector, "airSmoothSegment",
                                  supervox::ui::VisualStateFamily::ordinaryButton,
                                  presetSelector.getSelectedId() > 0, theme, adapter);
    drawGeneratedInteractionState(g, beastModeButton, "latencySegment",
                                  supervox::ui::VisualStateFamily::toggle,
                                  beastModeButton.getToggleState(), theme, adapter);
    drawGeneratedInteractionState(g, languageButton, "languageSegment",
                                  supervox::ui::VisualStateFamily::selection,
                                  languageButton.getToggleState(), theme, adapter);
    drawGeneratedInteractionState(g, advancedButton, "advancedDropdown",
                                  supervox::ui::VisualStateFamily::selection,
                                  isAdvancedView, theme, adapter);
    draw(themed.powerIdle, "powerButton");
    draw(themed.undoIdle, "undoButton");
    draw(themed.redoIdle, "redoButton");
    draw(generatedInputMeterTrack, "inputMeterTrack");
    draw(generatedOutputMeterTrack, "outputMeterTrack");

    const auto drawRuntimeMeter = [&] (const juce::Image& fillImage,
                                       const juce::Image& dotImage,
                                       std::string_view fillComponentId,
                                       std::string_view dotComponentId,
                                       float currentDb,
                                       float displayedDb,
                                       const supervox::generated::MeterTravelRange& travel)
    {
        const auto fillTarget = bounds(fillComponentId);
        const auto dotReference = bounds(dotComponentId);
        if (! fillImage.isValid() || ! dotImage.isValid() || fillTarget.isEmpty() || dotReference.isEmpty())
            return;

        const auto currentLevel = juce::jlimit(0.0f, 1.0f, dbToMeterNorm(currentDb));
        const auto visibleWidth = juce::jlimit(0, fillTarget.getWidth(),
                                               juce::roundToInt(fillTarget.getWidth() * currentLevel));
        if (visibleWidth > 0)
        {
            juce::Graphics::ScopedSaveState savedState(g);
            g.reduceClipRegion(fillTarget.withWidth(visibleWidth));
            g.drawImage(fillImage, fillTarget.toFloat(), juce::RectanglePlacement::fillDestination, false);
        }

        const auto displayedLevel = juce::jlimit(0.0f, 1.0f, dbToMeterNorm(displayedDb));
        const auto designCenterX = juce::jmap(displayedLevel,
                                              static_cast<float>(travel.startCenterX),
                                              static_cast<float>(travel.endCenterX));
        const auto editorCenter = adapter.toEditorPoint({ designCenterX, static_cast<float>(travel.centerY) });
        const auto dotTarget = juce::Rectangle<float>(static_cast<float>(dotReference.getWidth()),
                                                      static_cast<float>(dotReference.getHeight())).withCentre(editorCenter);
        g.drawImage(dotImage, dotTarget, juce::RectanglePlacement::fillDestination, false);
    };

    drawRuntimeMeter(themed.inputMeterFill, themed.inputPeakDot, "inputMeterFill", "inputPeakDot",
                     voxProcessor.getInputPeakDb(), displayedInputPeakDb, supervox::generated::inputPeakDotTravelRange);
    drawRuntimeMeter(themed.outputMeterFill, themed.outputPeakDot, "outputMeterFill", "outputPeakDot",
                     voxProcessor.getOutputPeakDb(), displayedOutputPeakDb, supervox::generated::outputPeakDotTravelRange);

    const auto drawRuntimeTitle = [&] (std::string_view componentId, const juce::String& title)
    {
        if (const auto target = adapter.getComponentBounds(componentId, BoundsKind::text))
        {
            g.setColour(text().withAlpha(0.90f));
            g.setFont(juce::FontOptions(juce::jmax(10.0f, 21.0f * adapter.getScale()), juce::Font::bold));
            g.drawText(title, *target, juce::Justification::centredLeft, false);
        }
    };
    drawRuntimeTitle("inputTitle", getText("INPUT", reinterpret_cast<const char*>(u8"输入 / INPUT")));
    drawRuntimeTitle("outputTitle", getText("OUTPUT", reinterpret_cast<const char*>(u8"输出 / OUTPUT")));

    drawGeneratedInteractionState(g, globalMuteButton, "muteSwitchTrack",
                                  supervox::ui::VisualStateFamily::toggle,
                                  globalMuteButton.getToggleState(), theme, adapter);

    if (const auto target = adapter.getComponentBounds("muteStateText", BoundsKind::text))
    {
        const auto muted = globalMuteButton.getToggleState();
        g.setColour(text().withAlpha(globalMuteButton.isEnabled() ? 0.88f : 0.42f));
        g.setFont(juce::FontOptions(juce::jmax(10.0f, 18.0f * adapter.getScale()), juce::Font::bold));
        g.drawText(getText(muted ? "ON" : "OFF", muted ? "开" : "关"),
                   *target, juce::Justification::centred, false);
    }

}

bool SuperVoxAudioProcessorEditor::drawGeneratedInteractionState(
    juce::Graphics& g,
    juce::Component& component,
    std::string_view componentId,
    supervox::ui::VisualStateFamily family,
    bool active,
    std::string_view theme,
    const supervox::ui::SuperVoxUILayoutAdapter& adapter)
{
    using BoundsKind = supervox::ui::SuperVoxUILayoutAdapter::BoundsKind;
    const auto target = adapter.getComponentBounds(componentId, BoundsKind::visual);
    if (!target.has_value() || target->isEmpty())
        return false;

    const auto resolved = supervox::ui::resolveVisualState(
        family, supervox::ui::captureInteractiveState(component, active));
    const auto fallback = supervox::ui::getStateFallbackChain(resolved.primaryState);
    const auto available = supervox::ui::findAvailableState(fallback, [&] (std::string_view state)
    {
        return generatedAssetSkin.hasComponentAsset(componentId, theme, state, adapter.getScale());
    });
    if (!available.has_value())
        return false;

    const auto image = generatedAssetSkin.getComponentImage(componentId, theme, *available, adapter.getScale());
    if (!image.isValid())
        return false;

    g.drawImage(image, target->toFloat(), juce::RectanglePlacement::fillDestination, false);

    if (resolved.focusOverlay)
    {
        const auto focus = generatedAssetSkin.getComponentImage(componentId, "shared", "focusOverlay", adapter.getScale());
        if (focus.isValid())
            g.drawImage(focus, target->toFloat(), juce::RectanglePlacement::fillDestination, false);
        else
        {
            g.setColour(text().withAlpha(0.82f));
            g.drawRoundedRectangle(target->toFloat().reduced(1.0f),
                                   juce::jmax(4.0f, 10.0f * adapter.getScale()),
                                   juce::jmax(1.0f, 1.5f * adapter.getScale()));
        }
    }

    return true;
}

bool SuperVoxAudioProcessorEditor::isPrimaryStateComponent(const juce::Component* component) const noexcept
{
    return component == &modeSelector
        || component == &presetSelector
        || component == &beastModeButton
        || component == &languageButton
        || component == &globalMuteButton
        || component == &advancedButton
        || component == &spaceMiniSlider;
}

void SuperVoxAudioProcessorEditor::repaintPrimaryStateComponent(const juce::Component* component)
{
    const auto* componentId = component == &modeSelector ? "musicModeSegment"
                            : component == &presetSelector ? "airSmoothSegment"
                            : component == &beastModeButton ? "latencySegment"
                            : component == &languageButton ? "languageSegment"
                            : component == &globalMuteButton ? "muteSwitchTrack"
                            : component == &advancedButton ? "advancedDropdown"
                            : component == &spaceMiniSlider ? "spaceKnob"
                            : nullptr;
    if (componentId == nullptr)
        return;

    const supervox::ui::SuperVoxUILayoutAdapter adapter(getLocalBounds());
    using BoundsKind = supervox::ui::SuperVoxUILayoutAdapter::BoundsKind;
    if (const auto target = adapter.getComponentBounds(componentId, BoundsKind::visual))
        repaint(target->expanded(4));
    else
        repaint(component->getBounds().expanded(4));
}

void SuperVoxAudioProcessorEditor::drawGeneratedSliderOverlays(juce::Graphics& g)
{
    if (isAdvancedView || !generatedStaticChromeReady)
        return;

    const supervox::ui::SuperVoxUILayoutAdapter adapter(getLocalBounds());
    if (!adapter.isValid())
        return;

    using BoundsKind = supervox::ui::SuperVoxUILayoutAdapter::BoundsKind;
    const auto drawOverlay = [&] (juce::Component& component,
                                  std::string_view componentId,
                                  bool hovered)
    {
        const auto target = adapter.getComponentBounds(componentId, BoundsKind::visual);
        if (!target.has_value() || target->isEmpty())
            return;

        const auto drawState = [&] (std::string_view state)
        {
            const auto image = generatedAssetSkin.getComponentImage(componentId, "shared", state, adapter.getScale());
            if (image.isValid())
                g.drawImage(image, target->toFloat(), juce::RectanglePlacement::fillDestination, false);
        };

        if (!component.isEnabled())
        {
            drawState("disabledOverlay");
            return;
        }

        if (hovered)
            drawState("hoverOverlay");
        if (component.hasKeyboardFocus(true))
            drawState("focusOverlay");
    };

    drawOverlay(goSlider, "goOrb", goOrbHovered || goSlider.isMouseOver(true));
    drawOverlay(spaceMiniSlider, "spaceKnob", spaceMiniSlider.isMouseOver(true));
}

supervox::ui::GeneratedStaticSceneLayout SuperVoxAudioProcessorEditor::getGeneratedStaticSceneLayout() const
{
    const supervox::ui::SuperVoxUILayoutAdapter adapter(getLocalBounds());
    if (! adapter.isValid())
        return {};

    const auto region = [&adapter] (std::string_view id)
    {
        return adapter.getRegionBounds(id).value_or(juce::Rectangle<int>());
    };

    return {
        adapter.getContentBounds(),
        region("mainControlStrip"),
        region("modeCardRegion"),
        region("footerPanel")
    };
}

void SuperVoxAudioProcessorEditor::prepareGeneratedMotion(float preferredScale)
{
    const auto layout = getTargetLayout();
    const supervox::ui::MotionCompositorState state {
        layout.canvas.toFloat(),
        visualPhase,
        goIdleBreath,
        audioEnv,
        peakEnv,
        usesWarmModeVisuals(),
        getModeAccent(),
        getModeAccent2()
    };
    generatedMotionRuntime.prepare(generatedAssetSkin, state, preferredScale);
}

void SuperVoxAudioProcessorEditor::renderSunsetLayer(juce::Graphics& g,
                                                     juce::Rectangle<int> canvas,
                                                     float goAmount,
                                                     float phase,
                                                     bool generatedBackgroundActive)
{
    const auto layout = getTargetLayout();
    const auto full = canvas.toFloat();
    const auto active = juce::jlimit(0.0f, 1.0f, goAmount);
    const auto music = usesWarmModeVisuals();
    const auto accent = getModeAccent();
    const auto accent2 = getModeAccent2();
    const supervox::ui::VisualSceneState sceneState {
        full,
        active,
        audioEnv,
        peakEnv,
        phase,
        goIdleBreath,
        music,
        accent,
        accent2
    };
    if (! generatedBackgroundActive)
        supervox::ui::drawCinematicBackdrop(g, sceneState);

    const auto& staticSceneLayer = music ? goldPhase3SceneLayer : bluePhase3SceneLayer;
    if (! generatedBackgroundActive && staticSceneLayer.isValid())
    {
        juce::Graphics::ScopedSaveState sceneSave(g);
        g.setOpacity(music ? 0.86f : 0.84f);
        g.reduceClipRegion(canvas);
        const auto sceneOffsetX = full.getWidth() * (music ? 0.006f : 0.0f);
        const auto sceneOffsetY = full.getHeight() * (music ? 0.026f : 0.040f);
        const auto sceneBounds = full.expanded(full.getWidth() * 0.010f, full.getHeight() * 0.016f)
                                     .translated(sceneOffsetX, sceneOffsetY);
        g.drawImage(staticSceneLayer, sceneBounds, juce::RectanglePlacement::fillDestination, false);
    }

    supervox::ui::drawLiquidFlowField(g, sceneState, &generatedMotionRuntime);

    {
        const auto goCentre = layout.goOrb.toFloat().getCentre();
        const auto coreCentre = goCentre.translated(full.getWidth() * (music ? 0.006f : 0.0f),
                                                   full.getHeight() * (music ? 0.030f : 0.040f));
        const auto audioPush = juce::jlimit(0.0f, 1.0f, audioEnv * 0.92f + peakEnv * 0.46f);
        const auto transientPush = juce::jlimit(0.0f, 1.0f, peakEnv * 0.98f + audioEnv * 0.22f);
        const auto coreBreath = 1.0f + active * 0.004f + goIdleBreath * 0.008f + audioPush * 0.014f + transientPush * 0.003f;
        const auto coreBase = juce::jmin(full.getWidth(), full.getHeight()) * (music ? 0.30f : 0.38f);
        const auto coreBounds = juce::Rectangle<float>(coreBase * coreBreath, coreBase * coreBreath).withCentre(coreCentre);
        const auto coreAlpha = juce::jlimit(0.0f, music ? 0.105f : 0.120f,
                                            (music ? 0.022f : 0.026f)
                                            + active * (music ? 0.007f : 0.009f)
                                            + goIdleBreath * (music ? 0.006f : 0.008f)
                                            + audioPush * (music ? 0.040f : 0.046f)
                                            + transientPush * (music ? 0.010f : 0.012f));
        juce::ColourGradient radial(accent.withAlpha(coreAlpha * 0.86f),
                                    coreCentre.x,
                                    coreCentre.y,
                                    juce::Colours::transparentBlack,
                                    coreBounds.getRight(),
                                    coreBounds.getBottom(),
                                    true);
        radial.addColour(0.34, accent2.withAlpha(coreAlpha * 0.40f));
        radial.addColour(0.66, accent.withAlpha(coreAlpha * 0.14f));
        radial.addColour(1.0, juce::Colours::transparentBlack);
        g.setGradientFill(radial);
        g.fillEllipse(coreBounds);

        juce::ColourGradient shade(juce::Colours::black.withAlpha(0.010f), full.getCentreX(), full.getY(),
                                   juce::Colours::black.withAlpha(0.040f), full.getCentreX(), full.getBottom(), false);
        shade.addColour(0.45, juce::Colours::transparentBlack);
        g.setGradientFill(shade);
        g.fillAll();
    }

    if (isAdvancedView)
    {
        juce::ColourGradient balance(ink().withAlpha(music ? 0.050f : 0.062f),
                                     full.getCentreX(),
                                     full.getY(),
                                     ink().withAlpha(music ? 0.080f : 0.072f),
                                     full.getCentreX(),
                                     full.getBottom(),
                                     false);
        balance.addColour(0.42, ink().withAlpha(music ? 0.030f : 0.040f));
        balance.addColour(0.72, ink().withAlpha(music ? 0.066f : 0.058f));
        g.setGradientFill(balance);
        g.fillAll();
    }

    if (! music)
    {
        g.setGradientFill(juce::ColourGradient(juce::Colours::transparentBlack,
                                               full.getCentreX(), full.getCentreY(),
                                               juce::Colours::black.withAlpha(0.024f),
                                               full.getCentreX(), full.getBottom(),
                                               false));
        g.fillAll();
    }

    g.setColour(juce::Colours::white.withAlpha(0.006f + active * 0.010f + audioEnv * 0.010f + peakEnv * 0.018f));
    const auto dotGap = music ? 42 : 38;
    for (int y = 12; y < canvas.getHeight(); y += music ? 26 : 24)
        for (int x = ((y / dotGap) & 1) * (dotGap / 2); x < canvas.getWidth(); x += dotGap)
            g.fillEllipse(static_cast<float>(x), static_cast<float>(y), 0.9f, 0.9f);
}

void SuperVoxAudioProcessorEditor::drawMeterFader(juce::Graphics& g,
                                                  juce::Slider& slider,
                                                  const juce::String& name,
                                                  float peakDb,
                                                  float displayedPeakDb,
                                                  bool outputMeter,
                                                  bool generatedChromeActive)
{
    if (generatedChromeActive)
        return;

    auto chrome = getChromeState();
    chrome.accent = outputMeter ? getModeAccent() : getModeAccent2();
    supervox::ui::MeterChromeState meterState;
    meterState.chrome = chrome;
    meterState.panelBounds = slider.getBounds().expanded(28, 22).toFloat();
    meterState.sliderBounds = slider.getBounds().toFloat();
    meterState.name = name;
    meterState.gainText = formatTrimDb(static_cast<float>(slider.getValue()));
    meterState.peakText = displayedPeakDb <= -59.5f ? juce::String("-inf dB") : juce::String(displayedPeakDb, 1) + " dB";
    meterState.peakNorm = dbToMeterNorm(peakDb);
    meterState.thumbNorm = trimDbToFaderNorm(static_cast<float>(slider.getValue()));
    meterState.trimDbToNorm = trimDbToFaderNorm;
    meterState.hot = peakDb > -0.2f;
    meterState.warning = peakDb > -3.0f;
    meterState.drawPanelBackground = ! generatedChromeActive;
    meterState.drawTrackBackground = ! generatedChromeActive;
    supervox::ui::drawMeterPanel(g, meterState);
}

void SuperVoxAudioProcessorEditor::drawCompGainReductionMeter(juce::Graphics& g, juce::Rectangle<int> bounds)
{
    if (bounds.isEmpty())
        return;

    const auto b = bounds.toFloat();
    const auto gr = juce::jlimit(0.0f, 24.0f, compGrDb);
    const auto norm = gr / 24.0f;
    g.setColour(ink().withAlpha(0.24f));
    g.fillRoundedRectangle(b, b.getHeight() * 0.5f);
    g.setColour(juce::Colours::white.withAlpha(0.18f));
    g.fillRoundedRectangle(b.reduced(1.0f), b.getHeight() * 0.5f);
    const auto fill = b.withWidth(b.getWidth() * norm);
    g.setGradientFill(juce::ColourGradient(getModeAccent().withAlpha(0.92f), fill.getX(), fill.getY(),
                                           sunsetGold().withAlpha(0.92f), fill.getRight(), fill.getBottom(), false));
    g.fillRoundedRectangle(fill.reduced(1.0f), fill.getHeight() * 0.5f);
    g.setColour(text().withAlpha(0.74f));
    g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    g.drawText("GR -" + juce::String(gr, 1) + " dB", bounds.reduced(5, 0), juce::Justification::centred);
}

void SuperVoxAudioProcessorEditor::drawTargetPill(juce::Graphics& g, juce::Rectangle<int> bounds, float alpha)
{
    const auto b = bounds.toFloat();
    g.setColour(ink().withAlpha(0.08f * alpha));
    g.fillRoundedRectangle(b.translated(0.0f, 4.0f), 18.0f);
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.12f * alpha), b.getX(), b.getY(),
                                           getModeAccent().withAlpha(0.08f * alpha), b.getRight(), b.getBottom(), false));
    g.fillRoundedRectangle(b, 18.0f);
    g.setColour(juce::Colours::white.withAlpha(0.32f * alpha));
    g.drawRoundedRectangle(b.reduced(0.5f), 18.0f, 1.0f);
    g.setColour(getModeAccent().withAlpha(0.34f * alpha));
    g.drawLine(b.getX() + 18.0f, b.getY() + 1.0f, b.getRight() - 18.0f, b.getY() + 1.0f, 1.4f);
}

supervox::ui::ChromeState SuperVoxAudioProcessorEditor::getChromeState() const
{
    supervox::ui::ChromeState state;
    state.goAmount = smoothedGo;
    state.audioEnv = audioEnv;
    state.peakEnv = peakEnv;
    state.phase = visualPhase;
    state.goIdleBreath = goIdleBreath;
    state.goHover = goHoverVisual;
    state.goPress = goPressVisual;
    state.warmMode = usesWarmModeVisuals();
    state.accent = getModeAccent();
    state.accent2 = getModeAccent2();
    state.ink = ink();
    state.text = text();
    return state;
}

void SuperVoxAudioProcessorEditor::drawAdvancedPanel(juce::Graphics& g,
                                                     juce::Rectangle<int> bounds)
{
    juce::ignoreUnused(bounds);
    const auto scale = juce::jlimit(0.78f, 1.32f, juce::jmin(getWidth() / 1220.0f, getHeight() / 700.0f));
    auto scaled = [scale] (float value) { return juce::roundToInt(value * scale); };
    const auto layout = getTargetLayout();
    auto panelBounds = layout.advancedPanel;
    drawGlassCard(g, panelBounds, {}, 0.80f + smoothedGo * 0.16f);
    const auto panelCore = panelBounds.reduced(scaled(14.0f)).toFloat();
    g.setGradientFill(juce::ColourGradient(ink().withAlpha(0.074f),
                                           panelCore.getX(),
                                           panelCore.getY(),
                                           getModeAccent().withAlpha(0.026f + peakEnv * 0.014f),
                                           panelCore.getRight(),
                                           panelCore.getBottom(),
                                           false));
    g.fillRoundedRectangle(panelCore, 26.0f);
    g.setColour(juce::Colours::white.withAlpha(0.050f));
    g.drawRoundedRectangle(panelCore.reduced(1.0f), 25.0f, 1.0f);

    g.setColour(text().withAlpha(0.90f));
    g.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    auto titleRow = layout.advancedTitleRow.reduced(scaled(120.0f), 0);
    g.drawText(getText("Advanced Panel", reinterpret_cast<const char*>(u8"高级面板")),
               titleRow.removeFromLeft(scaled(180.0f)), juce::Justification::centredLeft);

    std::array<Block, 5> topBlocks {};
    for (int slot = 0; slot < 5; ++slot)
    {
        const auto module = routeOrder[static_cast<std::size_t>(slot)];
        topBlocks[static_cast<std::size_t>(slot)] = { getRouteModuleTitle(module), getTopRouteSlotBounds(slot) };
    }

    std::array<Block, 4> bottomBlocks {{
        { getText("Parallel Sends", reinterpret_cast<const char*>(u8"平行发送")), layout.advancedColumns[0] },
        { getText("Space", reinterpret_cast<const char*>(u8"空间 Space")), layout.advancedColumns[1] },
        { getText("Wide / Comp / Tube", reinterpret_cast<const char*>(u8"宽度 / 压缩 / 电子管")), layout.advancedColumns[2] },
        { getText("Output", reinterpret_cast<const char*>(u8"输出 Output")), layout.advancedColumns[3] }
    }};

    for (int i = 0; i < static_cast<int>(topBlocks.size()); ++i)
    {
        const auto activeAlpha = highlightedDropSlot == i ? 1.22f : 1.0f;
        if (highlightedDropSlot == i)
        {
            g.setColour(getModeAccent().withAlpha(0.24f + peakEnv * 0.10f));
            g.fillRoundedRectangle(topBlocks[static_cast<std::size_t>(i)].bounds.toFloat().expanded(5.0f), 27.0f);
        }
        drawBlock(g, topBlocks[static_cast<std::size_t>(i)], activeAlpha);
    }
    for (const auto& block : bottomBlocks)
        drawBlock(g, block, 1.0f);

    auto drawSub = [this, &g] (juce::Rectangle<int> b, const juce::String& title, float alpha)
    {
        drawGlassCard(g, b, title, alpha);
    };
    auto drawSubRaisedTitle = [this, &g] (juce::Rectangle<int> b, const juce::String& title, float alpha)
    {
        drawGlassCard(g, b, {}, alpha);
        auto titleBounds = b.reduced(16, 5).removeFromTop(21);
        g.setFont(juce::FontOptions(13.1f, juce::Font::bold));
        g.setColour(ink().withAlpha(0.20f * alpha));
        g.drawText(title, titleBounds.translated(0, 1), juce::Justification::centredLeft);
        g.setColour(text().withAlpha(0.91f * alpha));
        g.drawText(title, titleBounds, juce::Justification::centredLeft);
        const auto lineY = static_cast<float>(titleBounds.getBottom() + 1);
        g.setColour(getModeAccent().withAlpha(0.040f * alpha));
        g.drawLine(static_cast<float>(titleBounds.getX()),
                   lineY,
                   static_cast<float>(titleBounds.getX() + juce::roundToInt(static_cast<float>(titleBounds.getWidth()) * 0.34f)),
                   lineY,
                   1.0f);
    };

    auto shapeCol = layout.advancedColumns[0].reduced(scaled(10.0f), scaled(8.0f));
    shapeCol.removeFromTop(scaled(34.0f));
    shapeCol.reduce(0, scaled(8.0f));
    auto spaceCol = layout.advancedColumns[1].reduced(scaled(10.0f), scaled(8.0f));
    spaceCol.removeFromTop(scaled(34.0f));
    spaceCol.reduce(0, scaled(8.0f));
    auto effectsCol = layout.advancedColumns[2].reduced(scaled(10.0f), scaled(8.0f));
    effectsCol.removeFromTop(scaled(34.0f));
    effectsCol.reduce(0, scaled(8.0f));
    auto outputCol = layout.advancedColumns[3].reduced(scaled(10.0f), scaled(8.0f));
    outputCol.removeFromTop(scaled(34.0f));
    outputCol.reduce(0, scaled(8.0f));
    const auto sectionGap = scaled(8.0f);

    drawSub(shapeCol, {}, 0.58f);

    drawSubRaisedTitle(removeSection(spaceCol, 0.52f, sectionGap), getText("Delay", reinterpret_cast<const char*>(u8"延迟")), 0.62f);
    drawSub(spaceCol, getText("Reverb", reinterpret_cast<const char*>(u8"混响")), 0.64f);

    drawSub(effectsCol, {}, 0.56f);

    drawSub(outputCol, "IN / OUT", 0.62f);

    const auto compSlot = getRouteSlotForModule(1);
    if (compSlot >= 0)
        drawCompGainReductionMeter(g, getTopRouteSlotBounds(compSlot).reduced(scaled(22.0f), scaled(126.0f)).removeFromBottom(scaled(18.0f)));
}

void SuperVoxAudioProcessorEditor::drawBlock(juce::Graphics& g, const Block& block, float alpha)
{
    drawGlassCard(g, block.bounds, block.title, alpha, true);
}

void SuperVoxAudioProcessorEditor::loadReferenceLayers()
{
    const auto startMs = juce::Time::getMillisecondCounterHiRes();
    bluePhase3SceneLayer = loadBinaryImage(BinaryData::scene_energy_blue_png, BinaryData::scene_energy_blue_pngSize);
    goldPhase3SceneLayer = loadBinaryImage(BinaryData::scene_energy_gold_png, BinaryData::scene_energy_gold_pngSize);
    blueUi2KnobCenterOverlay = loadBinaryImage(BinaryData::knob_center_blue_png, BinaryData::knob_center_blue_pngSize);
    goldUi2KnobCenterOverlay = loadBinaryImage(BinaryData::knob_center_gold_png, BinaryData::knob_center_gold_pngSize);
    blueUi2KnobRingOverlay = loadBinaryImage(BinaryData::knob_ring_highlight_blue_png, BinaryData::knob_ring_highlight_blue_pngSize);
    goldUi2KnobRingOverlay = loadBinaryImage(BinaryData::knob_ring_highlight_gold_png, BinaryData::knob_ring_highlight_gold_pngSize);
    ui2OutputKnobOverlay = loadBinaryImage(BinaryData::ui2_output_knob_highlight_png,
                                          BinaryData::ui2_output_knob_highlight_pngSize);
    bluePhase3ParticleLayer = {};
    goldPhase3ParticleLayer = {};
    bluePhase3OrbSparkleLayer = {};
    goldPhase3OrbSparkleLayer = {};
    bluePhase3Layer2GlassLayer = {};
    goldPhase3Layer2GlassLayer = {};
    goldUi2ModuleCardOverlay = {};
    blueUi2ModuleCardOverlay = {};
    ui2SpaceReadabilityOverlay = {};

    const auto elapsedMs = juce::Time::getMillisecondCounterHiRes() - startMs;
    if (elapsedMs > 40.0)
        juce::Logger::writeToLog("Super Vox Phase3 reference layer load ms: " + juce::String(elapsedMs, 1));
}

#if SHOW_BLUEPRINT_OVERLAY
void SuperVoxAudioProcessorEditor::loadBlueprintOverlays()
{
    const auto root = findBlueprintRoot();
    const std::array<const char*, static_cast<std::size_t>(BlueprintSlot::count)> names {{
        "ui1_streamer_blueprint.png",
        "ui1_music_blueprint.png",
        "ui2_streamer_blueprint.png",
        "ui2_music_blueprint.png"
    }};

    for (std::size_t i = 0; i < names.size(); ++i)
    {
        const auto file = root.getChildFile(names[i]);
        if (file.existsAsFile())
            blueprintImages[i] = juce::ImageFileFormat::loadFrom(file);
    }
}

SuperVoxAudioProcessorEditor::BlueprintSlot SuperVoxAudioProcessorEditor::getActiveBlueprintSlot() const
{
    if (isAdvancedView)
        return usesWarmModeVisuals() ? BlueprintSlot::ui2Music : BlueprintSlot::ui2Streamer;

    return usesWarmModeVisuals() ? BlueprintSlot::ui1Music : BlueprintSlot::ui1Streamer;
}

void SuperVoxAudioProcessorEditor::drawBlueprintOverlay(juce::Graphics& g)
{
    const auto& image = blueprintImages[static_cast<std::size_t>(getActiveBlueprintSlot())];
    if (! image.isValid())
        return;

    juce::Graphics::ScopedSaveState saved(g);
    g.setOpacity(blueprintOverlayAlpha);
    g.drawImage(image, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit, false);
}
#endif

void SuperVoxAudioProcessorEditor::drawGlassCard(juce::Graphics& g,
                                                 juce::Rectangle<int> bounds,
                                                 const juce::String& title,
                                                 float alpha,
                                                 bool drawUi2ModuleOverlay)
{
    supervox::ui::drawGlassPanel(g, getChromeState(), bounds.toFloat(), isAdvancedView ? alpha * 0.46f : alpha);

    if (isAdvancedView)
    {
        const auto b = bounds.toFloat();
        const auto inner = b.reduced(title.isNotEmpty() ? 9.0f : 14.0f, title.isNotEmpty() ? 8.0f : 12.0f);
        const auto radius = juce::jlimit(10.0f, 24.0f, inner.getHeight() * 0.12f);
        const auto localScrim = ink().interpolatedWith(getModeAccent(), usesWarmModeVisuals() ? 0.012f : 0.030f);
        g.setGradientFill(juce::ColourGradient(localScrim.withAlpha((usesWarmModeVisuals() ? 0.004f : 0.012f) * alpha),
                                               inner.getX(),
                                               inner.getY(),
                                               ink().withAlpha(0.004f * alpha),
                                               inner.getRight(),
                                               inner.getBottom(),
                                               false));
        g.fillRoundedRectangle(inner, radius);
        g.setColour(juce::Colours::white.withAlpha(0.038f * alpha));
        g.drawRoundedRectangle(inner.reduced(1.0f), radius, 0.52f);
    }

    juce::ignoreUnused(drawUi2ModuleOverlay);

    if (title.isNotEmpty())
    {
        auto titleBounds = bounds.reduced(16, 10).removeFromTop(23);
        const auto accent = getModeAccent();
        if (! isAdvancedView)
        {
            const auto titleShell = titleBounds.toFloat().expanded(6.0f, 2.5f);
            g.setColour(ink().withAlpha(0.110f * alpha));
            g.fillRoundedRectangle(titleShell.translated(0.0f, 1.2f), 8.5f);
            g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.040f * alpha),
                                                   titleShell.getX(),
                                                   titleShell.getY(),
                                                   accent.withAlpha(0.042f * alpha),
                                                   titleShell.getRight(),
                                                   titleShell.getBottom(),
                                                   false));
            g.fillRoundedRectangle(titleShell, 8.0f);
            g.setColour(juce::Colours::white.withAlpha(0.055f * alpha));
            g.drawRoundedRectangle(titleShell.reduced(0.5f), 8.0f, 0.65f);
            g.setColour(accent.withAlpha(0.058f * alpha));
            g.drawRoundedRectangle(titleShell.reduced(1.4f), 7.0f, 0.60f);
        }

        g.setFont(juce::FontOptions(13.1f, juce::Font::bold));
        g.setColour(ink().withAlpha(0.20f * alpha));
        g.drawText(title, titleBounds.translated(0, 1), juce::Justification::centredLeft);
        g.setColour(text().withAlpha(0.91f * alpha));
        g.drawText(title, titleBounds, juce::Justification::centredLeft);

        const auto lineY = static_cast<float>(titleBounds.getBottom() + 1);
        g.setGradientFill(juce::ColourGradient(accent.withAlpha((isAdvancedView ? 0.040f : 0.082f) * alpha),
                                               static_cast<float>(titleBounds.getX()),
                                               lineY,
                                               juce::Colours::transparentWhite,
                                               static_cast<float>(titleBounds.getRight()),
                                               lineY,
                                               false));
        g.drawLine(static_cast<float>(titleBounds.getX()), lineY,
                   static_cast<float>(titleBounds.getX() + juce::roundToInt(static_cast<float>(titleBounds.getWidth()) * 0.34f)),
                   lineY,
                   1.0f);
    }
}

void SuperVoxAudioProcessorEditor::drawUi2ModuleCardOverlay(juce::Graphics& g,
                                                            juce::Rectangle<int> bounds,
                                                            float alpha)
{
    const auto& overlay = usesWarmModeVisuals() ? goldUi2ModuleCardOverlay : blueUi2ModuleCardOverlay;
    if (! overlay.isValid())
        return;

    juce::Graphics::ScopedSaveState saved(g);
    juce::Path clip;
    const auto b = bounds.toFloat();
    const auto corner = juce::jlimit(12.0f, usesWarmModeVisuals() ? 31.0f : 28.0f,
                                    b.getHeight() * (usesWarmModeVisuals() ? 0.215f : 0.20f));
    clip.addRoundedRectangle(b.reduced(2.0f), corner);
    g.reduceClipRegion(clip);
    const auto sourceSliceX = juce::roundToInt(static_cast<float>(overlay.getWidth()) * 0.145f);
    const auto sourceSliceY = juce::roundToInt(static_cast<float>(overlay.getHeight()) * 0.245f);
    drawNineSliceAlphaOverlay(g, overlay, b.reduced(1.0f), 0.38f * alpha, sourceSliceX, sourceSliceY);
}

SuperVoxAudioProcessorEditor::TargetLayout SuperVoxAudioProcessorEditor::getTargetLayout() const
{
    TargetLayout layout;
    auto canvas = getLocalBounds().withY(-topStripCropHeight)
                                  .withHeight(getHeight() + topStripCropHeight);

    layout.canvas = canvas;
    layout.mainPanel = scaleRect(canvas, 0.010f, 0.030f, 0.980f, 0.945f);
    layout.topBar = scaleRect(canvas, 0.040f, 0.060f, 0.920f, 0.070f);
    layout.titleBlock = scaleRect(canvas, 0.372f, 0.062f, 0.256f, 0.112f);
    layout.modeRow = scaleRect(canvas, 0.092f, 0.212f, 0.816f, 0.108f);
    layout.goOrb = scaleRect(canvas, 0.374f, 0.313f, 0.252f, 0.435f);
    layout.goValue = scaleRect(canvas, 0.434f, 0.610f, 0.132f, 0.066f);
    layout.spaceCard = scaleRect(canvas, 0.040f, 0.465f, 0.250f, 0.150f);
    layout.spaceSlider = layout.spaceCard.reduced(juce::roundToInt(canvas.getWidth() * 0.025f),
                                                   juce::roundToInt(canvas.getHeight() * 0.040f));
    layout.layer2Card = scaleRect(canvas, 0.710f, 0.465f, 0.250f, 0.150f);
    layout.layer2Button = layout.layer2Card.reduced(juce::roundToInt(canvas.getWidth() * 0.018f),
                                                     juce::roundToInt(canvas.getHeight() * 0.018f));
    layout.inputCard = scaleRect(canvas, 0.026f, 0.716f, 0.372f, 0.150f);
    layout.inputSlider = layout.inputCard.reduced(juce::roundToInt(canvas.getWidth() * 0.027f),
                                                   juce::roundToInt(canvas.getHeight() * 0.041f));
    layout.inputLabel = layout.inputCard.reduced(juce::roundToInt(canvas.getWidth() * 0.024f),
                                                  juce::roundToInt(canvas.getHeight() * 0.006f)).removeFromBottom(juce::roundToInt(canvas.getHeight() * 0.026f));
    layout.outputCard = scaleRect(canvas, 0.602f, 0.716f, 0.372f, 0.150f);
    layout.outputSlider = layout.outputCard.reduced(juce::roundToInt(canvas.getWidth() * 0.027f),
                                                     juce::roundToInt(canvas.getHeight() * 0.041f));
    layout.outputLabel = layout.outputCard.reduced(juce::roundToInt(canvas.getWidth() * 0.024f),
                                                    juce::roundToInt(canvas.getHeight() * 0.006f)).removeFromBottom(juce::roundToInt(canvas.getHeight() * 0.026f));
    layout.globalMuteButton = scaleRect(canvas, 0.438f, 0.780f, 0.124f, 0.052f);

    const supervox::ui::SuperVoxUILayoutAdapter generatedLayout(getLocalBounds());
    if (generatedLayout.isValid())
    {
        using BoundsKind = supervox::ui::SuperVoxUILayoutAdapter::BoundsKind;
        const auto component = [&generatedLayout] (std::string_view id, BoundsKind kind)
        {
            return generatedLayout.getComponentBounds(id, kind).value_or(juce::Rectangle<int>());
        };
        const auto region = [&generatedLayout] (std::string_view id)
        {
            return generatedLayout.getRegionBounds(id).value_or(juce::Rectangle<int>());
        };

        layout.canvas = generatedLayout.getContentBounds();
        canvas = layout.canvas;
        layout.mainPanel = region("pluginWindow");
        layout.topBar = region("headerRegion");
        layout.titleBlock = component("superVoxLogo", BoundsKind::bounds)
                                .getUnion(component("superAudioLogo", BoundsKind::bounds))
                                .getUnion(component("logoSubtitle", BoundsKind::bounds));
        layout.modeRow = region("mainControlStrip");
        layout.goOrb = component("goOrb", BoundsKind::visual);
        layout.goValue = component("goValue", BoundsKind::text);
        layout.spaceCard = region("spaceModule");
        layout.spaceSlider = component("spaceKnob", BoundsKind::interaction);
        layout.layer2Card = region("advancedModule");
        layout.layer2Button = component("advancedDropdown", BoundsKind::interaction);
        layout.inputCard = region("inputModule");
        layout.inputSlider = component("inputMeterTrack", BoundsKind::interaction);
        if (const auto inputValue = generatedLayout.getComponentBounds("inputValue", BoundsKind::text))
            layout.inputLabel = *inputValue;
        layout.outputCard = region("outputModule");
        layout.outputSlider = component("outputMeterTrack", BoundsKind::interaction);
        if (const auto outputValue = generatedLayout.getComponentBounds("outputValue", BoundsKind::text))
            layout.outputLabel = *outputValue;
        layout.globalMuteButton = component("muteSwitchTrack", BoundsKind::interaction);
    }

    layout.advancedPanel = scaleRect(canvas, 0.010f, 0.030f, 0.980f, 0.925f);
    layout.advancedTitleRow = scaleRect(canvas, 0.036f, 0.052f, 0.928f, 0.058f);
    layout.advancedTabs = {};

    const auto routeY = canvas.getY() + juce::roundToInt(canvas.getHeight() * 0.130f);
    const auto routeH = juce::roundToInt(canvas.getHeight() * 0.292f);
    const auto routeX = canvas.getX() + juce::roundToInt(canvas.getWidth() * 0.022f);
    const auto routeW = juce::roundToInt(canvas.getWidth() * 0.956f);
    const auto routeGap = juce::roundToInt(canvas.getWidth() * 0.007f);
    const std::array<float, 5> routeFractions {{ 0.20f, 0.20f, 0.20f, 0.20f, 0.20f }};
    auto cursor = routeX;
    for (int i = 0; i < 5; ++i)
    {
        const auto right = routeX + routeW;
        auto w = (i == 4)
            ? right - cursor
            : juce::roundToInt(static_cast<float>(routeW - routeGap * 4) * routeFractions[static_cast<std::size_t>(i)]);
        w = juce::jmax(80, w);
        layout.routeCards[static_cast<std::size_t>(i)] = { cursor, routeY, w, routeH };
        cursor += w + routeGap;
    }

    const auto colY = canvas.getY() + juce::roundToInt(canvas.getHeight() * 0.424f);
    const auto colH = juce::roundToInt(canvas.getHeight() * 0.492f);
    const auto colX = canvas.getX() + juce::roundToInt(canvas.getWidth() * 0.022f);
    const auto colGap = juce::roundToInt(canvas.getWidth() * 0.008f);
    const auto totalColW = juce::roundToInt(canvas.getWidth() * 0.956f) - colGap * 3;
    const std::array<float, 4> colFractions {{ 0.185f, 0.405f, 0.240f, 0.170f }};
    auto colCursor = colX;
    for (int i = 0; i < 4; ++i)
    {
        const auto right = colX + totalColW + colGap * 3;
        auto w = (i == 3)
            ? right - colCursor
            : juce::roundToInt(static_cast<float>(totalColW) * colFractions[static_cast<std::size_t>(i)]);
        w = juce::jmax(120, w);
        layout.advancedColumns[static_cast<std::size_t>(i)] = { colCursor, colY, w, colH };
        colCursor += w + colGap;
    }

    return layout;
}

float SuperVoxAudioProcessorEditor::getGoNormalised() const
{
    if (auto* value = voxProcessor.getApvts().getRawParameterValue(supervox::params::GO_AMOUNT))
        return juce::jlimit(0.0f, 1.0f, value->load(std::memory_order_relaxed));

    return 0.65f;
}

bool SuperVoxAudioProcessorEditor::usesWarmModeVisuals() const
{
    if (auto* value = voxProcessor.getApvts().getRawParameterValue(supervox::params::MODE_SELECT))
        return value->load(std::memory_order_relaxed) >= 0.5f;

    return false;
}

juce::Colour SuperVoxAudioProcessorEditor::getModeAccent() const
{
    return usesWarmModeVisuals() ? musicGold() : sunsetCyan();
}

juce::Colour SuperVoxAudioProcessorEditor::getModeAccent2() const
{
    return usesWarmModeVisuals() ? warmRose() : cyberBlue();
}

bool SuperVoxAudioProcessorEditor::isChinese() const
{
    if (auto* value = voxProcessor.getApvts().getRawParameterValue(supervox::params::LANGUAGE_CN))
        return value->load(std::memory_order_relaxed) >= 0.5f;

    return false;
}

juce::String SuperVoxAudioProcessorEditor::getText(const char* enText, const char* cnText) const
{
    return isChinese() ? juce::String(juce::CharPointer_UTF8(cnText)) : juce::String(enText);
}

juce::String SuperVoxAudioProcessorEditor::getPresetDisplayText(const supervox::core::SuperVoxPreset& preset) const
{
    return isChinese()
        ? juce::String(juce::CharPointer_UTF8(preset.displayNameCn))
        : juce::String(preset.displayNameEn);
}

juce::String SuperVoxAudioProcessorEditor::getRouteModuleTitle(int moduleId) const
{
    switch (moduleId)
    {
        case 0: return getText("EQ", reinterpret_cast<const char*>(u8"均衡"));
        case 1: return getText("Opto Leveler", reinterpret_cast<const char*>(u8"光学压缩"));
        case 2: return getText("Air", reinterpret_cast<const char*>(u8"空气"));
        case 3: return getText("Smart EQ", reinterpret_cast<const char*>(u8"智能修正"));
        case 4: return getText("Tape", reinterpret_cast<const char*>(u8"磁带染色"));
        default: break;
    }

    return {};
}

juce::Rectangle<int> SuperVoxAudioProcessorEditor::getTopRouteSlotBounds(int slotIndex) const
{
    const auto slot = juce::jlimit(0, 4, slotIndex);
    return getTargetLayout().routeCards[static_cast<std::size_t>(slot)];
}

int SuperVoxAudioProcessorEditor::getRouteSlotForModule(int moduleId) const
{
    for (std::size_t i = 0; i < routeOrder.size(); ++i)
        if (routeOrder[i] == moduleId)
            return static_cast<int>(i);

    return -1;
}

int SuperVoxAudioProcessorEditor::getRouteDropSlot(juce::Point<int> editorPosition) const
{
    for (int slot = 0; slot < 5; ++slot)
        if (getTopRouteSlotBounds(slot).expanded(5).contains(editorPosition))
            return slot;

    return -1;
}

void SuperVoxAudioProcessorEditor::handleRouteDrop(int sourceModuleId, int targetSlot)
{
    const auto sourceSlot = getRouteSlotForModule(sourceModuleId);
    if (sourceSlot < 0 || targetSlot < 0 || sourceSlot == targetSlot)
        return;

    const auto moved = routeOrder[static_cast<std::size_t>(sourceSlot)];
    if (sourceSlot < targetSlot)
    {
        for (int i = sourceSlot; i < targetSlot; ++i)
            routeOrder[static_cast<std::size_t>(i)] = routeOrder[static_cast<std::size_t>(i + 1)];
    }
    else
    {
        for (int i = sourceSlot; i > targetSlot; --i)
            routeOrder[static_cast<std::size_t>(i)] = routeOrder[static_cast<std::size_t>(i - 1)];
    }
    routeOrder[static_cast<std::size_t>(targetSlot)] = moved;

    syncRoutingParameterFromModuleOrder();
    resized();
}

void SuperVoxAudioProcessorEditor::syncRoutingParameterFromModuleOrder()
{
    std::array<const char*, 5> routeIds {{
        supervox::params::ROUTE_MODULE_0,
        supervox::params::ROUTE_MODULE_1,
        supervox::params::ROUTE_MODULE_2,
        supervox::params::ROUTE_MODULE_3,
        supervox::params::ROUTE_MODULE_4
    }};

    for (std::size_t i = 0; i < routeOrder.size(); ++i)
        setPlainParameter(voxProcessor.getApvts(), routeIds[i], static_cast<float>(routeOrder[i]));

    const auto eqSlot = getRouteSlotForModule(0);
    const auto compSlot = getRouteSlotForModule(1);
    setPlainParameter(voxProcessor.getApvts(),
                      supervox::params::ROUTING_ORDER,
                      (compSlot >= 0 && eqSlot >= 0 && compSlot < eqSlot) ? 1.0f : 0.0f);
}

void SuperVoxAudioProcessorEditor::refreshRouteOrderFromParameters()
{
    std::array<const char*, 5> routeIds {{
        supervox::params::ROUTE_MODULE_0,
        supervox::params::ROUTE_MODULE_1,
        supervox::params::ROUTE_MODULE_2,
        supervox::params::ROUTE_MODULE_3,
        supervox::params::ROUTE_MODULE_4
    }};

    std::array<int, 5> candidate {{ 0, 1, 2, 3, 4 }};
    std::array<bool, 5> used {};
    for (std::size_t i = 0; i < candidate.size(); ++i)
    {
        auto value = static_cast<int>(i);
        if (auto* parameter = dynamic_cast<juce::AudioParameterInt*>(voxProcessor.getApvts().getParameter(routeIds[i])))
            value = parameter->get();

        value = juce::jlimit(0, 4, value);
        if (! used[static_cast<std::size_t>(value)])
        {
            candidate[i] = value;
            used[static_cast<std::size_t>(value)] = true;
        }
        else
        {
            for (int fallback = 0; fallback < 5; ++fallback)
            {
                if (! used[static_cast<std::size_t>(fallback)])
                {
                    candidate[i] = fallback;
                    used[static_cast<std::size_t>(fallback)] = true;
                    break;
                }
            }
        }
    }

    routeOrder = candidate;
}

void SuperVoxAudioProcessorEditor::updateViewVisibility()
{
    for (auto* c : mainViewComponents)
        c->setVisible(! isAdvancedView);
    for (auto* c : layer2Components)
        c->setVisible(isAdvancedView);
}

void SuperVoxAudioProcessorEditor::setTubeCrushMode(bool crushMode)
{
    tubeMod1Button.setToggleState(! crushMode, juce::dontSendNotification);
    tubeMod2Button.setToggleState(crushMode, juce::dontSendNotification);

    setBoolParameter(voxProcessor.getApvts(), supervox::params::TUBE_MOD2, crushMode);
    setBoolParameter(voxProcessor.getApvts(), supervox::params::TUBE_MOD1, ! crushMode);
    repaint();
}
