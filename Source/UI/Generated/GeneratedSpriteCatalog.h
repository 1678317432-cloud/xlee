#pragma once

#include <array>

namespace supervox::generated
{

struct SpritePageEntry
{
    int scale;
    int pageIndex;
    const char* binaryDataSymbol;
    const char* resourceFileName;
    int expectedWidth;
    int expectedHeight;
};

struct SpriteAssetEntry
{
    const char* assetId;
    const char* componentId;
    const char* theme;
    int frameCount;
    int columns;
    int rows;
    int pageCount;
    int pageColumns;
    int pageRows;
    int frameWidth1x;
    int frameHeight1x;
    int frameWidth2x;
    int frameHeight2x;
    int atlasWidth1x;
    int atlasHeight1x;
    int atlasWidth2x;
    int atlasHeight2x;
    const SpritePageEntry* pages1x;
    const SpritePageEntry* pages2x;
    bool parameterDriven;
    bool looping;
    const char* interpolation;
};

inline constexpr std::array<SpritePageEntry, 4> goMacroPages1x {{
    { 1, 0, "go_macro__transition__frames64__8x8__page1of41x_png", "go_macro__transition__frames64__8x8__page1of4@1x.png", 2520, 2520 },
    { 1, 1, "go_macro__transition__frames64__8x8__page2of41x_png", "go_macro__transition__frames64__8x8__page2of4@1x.png", 2520, 2520 },
    { 1, 2, "go_macro__transition__frames64__8x8__page3of41x_png", "go_macro__transition__frames64__8x8__page3of4@1x.png", 2520, 2520 },
    { 1, 3, "go_macro__transition__frames64__8x8__page4of41x_png", "go_macro__transition__frames64__8x8__page4of4@1x.png", 2520, 2520 },
}};

inline constexpr std::array<SpritePageEntry, 4> goMacroPages2x {{
    { 2, 0, "go_macro__transition__frames64__8x8__page1of42x_png", "go_macro__transition__frames64__8x8__page1of4@2x.png", 5040, 5040 },
    { 2, 1, "go_macro__transition__frames64__8x8__page2of42x_png", "go_macro__transition__frames64__8x8__page2of4@2x.png", 5040, 5040 },
    { 2, 2, "go_macro__transition__frames64__8x8__page3of42x_png", "go_macro__transition__frames64__8x8__page3of4@2x.png", 5040, 5040 },
    { 2, 3, "go_macro__transition__frames64__8x8__page4of42x_png", "go_macro__transition__frames64__8x8__page4of4@2x.png", 5040, 5040 },
}};

inline constexpr std::array<SpritePageEntry, 1> spaceBluePages1x {{
    { 1, 0, "space__blue__frames64__8x81x_png", "space__blue__frames64__8x8@1x.png", 784, 784 },
}};

inline constexpr std::array<SpritePageEntry, 1> spaceBluePages2x {{
    { 2, 0, "space__blue__frames64__8x82x_png", "space__blue__frames64__8x8@2x.png", 1568, 1568 },
}};

inline constexpr std::array<SpritePageEntry, 1> spaceGoldPages1x {{
    { 1, 0, "space__gold__frames64__8x81x_png", "space__gold__frames64__8x8@1x.png", 784, 784 },
}};

inline constexpr std::array<SpritePageEntry, 1> spaceGoldPages2x {{
    { 2, 0, "space__gold__frames64__8x82x_png", "space__gold__frames64__8x8@2x.png", 1568, 1568 },
}};

inline constexpr std::array<SpriteAssetEntry, 3> spriteAssets {{
    { "go_orb_blue_frames60_10x6_2x", "goOrb", "blueToGold", 64, 8, 8, 4, 4, 4,
      630, 630, 1260, 1260, 5040, 5040, 10080, 10080,
      goMacroPages1x.data(), goMacroPages2x.data(), true, false, "none" },
    { "space_knob_shared_frames64_8x8_2x", "spaceKnob", "blue", 64, 8, 8, 1, 8, 8,
      98, 98, 196, 196, 784, 784, 1568, 1568,
      spaceBluePages1x.data(), spaceBluePages2x.data(), true, false, "none" },
    { "space_knob_gold_frames64_8x8_2x", "spaceKnob", "gold", 64, 8, 8, 1, 8, 8,
      98, 98, 196, 196, 784, 784, 1568, 1568,
      spaceGoldPages1x.data(), spaceGoldPages2x.data(), true, false, "none" },
}};

} // namespace supervox::generated
