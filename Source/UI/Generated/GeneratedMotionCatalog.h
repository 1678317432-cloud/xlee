#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace supervox::ui::generated
{
struct MotionBundlePageEntry
{
    std::string_view resourceFileName;
    std::string_view binaryDataSymbol;
    int pageIndex;
    int firstGlobalFrame;
    int frameCountInPage;
    int columns;
    int logicalRows;
    int atlasWidth;
    int atlasHeight;
    int frameWidth;
    int frameHeight;
    int planeCount;
    int themeCount;
    int tilesPerFrame;
    std::size_t decodedMemoryBytes;
};

struct MotionLogicalPlaneEntry
{
    std::string_view planeId;
    std::string_view contentType;
    int internalOrder;
    int sourcePlaneIndex;
    bool enabled;
    bool independentlyControllable;
    bool audioReactive;
    std::string_view audioSource;
    float baseOpacity;
    float minOpacity;
    float maxOpacity;
    int sourceX;
    int sourceY;
    int sourceWidth;
    int sourceHeight;
    std::string_view themeRole;
};

struct MotionBundleEntry
{
    std::string_view bundleId;
    std::string_view topLevelLayerId;
    const MotionLogicalPlaneEntry* logicalPlanes;
    int planeCount;
    bool sharedPhase;
    int totalFrameCount;
    bool packedPagedAtlas;
    int pageCount;
    int composedX;
    int composedY;
    int composedWidth;
    int composedHeight;
    int frameWidth1x;
    int frameHeight1x;
    int frameWidth2x;
    int frameHeight2x;
    int zIndex;
    int finalDrawCount;
    std::string_view fallback;
    const MotionBundlePageEntry* pages1x;
    const MotionBundlePageEntry* pages2x;
};

inline constexpr bool pagedAtlasSupported = true;
inline constexpr bool threeChannelPlaneBundleSupported = true;
inline constexpr int logicalPlaneCount = 5;
inline constexpr int runtimeBundleChannelCount = 3;
inline constexpr int finalSpriteDrawCount = 3;
inline constexpr bool sharedMotionPhase = true;
inline constexpr bool paintTimeComposition = false;
inline constexpr bool paintTimeDecoding = false;

inline constexpr std::array<MotionLogicalPlaneEntry, 2> motionPlanes_0 {{
    { "particleFar", "particle", 0, 0, true, true, false, "none", 0.035f, 0.0f, 0.14f, 0, 0, 384, 216, "blueGoldSharedGeometry" },
    { "waveformBack", "waveform", 1, 1, false, true, true, "unboundMotionIntensity", 0.035f, 0.0f, 0.14f, 0, 0, 384, 216, "blueGoldSharedGeometry" },
}};

inline constexpr std::array<MotionBundlePageEntry, 30> motionBundlePages_0_1x {{
    { "motion_bundlefar__packedplanes__frames60__page01of30@1x.png", "motion_bundlefar__packedplanes__frames60__page01of301x_png", 0, 0, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page02of30@1x.png", "motion_bundlefar__packedplanes__frames60__page02of301x_png", 1, 2, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page03of30@1x.png", "motion_bundlefar__packedplanes__frames60__page03of301x_png", 2, 4, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page04of30@1x.png", "motion_bundlefar__packedplanes__frames60__page04of301x_png", 3, 6, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page05of30@1x.png", "motion_bundlefar__packedplanes__frames60__page05of301x_png", 4, 8, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page06of30@1x.png", "motion_bundlefar__packedplanes__frames60__page06of301x_png", 5, 10, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page07of30@1x.png", "motion_bundlefar__packedplanes__frames60__page07of301x_png", 6, 12, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page08of30@1x.png", "motion_bundlefar__packedplanes__frames60__page08of301x_png", 7, 14, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page09of30@1x.png", "motion_bundlefar__packedplanes__frames60__page09of301x_png", 8, 16, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page10of30@1x.png", "motion_bundlefar__packedplanes__frames60__page10of301x_png", 9, 18, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page11of30@1x.png", "motion_bundlefar__packedplanes__frames60__page11of301x_png", 10, 20, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page12of30@1x.png", "motion_bundlefar__packedplanes__frames60__page12of301x_png", 11, 22, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page13of30@1x.png", "motion_bundlefar__packedplanes__frames60__page13of301x_png", 12, 24, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page14of30@1x.png", "motion_bundlefar__packedplanes__frames60__page14of301x_png", 13, 26, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page15of30@1x.png", "motion_bundlefar__packedplanes__frames60__page15of301x_png", 14, 28, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page16of30@1x.png", "motion_bundlefar__packedplanes__frames60__page16of301x_png", 15, 30, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page17of30@1x.png", "motion_bundlefar__packedplanes__frames60__page17of301x_png", 16, 32, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page18of30@1x.png", "motion_bundlefar__packedplanes__frames60__page18of301x_png", 17, 34, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page19of30@1x.png", "motion_bundlefar__packedplanes__frames60__page19of301x_png", 18, 36, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page20of30@1x.png", "motion_bundlefar__packedplanes__frames60__page20of301x_png", 19, 38, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page21of30@1x.png", "motion_bundlefar__packedplanes__frames60__page21of301x_png", 20, 40, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page22of30@1x.png", "motion_bundlefar__packedplanes__frames60__page22of301x_png", 21, 42, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page23of30@1x.png", "motion_bundlefar__packedplanes__frames60__page23of301x_png", 22, 44, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page24of30@1x.png", "motion_bundlefar__packedplanes__frames60__page24of301x_png", 23, 46, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page25of30@1x.png", "motion_bundlefar__packedplanes__frames60__page25of301x_png", 24, 48, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page26of30@1x.png", "motion_bundlefar__packedplanes__frames60__page26of301x_png", 25, 50, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page27of30@1x.png", "motion_bundlefar__packedplanes__frames60__page27of301x_png", 26, 52, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page28of30@1x.png", "motion_bundlefar__packedplanes__frames60__page28of301x_png", 27, 54, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page29of30@1x.png", "motion_bundlefar__packedplanes__frames60__page29of301x_png", 28, 56, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlefar__packedplanes__frames60__page30of30@1x.png", "motion_bundlefar__packedplanes__frames60__page30of301x_png", 29, 58, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
}};

inline constexpr std::array<MotionBundlePageEntry, 30> motionBundlePages_0_2x {{
    { "motion_bundlefar__packedplanes__frames60__page01of30@2x.png", "motion_bundlefar__packedplanes__frames60__page01of302x_png", 0, 0, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page02of30@2x.png", "motion_bundlefar__packedplanes__frames60__page02of302x_png", 1, 2, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page03of30@2x.png", "motion_bundlefar__packedplanes__frames60__page03of302x_png", 2, 4, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page04of30@2x.png", "motion_bundlefar__packedplanes__frames60__page04of302x_png", 3, 6, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page05of30@2x.png", "motion_bundlefar__packedplanes__frames60__page05of302x_png", 4, 8, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page06of30@2x.png", "motion_bundlefar__packedplanes__frames60__page06of302x_png", 5, 10, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page07of30@2x.png", "motion_bundlefar__packedplanes__frames60__page07of302x_png", 6, 12, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page08of30@2x.png", "motion_bundlefar__packedplanes__frames60__page08of302x_png", 7, 14, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page09of30@2x.png", "motion_bundlefar__packedplanes__frames60__page09of302x_png", 8, 16, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page10of30@2x.png", "motion_bundlefar__packedplanes__frames60__page10of302x_png", 9, 18, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page11of30@2x.png", "motion_bundlefar__packedplanes__frames60__page11of302x_png", 10, 20, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page12of30@2x.png", "motion_bundlefar__packedplanes__frames60__page12of302x_png", 11, 22, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page13of30@2x.png", "motion_bundlefar__packedplanes__frames60__page13of302x_png", 12, 24, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page14of30@2x.png", "motion_bundlefar__packedplanes__frames60__page14of302x_png", 13, 26, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page15of30@2x.png", "motion_bundlefar__packedplanes__frames60__page15of302x_png", 14, 28, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page16of30@2x.png", "motion_bundlefar__packedplanes__frames60__page16of302x_png", 15, 30, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page17of30@2x.png", "motion_bundlefar__packedplanes__frames60__page17of302x_png", 16, 32, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page18of30@2x.png", "motion_bundlefar__packedplanes__frames60__page18of302x_png", 17, 34, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page19of30@2x.png", "motion_bundlefar__packedplanes__frames60__page19of302x_png", 18, 36, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page20of30@2x.png", "motion_bundlefar__packedplanes__frames60__page20of302x_png", 19, 38, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page21of30@2x.png", "motion_bundlefar__packedplanes__frames60__page21of302x_png", 20, 40, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page22of30@2x.png", "motion_bundlefar__packedplanes__frames60__page22of302x_png", 21, 42, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page23of30@2x.png", "motion_bundlefar__packedplanes__frames60__page23of302x_png", 22, 44, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page24of30@2x.png", "motion_bundlefar__packedplanes__frames60__page24of302x_png", 23, 46, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page25of30@2x.png", "motion_bundlefar__packedplanes__frames60__page25of302x_png", 24, 48, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page26of30@2x.png", "motion_bundlefar__packedplanes__frames60__page26of302x_png", 25, 50, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page27of30@2x.png", "motion_bundlefar__packedplanes__frames60__page27of302x_png", 26, 52, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page28of30@2x.png", "motion_bundlefar__packedplanes__frames60__page28of302x_png", 27, 54, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page29of30@2x.png", "motion_bundlefar__packedplanes__frames60__page29of302x_png", 28, 56, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlefar__packedplanes__frames60__page30of30@2x.png", "motion_bundlefar__packedplanes__frames60__page30of302x_png", 29, 58, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
}};

inline constexpr std::array<MotionLogicalPlaneEntry, 2> motionPlanes_1 {{
    { "particleMid", "particle", 0, 0, true, true, false, "none", 0.035f, 0.0f, 0.14f, 0, 0, 384, 216, "blueGoldSharedGeometry" },
    { "waveformFront", "waveform", 1, 1, false, true, true, "unboundMotionIntensity", 0.035f, 0.0f, 0.14f, 0, 0, 384, 216, "blueGoldSharedGeometry" },
}};

inline constexpr std::array<MotionBundlePageEntry, 30> motionBundlePages_1_1x {{
    { "motion_bundlemid__packedplanes__frames60__page01of30@1x.png", "motion_bundlemid__packedplanes__frames60__page01of301x_png", 0, 0, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page02of30@1x.png", "motion_bundlemid__packedplanes__frames60__page02of301x_png", 1, 2, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page03of30@1x.png", "motion_bundlemid__packedplanes__frames60__page03of301x_png", 2, 4, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page04of30@1x.png", "motion_bundlemid__packedplanes__frames60__page04of301x_png", 3, 6, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page05of30@1x.png", "motion_bundlemid__packedplanes__frames60__page05of301x_png", 4, 8, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page06of30@1x.png", "motion_bundlemid__packedplanes__frames60__page06of301x_png", 5, 10, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page07of30@1x.png", "motion_bundlemid__packedplanes__frames60__page07of301x_png", 6, 12, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page08of30@1x.png", "motion_bundlemid__packedplanes__frames60__page08of301x_png", 7, 14, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page09of30@1x.png", "motion_bundlemid__packedplanes__frames60__page09of301x_png", 8, 16, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page10of30@1x.png", "motion_bundlemid__packedplanes__frames60__page10of301x_png", 9, 18, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page11of30@1x.png", "motion_bundlemid__packedplanes__frames60__page11of301x_png", 10, 20, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page12of30@1x.png", "motion_bundlemid__packedplanes__frames60__page12of301x_png", 11, 22, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page13of30@1x.png", "motion_bundlemid__packedplanes__frames60__page13of301x_png", 12, 24, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page14of30@1x.png", "motion_bundlemid__packedplanes__frames60__page14of301x_png", 13, 26, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page15of30@1x.png", "motion_bundlemid__packedplanes__frames60__page15of301x_png", 14, 28, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page16of30@1x.png", "motion_bundlemid__packedplanes__frames60__page16of301x_png", 15, 30, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page17of30@1x.png", "motion_bundlemid__packedplanes__frames60__page17of301x_png", 16, 32, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page18of30@1x.png", "motion_bundlemid__packedplanes__frames60__page18of301x_png", 17, 34, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page19of30@1x.png", "motion_bundlemid__packedplanes__frames60__page19of301x_png", 18, 36, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page20of30@1x.png", "motion_bundlemid__packedplanes__frames60__page20of301x_png", 19, 38, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page21of30@1x.png", "motion_bundlemid__packedplanes__frames60__page21of301x_png", 20, 40, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page22of30@1x.png", "motion_bundlemid__packedplanes__frames60__page22of301x_png", 21, 42, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page23of30@1x.png", "motion_bundlemid__packedplanes__frames60__page23of301x_png", 22, 44, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page24of30@1x.png", "motion_bundlemid__packedplanes__frames60__page24of301x_png", 23, 46, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page25of30@1x.png", "motion_bundlemid__packedplanes__frames60__page25of301x_png", 24, 48, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page26of30@1x.png", "motion_bundlemid__packedplanes__frames60__page26of301x_png", 25, 50, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page27of30@1x.png", "motion_bundlemid__packedplanes__frames60__page27of301x_png", 26, 52, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page28of30@1x.png", "motion_bundlemid__packedplanes__frames60__page28of301x_png", 27, 54, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page29of30@1x.png", "motion_bundlemid__packedplanes__frames60__page29of301x_png", 28, 56, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
    { "motion_bundlemid__packedplanes__frames60__page30of30@1x.png", "motion_bundlemid__packedplanes__frames60__page30of301x_png", 29, 58, 2, 2, 1, 768, 864, 384, 216, 2, 2, 4, 2654208 },
}};

inline constexpr std::array<MotionBundlePageEntry, 30> motionBundlePages_1_2x {{
    { "motion_bundlemid__packedplanes__frames60__page01of30@2x.png", "motion_bundlemid__packedplanes__frames60__page01of302x_png", 0, 0, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page02of30@2x.png", "motion_bundlemid__packedplanes__frames60__page02of302x_png", 1, 2, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page03of30@2x.png", "motion_bundlemid__packedplanes__frames60__page03of302x_png", 2, 4, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page04of30@2x.png", "motion_bundlemid__packedplanes__frames60__page04of302x_png", 3, 6, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page05of30@2x.png", "motion_bundlemid__packedplanes__frames60__page05of302x_png", 4, 8, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page06of30@2x.png", "motion_bundlemid__packedplanes__frames60__page06of302x_png", 5, 10, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page07of30@2x.png", "motion_bundlemid__packedplanes__frames60__page07of302x_png", 6, 12, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page08of30@2x.png", "motion_bundlemid__packedplanes__frames60__page08of302x_png", 7, 14, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page09of30@2x.png", "motion_bundlemid__packedplanes__frames60__page09of302x_png", 8, 16, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page10of30@2x.png", "motion_bundlemid__packedplanes__frames60__page10of302x_png", 9, 18, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page11of30@2x.png", "motion_bundlemid__packedplanes__frames60__page11of302x_png", 10, 20, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page12of30@2x.png", "motion_bundlemid__packedplanes__frames60__page12of302x_png", 11, 22, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page13of30@2x.png", "motion_bundlemid__packedplanes__frames60__page13of302x_png", 12, 24, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page14of30@2x.png", "motion_bundlemid__packedplanes__frames60__page14of302x_png", 13, 26, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page15of30@2x.png", "motion_bundlemid__packedplanes__frames60__page15of302x_png", 14, 28, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page16of30@2x.png", "motion_bundlemid__packedplanes__frames60__page16of302x_png", 15, 30, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page17of30@2x.png", "motion_bundlemid__packedplanes__frames60__page17of302x_png", 16, 32, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page18of30@2x.png", "motion_bundlemid__packedplanes__frames60__page18of302x_png", 17, 34, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page19of30@2x.png", "motion_bundlemid__packedplanes__frames60__page19of302x_png", 18, 36, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page20of30@2x.png", "motion_bundlemid__packedplanes__frames60__page20of302x_png", 19, 38, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page21of30@2x.png", "motion_bundlemid__packedplanes__frames60__page21of302x_png", 20, 40, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page22of30@2x.png", "motion_bundlemid__packedplanes__frames60__page22of302x_png", 21, 42, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page23of30@2x.png", "motion_bundlemid__packedplanes__frames60__page23of302x_png", 22, 44, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page24of30@2x.png", "motion_bundlemid__packedplanes__frames60__page24of302x_png", 23, 46, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page25of30@2x.png", "motion_bundlemid__packedplanes__frames60__page25of302x_png", 24, 48, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page26of30@2x.png", "motion_bundlemid__packedplanes__frames60__page26of302x_png", 25, 50, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page27of30@2x.png", "motion_bundlemid__packedplanes__frames60__page27of302x_png", 26, 52, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page28of30@2x.png", "motion_bundlemid__packedplanes__frames60__page28of302x_png", 27, 54, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page29of30@2x.png", "motion_bundlemid__packedplanes__frames60__page29of302x_png", 28, 56, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
    { "motion_bundlemid__packedplanes__frames60__page30of30@2x.png", "motion_bundlemid__packedplanes__frames60__page30of302x_png", 29, 58, 2, 2, 1, 1536, 1728, 768, 432, 2, 2, 4, 10616832 },
}};

inline constexpr std::array<MotionLogicalPlaneEntry, 1> motionPlanes_2 {{
    { "particleNear", "particle", 0, 0, true, true, false, "none", 0.15f, 0.0f, 0.15f, 0, 0, 384, 216, "blueGoldSharedGeometry" },
}};

inline constexpr std::array<MotionBundlePageEntry, 15> motionBundlePages_2_1x {{
    { "motion_bundlenear__packedplanes__frames60__page01of15@1x.png", "motion_bundlenear__packedplanes__frames60__page01of151x_png", 0, 0, 4, 2, 2, 768, 864, 384, 216, 1, 2, 2, 2654208 },
    { "motion_bundlenear__packedplanes__frames60__page02of15@1x.png", "motion_bundlenear__packedplanes__frames60__page02of151x_png", 1, 4, 4, 2, 2, 768, 864, 384, 216, 1, 2, 2, 2654208 },
    { "motion_bundlenear__packedplanes__frames60__page03of15@1x.png", "motion_bundlenear__packedplanes__frames60__page03of151x_png", 2, 8, 4, 2, 2, 768, 864, 384, 216, 1, 2, 2, 2654208 },
    { "motion_bundlenear__packedplanes__frames60__page04of15@1x.png", "motion_bundlenear__packedplanes__frames60__page04of151x_png", 3, 12, 4, 2, 2, 768, 864, 384, 216, 1, 2, 2, 2654208 },
    { "motion_bundlenear__packedplanes__frames60__page05of15@1x.png", "motion_bundlenear__packedplanes__frames60__page05of151x_png", 4, 16, 4, 2, 2, 768, 864, 384, 216, 1, 2, 2, 2654208 },
    { "motion_bundlenear__packedplanes__frames60__page06of15@1x.png", "motion_bundlenear__packedplanes__frames60__page06of151x_png", 5, 20, 4, 2, 2, 768, 864, 384, 216, 1, 2, 2, 2654208 },
    { "motion_bundlenear__packedplanes__frames60__page07of15@1x.png", "motion_bundlenear__packedplanes__frames60__page07of151x_png", 6, 24, 4, 2, 2, 768, 864, 384, 216, 1, 2, 2, 2654208 },
    { "motion_bundlenear__packedplanes__frames60__page08of15@1x.png", "motion_bundlenear__packedplanes__frames60__page08of151x_png", 7, 28, 4, 2, 2, 768, 864, 384, 216, 1, 2, 2, 2654208 },
    { "motion_bundlenear__packedplanes__frames60__page09of15@1x.png", "motion_bundlenear__packedplanes__frames60__page09of151x_png", 8, 32, 4, 2, 2, 768, 864, 384, 216, 1, 2, 2, 2654208 },
    { "motion_bundlenear__packedplanes__frames60__page10of15@1x.png", "motion_bundlenear__packedplanes__frames60__page10of151x_png", 9, 36, 4, 2, 2, 768, 864, 384, 216, 1, 2, 2, 2654208 },
    { "motion_bundlenear__packedplanes__frames60__page11of15@1x.png", "motion_bundlenear__packedplanes__frames60__page11of151x_png", 10, 40, 4, 2, 2, 768, 864, 384, 216, 1, 2, 2, 2654208 },
    { "motion_bundlenear__packedplanes__frames60__page12of15@1x.png", "motion_bundlenear__packedplanes__frames60__page12of151x_png", 11, 44, 4, 2, 2, 768, 864, 384, 216, 1, 2, 2, 2654208 },
    { "motion_bundlenear__packedplanes__frames60__page13of15@1x.png", "motion_bundlenear__packedplanes__frames60__page13of151x_png", 12, 48, 4, 2, 2, 768, 864, 384, 216, 1, 2, 2, 2654208 },
    { "motion_bundlenear__packedplanes__frames60__page14of15@1x.png", "motion_bundlenear__packedplanes__frames60__page14of151x_png", 13, 52, 4, 2, 2, 768, 864, 384, 216, 1, 2, 2, 2654208 },
    { "motion_bundlenear__packedplanes__frames60__page15of15@1x.png", "motion_bundlenear__packedplanes__frames60__page15of151x_png", 14, 56, 4, 2, 2, 768, 864, 384, 216, 1, 2, 2, 2654208 },
}};

inline constexpr std::array<MotionBundlePageEntry, 15> motionBundlePages_2_2x {{
    { "motion_bundlenear__packedplanes__frames60__page01of15@2x.png", "motion_bundlenear__packedplanes__frames60__page01of152x_png", 0, 0, 4, 2, 2, 1536, 1728, 768, 432, 1, 2, 2, 10616832 },
    { "motion_bundlenear__packedplanes__frames60__page02of15@2x.png", "motion_bundlenear__packedplanes__frames60__page02of152x_png", 1, 4, 4, 2, 2, 1536, 1728, 768, 432, 1, 2, 2, 10616832 },
    { "motion_bundlenear__packedplanes__frames60__page03of15@2x.png", "motion_bundlenear__packedplanes__frames60__page03of152x_png", 2, 8, 4, 2, 2, 1536, 1728, 768, 432, 1, 2, 2, 10616832 },
    { "motion_bundlenear__packedplanes__frames60__page04of15@2x.png", "motion_bundlenear__packedplanes__frames60__page04of152x_png", 3, 12, 4, 2, 2, 1536, 1728, 768, 432, 1, 2, 2, 10616832 },
    { "motion_bundlenear__packedplanes__frames60__page05of15@2x.png", "motion_bundlenear__packedplanes__frames60__page05of152x_png", 4, 16, 4, 2, 2, 1536, 1728, 768, 432, 1, 2, 2, 10616832 },
    { "motion_bundlenear__packedplanes__frames60__page06of15@2x.png", "motion_bundlenear__packedplanes__frames60__page06of152x_png", 5, 20, 4, 2, 2, 1536, 1728, 768, 432, 1, 2, 2, 10616832 },
    { "motion_bundlenear__packedplanes__frames60__page07of15@2x.png", "motion_bundlenear__packedplanes__frames60__page07of152x_png", 6, 24, 4, 2, 2, 1536, 1728, 768, 432, 1, 2, 2, 10616832 },
    { "motion_bundlenear__packedplanes__frames60__page08of15@2x.png", "motion_bundlenear__packedplanes__frames60__page08of152x_png", 7, 28, 4, 2, 2, 1536, 1728, 768, 432, 1, 2, 2, 10616832 },
    { "motion_bundlenear__packedplanes__frames60__page09of15@2x.png", "motion_bundlenear__packedplanes__frames60__page09of152x_png", 8, 32, 4, 2, 2, 1536, 1728, 768, 432, 1, 2, 2, 10616832 },
    { "motion_bundlenear__packedplanes__frames60__page10of15@2x.png", "motion_bundlenear__packedplanes__frames60__page10of152x_png", 9, 36, 4, 2, 2, 1536, 1728, 768, 432, 1, 2, 2, 10616832 },
    { "motion_bundlenear__packedplanes__frames60__page11of15@2x.png", "motion_bundlenear__packedplanes__frames60__page11of152x_png", 10, 40, 4, 2, 2, 1536, 1728, 768, 432, 1, 2, 2, 10616832 },
    { "motion_bundlenear__packedplanes__frames60__page12of15@2x.png", "motion_bundlenear__packedplanes__frames60__page12of152x_png", 11, 44, 4, 2, 2, 1536, 1728, 768, 432, 1, 2, 2, 10616832 },
    { "motion_bundlenear__packedplanes__frames60__page13of15@2x.png", "motion_bundlenear__packedplanes__frames60__page13of152x_png", 12, 48, 4, 2, 2, 1536, 1728, 768, 432, 1, 2, 2, 10616832 },
    { "motion_bundlenear__packedplanes__frames60__page14of15@2x.png", "motion_bundlenear__packedplanes__frames60__page14of152x_png", 13, 52, 4, 2, 2, 1536, 1728, 768, 432, 1, 2, 2, 10616832 },
    { "motion_bundlenear__packedplanes__frames60__page15of15@2x.png", "motion_bundlenear__packedplanes__frames60__page15of152x_png", 14, 56, 4, 2, 2, 1536, 1728, 768, 432, 1, 2, 2, 10616832 },
}};

inline constexpr std::array<MotionBundleEntry, 3> motionBundles {{
    { "bundleFar", "bundleFar", motionPlanes_0.data(), 2, true, 60, true, 30, 22, 328, 1874, 469, 384, 216, 768, 432, 20, 1, "drawMinimalMotionFallbackForMissingBundle", motionBundlePages_0_1x.data(), motionBundlePages_0_2x.data() },
    { "bundleMid", "bundleMid", motionPlanes_1.data(), 2, true, 60, true, 30, 22, 328, 1874, 469, 384, 216, 768, 432, 40, 1, "drawMinimalMotionFallbackForMissingBundle", motionBundlePages_1_1x.data(), motionBundlePages_1_2x.data() },
    { "bundleNear", "bundleNear", motionPlanes_2.data(), 1, true, 60, true, 15, 22, 328, 1874, 469, 384, 216, 768, 432, 60, 1, "drawMinimalMotionFallbackForMissingBundle", motionBundlePages_2_1x.data(), motionBundlePages_2_2x.data() },
}};
}
