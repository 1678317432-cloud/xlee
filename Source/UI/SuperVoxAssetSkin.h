#pragma once

#include <juce_graphics/juce_graphics.h>

#include <cstddef>
#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace supervox::ui
{
class SuperVoxAssetSkin final
{
public:
    struct Request
    {
        std::string_view assetId;
        std::string_view theme;
        std::string_view state;
        float preferredScale = 1.0f;
    };

    struct SpriteSpec
    {
        std::string_view assetId;
        std::string_view componentId;
        std::string_view theme;
        int scale = 1;
        int frameCount = 0;
        int columns = 0;
        int rows = 0;
        int pageCount = 0;
        int pageColumns = 0;
        int pageRows = 0;
        int frameWidth = 0;
        int frameHeight = 0;
        int atlasWidth = 0;
        int atlasHeight = 0;
    };

    struct SpriteFrameSource
    {
        int pageIndex = -1;
        juce::Rectangle<int> bounds;

        [[nodiscard]] bool isValid() const noexcept
        {
            return pageIndex >= 0 && !bounds.isEmpty();
        }
    };

    struct MotionPlaneSpec
    {
        std::string_view planeId;
        std::string_view contentType;
        int sourcePlaneIndex = 0;
        bool enabled = false;
        bool independentlyControllable = true;
        bool audioReactive = false;
        float baseOpacity = 0.0f;
        float minOpacity = 0.0f;
        float maxOpacity = 1.0f;
    };

    struct MotionBundleSpec
    {
        std::string_view bundleId;
        int scale = 1;
        int totalFrameCount = 0;
        int pageCount = 0;
        int frameWidth = 0;
        int frameHeight = 0;
        int planeCount = 0;
        bool sharedPhase = true;
        std::array<MotionPlaneSpec, 2> planes {};
    };

    struct MotionBundlePageSpec
    {
        std::string_view resourceFileName;
        int pageIndex = -1;
        int firstGlobalFrame = 0;
        int frameCountInPage = 0;
        int columns = 0;
        int rows = 0;
        int atlasWidth = 0;
        int atlasHeight = 0;
        int frameWidth = 0;
        int frameHeight = 0;
        int planeCount = 0;
        int themeCount = 0;
        int tilesPerFrame = 0;
        std::size_t decodedMemoryBytes = 0;
    };

    SuperVoxAssetSkin() = default;
    ~SuperVoxAssetSkin() = default;

    SuperVoxAssetSkin(const SuperVoxAssetSkin&) = delete;
    SuperVoxAssetSkin& operator=(const SuperVoxAssetSkin&) = delete;

    [[nodiscard]] juce::Image getImage(std::string_view assetId,
                                       std::string_view theme,
                                       std::string_view state,
                                       float preferredScale = 1.0f) noexcept;

    [[nodiscard]] bool hasAsset(std::string_view assetId,
                                std::string_view theme,
                                std::string_view state,
                                float preferredScale = 1.0f) const noexcept;

    [[nodiscard]] juce::Image getComponentImage(std::string_view componentId,
                                                std::string_view theme,
                                                std::string_view state,
                                                float preferredScale = 1.0f) noexcept;

    [[nodiscard]] bool hasComponentAsset(std::string_view componentId,
                                         std::string_view theme,
                                         std::string_view state,
                                         float preferredScale = 1.0f) const noexcept;

    [[nodiscard]] bool validateRequiredAssets(std::span<const Request> requests) noexcept;

    [[nodiscard]] juce::Image getSpriteAtlas(std::string_view assetId,
                                             std::string_view theme,
                                             float preferredScale = 1.0f,
                                             int pageIndex = 0) noexcept;

    [[nodiscard]] std::optional<SpriteSpec> getSpriteSpec(std::string_view assetId,
                                                          std::string_view theme,
                                                          float preferredScale = 1.0f) const noexcept;

    [[nodiscard]] bool hasSprite(std::string_view assetId,
                                 std::string_view theme,
                                 float preferredScale = 1.0f) const noexcept;

    [[nodiscard]] static SpriteFrameSource getFrameSourceBounds(const SpriteSpec& spec,
                                                                 int frameIndex) noexcept;

    [[nodiscard]] std::optional<MotionBundleSpec> getMotionBundleSpec(
        std::string_view bundleId,
        float preferredScale = 1.0f) const noexcept;

    [[nodiscard]] std::optional<MotionBundlePageSpec> getMotionBundlePageSpec(
        const MotionBundleSpec& spec,
        int pageIndex) const noexcept;

    [[nodiscard]] juce::Image decodeMotionBundlePage(const MotionBundleSpec& spec,
                                                      int pageIndex) noexcept;

    void clearCache() noexcept;
    [[nodiscard]] std::size_t getCachedAssetCount() const noexcept;

private:
    std::unordered_map<std::string, juce::Image> decodedImages;
    std::unordered_set<std::string> failedImages;
};
}
