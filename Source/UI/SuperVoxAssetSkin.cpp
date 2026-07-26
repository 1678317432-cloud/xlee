#include "SuperVoxAssetSkin.h"

#include "Generated/GeneratedStaticAssetCatalog.h"
#include "Generated/GeneratedSpriteCatalog.h"
#include "Generated/GeneratedMotionCatalog.h"
#include "BinaryData.h"

#include <algorithm>
#include <array>

namespace supervox::ui
{
namespace
{
using ::supervox::generated::StaticAssetEntry;
using ::supervox::generated::SpriteAssetEntry;
using ::supervox::generated::SpritePageEntry;
using ::supervox::ui::generated::MotionBundleEntry;
using ::supervox::ui::generated::MotionBundlePageEntry;

[[nodiscard]] int chooseScale(float preferredScale) noexcept
{
    return preferredScale >= 1.5f ? 2 : 1;
}

[[nodiscard]] bool matches(const StaticAssetEntry& entry,
                           std::string_view assetId,
                           std::string_view theme,
                           std::string_view state,
                           int scale) noexcept
{
    return entry.scale == scale
        && std::string_view(entry.assetId) == assetId
        && std::string_view(entry.theme) == theme
        && std::string_view(entry.state) == state;
}

[[nodiscard]] const StaticAssetEntry* findEntry(std::string_view assetId,
                                                std::string_view theme,
                                                std::string_view state,
                                                float preferredScale) noexcept
{
    const auto preferred = chooseScale(preferredScale);
    const std::array scales { preferred, preferred == 2 ? 1 : 2 };

    for (const auto scale : scales)
        for (const auto& entry : ::supervox::generated::staticAssetCatalog)
            if (matches(entry, assetId, theme, state, scale))
                return &entry;

    return nullptr;
}

[[nodiscard]] const StaticAssetEntry* findComponentEntry(std::string_view componentId,
                                                         std::string_view theme,
                                                         std::string_view state,
                                                         float preferredScale) noexcept
{
    const auto preferred = chooseScale(preferredScale);
    const std::array scales { preferred, preferred == 2 ? 1 : 2 };

    for (const auto scale : scales)
        for (const auto& entry : ::supervox::generated::staticAssetCatalog)
            if (entry.scale == scale
                && std::string_view(entry.componentId) == componentId
                && std::string_view(entry.theme) == theme
                && std::string_view(entry.state) == state)
                return &entry;

    return nullptr;
}

[[nodiscard]] std::string makeBinaryDataSymbol(std::string_view filename)
{
    std::string symbol;
    symbol.reserve(filename.size());

    for (const auto character : filename)
    {
        const auto isAsciiLetter = (character >= 'a' && character <= 'z')
                                || (character >= 'A' && character <= 'Z');
        const auto isDigit = character >= '0' && character <= '9';

        if (isAsciiLetter || isDigit || character == '_')
            symbol.push_back(character);
        else if (character != '@')
            symbol.push_back('_');
    }

    return symbol;
}

struct BinaryResource
{
    const char* data = nullptr;
    int size = 0;
};

[[nodiscard]] BinaryResource getBinaryResource(std::string_view resourceFileName)
{
    auto size = 0;
    const auto symbol = makeBinaryDataSymbol(resourceFileName);
    const auto* data = BinaryData::getNamedResource(symbol.c_str(), size);
    return { data, size };
}

[[nodiscard]] juce::Image loadResource(std::string_view resourceFileName,
                                       int expectedWidth,
                                       int expectedHeight,
                                       std::unordered_map<std::string, juce::Image>& decodedImages,
                                       std::unordered_set<std::string>& failedImages) noexcept
{
    try
    {
        const std::string cacheKey(resourceFileName);
        if (const auto cached = decodedImages.find(cacheKey); cached != decodedImages.end())
            return cached->second;
        if (failedImages.contains(cacheKey))
            return {};

        const auto resource = getBinaryResource(resourceFileName);
        if (resource.data == nullptr || resource.size <= 0)
        {
            failedImages.insert(cacheKey);
            return {};
        }

        auto image = juce::ImageFileFormat::loadFrom(resource.data,
                                                      static_cast<std::size_t>(resource.size));
        if (!image.isValid()
            || image.getWidth() != expectedWidth
            || image.getHeight() != expectedHeight)
        {
            failedImages.insert(cacheKey);
            return {};
        }

        decodedImages.emplace(cacheKey, image);
        return image;
    }
    catch (...)
    {
        return {};
    }
}

[[nodiscard]] juce::Image decodeResourceUncached(std::string_view resourceFileName,
                                                  int expectedWidth,
                                                  int expectedHeight) noexcept
{
    try
    {
        const auto resource = getBinaryResource(resourceFileName);
        if (resource.data == nullptr || resource.size <= 0)
            return {};

        auto image = juce::ImageFileFormat::loadFrom(resource.data,
                                                      static_cast<std::size_t>(resource.size));
        return image.isValid() && image.getWidth() == expectedWidth && image.getHeight() == expectedHeight
             ? image : juce::Image {};
    }
    catch (...)
    {
        return {};
    }
}

[[nodiscard]] juce::Image loadEntry(const StaticAssetEntry* entry,
                                    std::unordered_map<std::string, juce::Image>& decodedImages,
                                    std::unordered_set<std::string>& failedImages) noexcept
{
    try
    {
        if (entry == nullptr)
            return {};

        return loadResource(entry->resourceFileName,
                            entry->expectedWidth,
                            entry->expectedHeight,
                            decodedImages,
                            failedImages);
    }
    catch (...)
    {
        return {};
    }
}

[[nodiscard]] const SpriteAssetEntry* findSpriteEntry(std::string_view assetId,
                                                       std::string_view theme) noexcept
{
    for (const auto& entry : ::supervox::generated::spriteAssets)
        if (std::string_view(entry.assetId) == assetId
            && std::string_view(entry.theme) == theme)
            return &entry;

    return nullptr;
}

[[nodiscard]] const SpritePageEntry* getSpritePages(const SpriteAssetEntry& entry,
                                                     int scale) noexcept
{
    return scale == 2 ? entry.pages2x : entry.pages1x;
}

[[nodiscard]] bool spriteScaleAvailable(const SpriteAssetEntry& entry, int scale) noexcept
{
    const auto* pages = getSpritePages(entry, scale);
    if (pages == nullptr || entry.pageCount <= 0)
        return false;

    for (auto pageIndex = 0; pageIndex < entry.pageCount; ++pageIndex)
    {
        const auto resource = getBinaryResource(pages[pageIndex].resourceFileName);
        if (resource.data == nullptr || resource.size <= 0)
            return false;
    }

    return true;
}

[[nodiscard]] int chooseSpriteScale(const SpriteAssetEntry& entry,
                                    float preferredScale) noexcept
{
    const auto preferred = chooseScale(preferredScale);
    if (spriteScaleAvailable(entry, preferred))
        return preferred;

    const auto fallback = preferred == 2 ? 1 : 2;
    return spriteScaleAvailable(entry, fallback) ? fallback : 0;
}

[[nodiscard]] SuperVoxAssetSkin::SpriteSpec makeSpriteSpec(const SpriteAssetEntry& entry,
                                                            int scale) noexcept
{
    return {
        entry.assetId,
        entry.componentId,
        entry.theme,
        scale,
        entry.frameCount,
        entry.columns,
        entry.rows,
        entry.pageCount,
        entry.pageColumns,
        entry.pageRows,
        scale == 2 ? entry.frameWidth2x : entry.frameWidth1x,
        scale == 2 ? entry.frameHeight2x : entry.frameHeight1x,
        scale == 2 ? entry.atlasWidth2x : entry.atlasWidth1x,
        scale == 2 ? entry.atlasHeight2x : entry.atlasHeight1x,
    };
}

[[nodiscard]] const MotionBundleEntry* findMotionBundleEntry(std::string_view bundleId) noexcept
{
    for (const auto& entry : ::supervox::ui::generated::motionBundles)
        if (entry.bundleId == bundleId)
            return &entry;
    return nullptr;
}

[[nodiscard]] const MotionBundlePageEntry* getMotionBundlePages(const MotionBundleEntry& entry,
                                                                 int scale) noexcept
{
    return scale == 2 ? entry.pages2x : entry.pages1x;
}
}

juce::Image SuperVoxAssetSkin::getImage(std::string_view assetId,
                                        std::string_view theme,
                                        std::string_view state,
                                        float preferredScale) noexcept
{
    return loadEntry(findEntry(assetId, theme, state, preferredScale), decodedImages, failedImages);
}

bool SuperVoxAssetSkin::hasAsset(std::string_view assetId,
                                 std::string_view theme,
                                 std::string_view state,
                                 float preferredScale) const noexcept
{
    try
    {
        const auto* entry = findEntry(assetId, theme, state, preferredScale);
        if (entry == nullptr)
            return false;

        const auto resource = getBinaryResource(entry->resourceFileName);
        return resource.data != nullptr && resource.size > 0;
    }
    catch (...)
    {
        return false;
    }
}

juce::Image SuperVoxAssetSkin::getComponentImage(std::string_view componentId,
                                                 std::string_view theme,
                                                 std::string_view state,
                                                 float preferredScale) noexcept
{
    return loadEntry(findComponentEntry(componentId, theme, state, preferredScale),
                     decodedImages,
                     failedImages);
}

bool SuperVoxAssetSkin::hasComponentAsset(std::string_view componentId,
                                          std::string_view theme,
                                          std::string_view state,
                                          float preferredScale) const noexcept
{
    try
    {
        const auto* entry = findComponentEntry(componentId, theme, state, preferredScale);
        if (entry == nullptr)
            return false;

        const auto resource = getBinaryResource(entry->resourceFileName);
        return resource.data != nullptr && resource.size > 0;
    }
    catch (...)
    {
        return false;
    }
}

bool SuperVoxAssetSkin::validateRequiredAssets(std::span<const Request> requests) noexcept
{
    for (const auto& request : requests)
        if (!getImage(request.assetId, request.theme, request.state, request.preferredScale).isValid())
            return false;

    return true;
}

juce::Image SuperVoxAssetSkin::getSpriteAtlas(std::string_view assetId,
                                              std::string_view theme,
                                              float preferredScale,
                                              int pageIndex) noexcept
{
    try
    {
        const auto* entry = findSpriteEntry(assetId, theme);
        if (entry == nullptr)
            return {};

        const auto scale = chooseSpriteScale(*entry, preferredScale);
        if (scale == 0 || pageIndex < 0 || pageIndex >= entry->pageCount)
            return {};

        const auto& page = getSpritePages(*entry, scale)[pageIndex];
        return loadResource(page.resourceFileName,
                            page.expectedWidth,
                            page.expectedHeight,
                            decodedImages,
                            failedImages);
    }
    catch (...)
    {
        return {};
    }
}

std::optional<SuperVoxAssetSkin::SpriteSpec> SuperVoxAssetSkin::getSpriteSpec(
    std::string_view assetId,
    std::string_view theme,
    float preferredScale) const noexcept
{
    try
    {
        const auto* entry = findSpriteEntry(assetId, theme);
        if (entry == nullptr)
            return std::nullopt;

        const auto scale = chooseSpriteScale(*entry, preferredScale);
        return scale == 0 ? std::nullopt
                          : std::optional<SpriteSpec>(makeSpriteSpec(*entry, scale));
    }
    catch (...)
    {
        return std::nullopt;
    }
}

bool SuperVoxAssetSkin::hasSprite(std::string_view assetId,
                                  std::string_view theme,
                                  float preferredScale) const noexcept
{
    return getSpriteSpec(assetId, theme, preferredScale).has_value();
}

SuperVoxAssetSkin::SpriteFrameSource SuperVoxAssetSkin::getFrameSourceBounds(
    const SpriteSpec& spec,
    int frameIndex) noexcept
{
    if (spec.frameCount <= 0 || spec.columns <= 0 || spec.rows <= 0
        || spec.pageCount <= 0 || spec.pageColumns <= 0 || spec.pageRows <= 0
        || spec.frameWidth <= 0 || spec.frameHeight <= 0)
        return {};

    const auto clampedIndex = std::clamp(frameIndex, 0, spec.frameCount - 1);
    const auto column = clampedIndex % spec.columns;
    const auto row = clampedIndex / spec.columns;
    const auto pageGridColumns = (spec.columns + spec.pageColumns - 1) / spec.pageColumns;
    const auto pageColumn = column / spec.pageColumns;
    const auto pageRow = row / spec.pageRows;
    const auto pageIndex = pageRow * pageGridColumns + pageColumn;
    if (pageIndex < 0 || pageIndex >= spec.pageCount)
        return {};

    const auto localColumn = column % spec.pageColumns;
    const auto localRow = row % spec.pageRows;
    return {
        pageIndex,
        { localColumn * spec.frameWidth,
          localRow * spec.frameHeight,
          spec.frameWidth,
          spec.frameHeight },
    };
}

std::optional<SuperVoxAssetSkin::MotionBundleSpec> SuperVoxAssetSkin::getMotionBundleSpec(
    std::string_view bundleId,
    float preferredScale) const noexcept
{
    try
    {
        const auto* entry = findMotionBundleEntry(bundleId);
        if (entry == nullptr || entry->pageCount <= 0 || entry->totalFrameCount <= 0)
            return std::nullopt;
        const auto scale = chooseScale(preferredScale);
        MotionBundleSpec spec { entry->bundleId, scale, entry->totalFrameCount, entry->pageCount,
                                scale == 2 ? entry->frameWidth2x : entry->frameWidth1x,
                                scale == 2 ? entry->frameHeight2x : entry->frameHeight1x,
                                entry->planeCount, entry->sharedPhase };
        for (auto index = 0; index < entry->planeCount && index < static_cast<int>(spec.planes.size()); ++index)
        {
            const auto& plane = entry->logicalPlanes[index];
            spec.planes[static_cast<std::size_t>(index)] = {
                plane.planeId, plane.contentType, plane.sourcePlaneIndex, plane.enabled,
                plane.independentlyControllable, plane.audioReactive, plane.baseOpacity,
                plane.minOpacity, plane.maxOpacity
            };
        }
        return spec;
    }
    catch (...)
    {
        return std::nullopt;
    }
}

std::optional<SuperVoxAssetSkin::MotionBundlePageSpec> SuperVoxAssetSkin::getMotionBundlePageSpec(
    const MotionBundleSpec& spec,
    int pageIndex) const noexcept
{
    try
    {
        const auto* entry = findMotionBundleEntry(spec.bundleId);
        if (entry == nullptr || pageIndex < 0 || pageIndex >= entry->pageCount)
            return std::nullopt;
        const auto& page = getMotionBundlePages(*entry, spec.scale)[pageIndex];
        return MotionBundlePageSpec { page.resourceFileName, page.pageIndex, page.firstGlobalFrame,
                                      page.frameCountInPage, page.columns, page.logicalRows,
                                      page.atlasWidth, page.atlasHeight, page.frameWidth,
                                      page.frameHeight, page.planeCount, page.themeCount,
                                      page.tilesPerFrame, page.decodedMemoryBytes };
    }
    catch (...)
    {
        return std::nullopt;
    }
}

juce::Image SuperVoxAssetSkin::decodeMotionBundlePage(const MotionBundleSpec& spec, int pageIndex) noexcept
{
    const auto page = getMotionBundlePageSpec(spec, pageIndex);
    return page.has_value() ? decodeResourceUncached(page->resourceFileName,
                                                      page->atlasWidth,
                                                      page->atlasHeight)
                            : juce::Image {};
}

void SuperVoxAssetSkin::clearCache() noexcept
{
    decodedImages.clear();
    failedImages.clear();
}

std::size_t SuperVoxAssetSkin::getCachedAssetCount() const noexcept
{
    return decodedImages.size();
}
}
