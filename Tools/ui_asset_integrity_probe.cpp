#include "UI/SuperVoxAssetSkin.h"
#include "UI/SuperVoxMotionCompositor.h"
#include "UI/SuperVoxUILayoutAdapter.h"

#include <array>
#include <iostream>
#include <string_view>

namespace
{
struct StaticRequest
{
    std::string_view assetId;
    std::string_view theme;
    std::string_view state;
};

bool imagesEqual(const juce::Image& a, const juce::Image& b)
{
    if (! a.isValid() || ! b.isValid() || a.getBounds() != b.getBounds())
        return false;

    juce::Image::BitmapData aData(a, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData bData(b, juce::Image::BitmapData::readOnly);
    for (auto y = 0; y < a.getHeight(); ++y)
        for (auto x = 0; x < a.getWidth(); ++x)
            if (aData.getPixelColour(x, y) != bData.getPixelColour(x, y))
                return false;

    return true;
}
}

int main()
{
    supervox::ui::SuperVoxAssetSkin skin;
    bool pass = true;
    const supervox::ui::SuperVoxUILayoutAdapter layout({ 0, 0, 1180, 664 });
    const auto layoutValid = layout.isValid();
    pass = pass && layoutValid;
    std::cout << "layout\t1180x664\t" << layoutValid << "\t"
              << layout.getContentBounds().toString() << "\n";

    constexpr std::array staticRequests {
        StaticRequest { "ui_background_blue_base_2x", "blue", "base" },
        StaticRequest { "main_control_strip_blue_base_2x", "blue", "base" },
        StaticRequest { "mode_card_blue_base_2x", "blue", "base" },
        StaticRequest { "footer_blue_base_2x", "blue", "base" },
        StaticRequest { "power_blue_idle_2x", "blue", "idle" },
        StaticRequest { "undo_blue_idle_2x", "blue", "idle" },
        StaticRequest { "redo_blue_idle_2x", "blue", "idle" },
        StaticRequest { "ui_background_gold_base_2x", "gold", "base" },
        StaticRequest { "main_control_strip_gold_base_2x", "gold", "base" },
        StaticRequest { "mode_card_gold_base_2x", "gold", "base" },
        StaticRequest { "footer_gold_base_2x", "gold", "base" },
        StaticRequest { "power_gold_idle_2x", "gold", "idle" },
        StaticRequest { "undo_gold_idle_2x", "gold", "idle" },
        StaticRequest { "redo_gold_idle_2x", "gold", "idle" },
        StaticRequest { "input_meter_shared_base_2x", "shared", "base" },
        StaticRequest { "output_meter_shared_base_2x", "shared", "base" },
    };

    for (const auto scale : { 1.0f, 2.0f })
    {
        for (const auto& request : staticRequests)
        {
            const auto image = skin.getImage(request.assetId, request.theme, request.state, scale);
            const auto valid = image.isValid();
            pass = pass && valid;
            std::cout << "static\t" << request.assetId << "\t" << scale << "\t"
                      << valid << "\t" << image.getWidth() << "x" << image.getHeight() << "\n";
        }
    }

    for (const auto& [assetId, theme] : {
             std::pair<std::string_view, std::string_view> { "go_orb_blue_frames60_10x6_2x", "blueToGold" },
             std::pair<std::string_view, std::string_view> { "space_knob_shared_frames64_8x8_2x", "blue" },
             std::pair<std::string_view, std::string_view> { "space_knob_gold_frames64_8x8_2x", "gold" } })
    {
        const auto spec = skin.getSpriteSpec(assetId, theme, 1.0f);
        const auto atlas = skin.getSpriteAtlas(assetId, theme, 1.0f);
        const auto valid = spec.has_value() && atlas.isValid();
        pass = pass && valid;
        std::cout << "sprite\t" << assetId << "\t" << valid << "\t"
                  << atlas.getWidth() << "x" << atlas.getHeight() << "\n";
    }

    const auto sceneComplete =
        skin.getImage("ui_background_blue_base_2x", "blue", "base", 1.0f).isValid()
        && skin.getImage("main_control_strip_blue_base_2x", "blue", "base", 1.0f).isValid()
        && skin.getImage("mode_card_blue_base_2x", "blue", "base", 1.0f).isValid()
        && skin.getImage("footer_blue_base_2x", "blue", "base", 1.0f).isValid();
    pass = pass && sceneComplete;
    std::cout << "scene\tblue\t" << sceneComplete << "\n";

    for (const auto bundleId : { "bundleFar", "bundleMid", "bundleNear" })
    {
        const auto spec = skin.getMotionBundleSpec(bundleId, 1.0f);
        const auto page = spec.has_value() ? skin.decodeMotionBundlePage(*spec, 0) : juce::Image {};
        const auto valid = spec.has_value() && page.isValid();
        pass = pass && valid;
        std::cout << "motion\t" << bundleId << "\t" << valid << "\t"
                  << page.getWidth() << "x" << page.getHeight() << "\n";
    }

    const auto motionState = [] (bool warm)
    {
        return supervox::ui::MotionCompositorState {
            { 0.0f, 0.0f, 1920.0f, 1080.0f },
            0.25f,
            0.5f,
            0.0f,
            0.0f,
            warm,
            warm ? juce::Colour::fromRGB(255, 169, 52) : juce::Colour::fromRGB(29, 143, 255),
            warm ? juce::Colour::fromRGB(255, 199, 99) : juce::Colour::fromRGB(63, 187, 255)
        };
    };

    supervox::ui::PagedMotionRuntime switchedRuntime;
    switchedRuntime.prepare(skin, motionState(true), 1.0f);
    switchedRuntime.prepare(skin, motionState(false), 1.0f);

    supervox::ui::PagedMotionRuntime cleanRuntime;
    cleanRuntime.prepare(skin, motionState(false), 1.0f);

    const auto themeSwitchClean =
        imagesEqual(switchedRuntime.bundleFar.frameImage(), cleanRuntime.bundleFar.frameImage())
        && imagesEqual(switchedRuntime.bundleMid.frameImage(), cleanRuntime.bundleMid.frameImage())
        && imagesEqual(switchedRuntime.bundleNear.frameImage(), cleanRuntime.bundleNear.frameImage());
    pass = pass && themeSwitchClean;
    std::cout << "motion_theme_switch_clean\t" << themeSwitchClean << "\n";

    std::cout << "UI_ASSET_INTEGRITY=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
