#pragma once

#include <array>

namespace supervox::generated
{

inline constexpr int designWidth = 1920;
inline constexpr int designHeight = 1080;

struct BoundsI { int x; int y; int width; int height; bool valid; };

struct UIRegionEntry
{
    const char* regionId;
    BoundsI bounds;
    int zIndex;
};

inline constexpr std::array<UIRegionEntry, 12> uiRegions {{
    UIRegionEntry{ "pluginWindow", BoundsI{ 22, 20, 1874, 1046, true }, 0 },
    UIRegionEntry{ "headerRegion", BoundsI{ 54, 48, 1812, 137, true }, 1 },
    UIRegionEntry{ "mainControlStrip", BoundsI{ 176, 212, 1568, 116, true }, 2 },
    UIRegionEntry{ "visualSceneRegion", BoundsI{ 22, 328, 1874, 469, true }, 3 },
    UIRegionEntry{ "goOrbRegion", BoundsI{ 648, 252, 630, 630, true }, 4 },
    UIRegionEntry{ "modeCardRegion", BoundsI{ 58, 621, 397, 122, true }, 5 },
    UIRegionEntry{ "footerPanel", BoundsI{ 49, 796, 1822, 211, true }, 6 },
    UIRegionEntry{ "inputModule", BoundsI{ 62, 814, 380, 174, true }, 7 },
    UIRegionEntry{ "outputModule", BoundsI{ 443, 814, 417, 174, true }, 8 },
    UIRegionEntry{ "muteModule", BoundsI{ 861, 814, 334, 174, true }, 9 },
    UIRegionEntry{ "spaceModule", BoundsI{ 1197, 814, 304, 174, true }, 10 },
    UIRegionEntry{ "advancedModule", BoundsI{ 1502, 814, 348, 174, true }, 11 },
}};

struct UILayoutEntry
{
    const char* componentId;
    BoundsI bounds;
    BoundsI visualBounds;
    BoundsI interactionBounds;
    BoundsI textBounds;
    int zIndex;
    const char* shape;
    bool widthEqualsHeight;
};

inline constexpr std::array<UILayoutEntry, 66> uiLayout {{
    UILayoutEntry{ "goOrb", BoundsI{ 648, 252, 630, 630, true }, BoundsI{ 648, 252, 630, 630, true }, BoundsI{ 779, 392, 368, 368, true }, BoundsI{ 0, 0, 0, 0, false }, 15, "circle", true },
    UILayoutEntry{ "goOrbOuterRing", BoundsI{ 648, 252, 630, 630, true }, BoundsI{ 648, 252, 630, 630, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 16, "ring", true },
    UILayoutEntry{ "goOrbInnerRing", BoundsI{ 779, 392, 368, 368, true }, BoundsI{ 779, 392, 368, 368, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 18, "ring", true },
    UILayoutEntry{ "footerPanel", BoundsI{ 49, 796, 1822, 211, true }, BoundsI{ 49, 796, 1822, 211, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 30, "roundedRectangle", false },
    UILayoutEntry{ "advancedModule", BoundsI{ 1502, 814, 348, 174, true }, BoundsI{ 1502, 814, 348, 174, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 31, "rectangle", false },
    UILayoutEntry{ "inputModule", BoundsI{ 62, 814, 380, 174, true }, BoundsI{ 62, 814, 380, 174, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 31, "rectangle", false },
    UILayoutEntry{ "muteModule", BoundsI{ 861, 814, 334, 174, true }, BoundsI{ 861, 814, 334, 174, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 31, "rectangle", false },
    UILayoutEntry{ "outputModule", BoundsI{ 443, 814, 417, 174, true }, BoundsI{ 443, 814, 417, 174, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 31, "rectangle", false },
    UILayoutEntry{ "spaceModule", BoundsI{ 1197, 814, 304, 174, true }, BoundsI{ 1197, 814, 304, 174, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 31, "rectangle", false },
    UILayoutEntry{ "modeCard", BoundsI{ 58, 621, 397, 122, true }, BoundsI{ 58, 621, 397, 122, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 32, "roundedRectangle", false },
    UILayoutEntry{ "footerSeparator1", BoundsI{ 442, 842, 1, 124, true }, BoundsI{ 442, 842, 1, 124, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 34, "line", false },
    UILayoutEntry{ "footerSeparator2", BoundsI{ 860, 842, 1, 124, true }, BoundsI{ 860, 842, 1, 124, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 34, "line", false },
    UILayoutEntry{ "footerSeparator3", BoundsI{ 1196, 842, 1, 124, true }, BoundsI{ 1196, 842, 1, 124, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 34, "line", false },
    UILayoutEntry{ "footerSeparator4", BoundsI{ 1501, 842, 1, 124, true }, BoundsI{ 1501, 842, 1, 124, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 34, "line", false },
    UILayoutEntry{ "modeIconContainer", BoundsI{ 77, 643, 80, 80, true }, BoundsI{ 77, 643, 80, 80, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 34, "circle", true },
    UILayoutEntry{ "airSmoothSegment", BoundsI{ 505, 225, 287, 89, true }, BoundsI{ 505, 225, 287, 89, true }, BoundsI{ 505, 225, 287, 89, true }, BoundsI{ 548, 241, 181, 62, true }, 35, "roundedRectangle", false },
    UILayoutEntry{ "languageSegment", BoundsI{ 1201, 238, 294, 70, true }, BoundsI{ 1201, 238, 294, 70, true }, BoundsI{ 1201, 238, 294, 70, true }, BoundsI{ 0, 0, 0, 0, false }, 35, "capsule", false },
    UILayoutEntry{ "musicModeSegment", BoundsI{ 192, 225, 312, 89, true }, BoundsI{ 192, 225, 312, 89, true }, BoundsI{ 192, 225, 312, 89, true }, BoundsI{ 237, 241, 190, 62, true }, 35, "roundedRectangle", false },
    UILayoutEntry{ "muteIconContainer", BoundsI{ 886, 843, 90, 90, true }, BoundsI{ 886, 843, 90, 90, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 35, "circle", true },
    UILayoutEntry{ "nextArrowButton", BoundsI{ 1589, 231, 138, 78, true }, BoundsI{ 1589, 231, 138, 78, true }, BoundsI{ 1589, 224, 138, 92, true }, BoundsI{ 0, 0, 0, 0, false }, 35, "roundedRectangle", false },
    UILayoutEntry{ "advancedDropdown", BoundsI{ 1529, 887, 301, 77, true }, BoundsI{ 1529, 887, 301, 77, true }, BoundsI{ 1529, 887, 301, 77, true }, BoundsI{ 0, 0, 0, 0, false }, 36, "roundedRectangle", false },
    UILayoutEntry{ "inputIconContainer", BoundsI{ 79, 843, 90, 90, true }, BoundsI{ 79, 843, 90, 90, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 36, "circle", true },
    UILayoutEntry{ "inputMeterTrack", BoundsI{ 186, 925, 201, 9, true }, BoundsI{ 186, 925, 201, 9, true }, BoundsI{ 174, 907, 225, 39, true }, BoundsI{ 0, 0, 0, 0, false }, 36, "capsule", false },
    UILayoutEntry{ "languageSlider", BoundsI{ 1201, 238, 147, 70, true }, BoundsI{ 1201, 238, 147, 70, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 36, "capsule", false },
    UILayoutEntry{ "latencySegment", BoundsI{ 812, 225, 340, 93, true }, BoundsI{ 812, 225, 340, 93, true }, BoundsI{ 812, 225, 340, 93, true }, BoundsI{ 881, 241, 202, 62, true }, 36, "capsule", false },
    UILayoutEntry{ "modeIcon", BoundsI{ 103, 659, 30, 47, true }, BoundsI{ 103, 659, 30, 47, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 36, "rectangle", false },
    UILayoutEntry{ "outputIconContainer", BoundsI{ 466, 843, 90, 90, true }, BoundsI{ 466, 843, 90, 90, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 36, "circle", true },
    UILayoutEntry{ "outputMeterTrack", BoundsI{ 587, 925, 201, 9, true }, BoundsI{ 587, 925, 201, 9, true }, BoundsI{ 575, 907, 225, 39, true }, BoundsI{ 0, 0, 0, 0, false }, 36, "capsule", false },
    UILayoutEntry{ "spaceKnobRing", BoundsI{ 1223, 877, 124, 124, true }, BoundsI{ 1223, 877, 124, 124, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 36, "ring", true },
    UILayoutEntry{ "inputMeterFill", BoundsI{ 187, 927, 191, 5, true }, BoundsI{ 187, 927, 191, 5, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 37, "capsule", false },
    UILayoutEntry{ "languageChineseSegment", BoundsI{ 1201, 238, 147, 70, true }, BoundsI{ 1201, 238, 147, 70, true }, BoundsI{ 1201, 238, 147, 70, true }, BoundsI{ 1211, 255, 127, 36, true }, 37, "capsule", false },
    UILayoutEntry{ "languageEnglishSegment", BoundsI{ 1348, 238, 147, 70, true }, BoundsI{ 1348, 238, 147, 70, true }, BoundsI{ 1348, 238, 147, 70, true }, BoundsI{ 1358, 255, 127, 36, true }, 37, "capsule", false },
    UILayoutEntry{ "muteSwitchTrack", BoundsI{ 978, 931, 129, 58, true }, BoundsI{ 978, 931, 129, 58, true }, BoundsI{ 971, 922, 143, 76, true }, BoundsI{ 0, 0, 0, 0, false }, 37, "capsule", false },
    UILayoutEntry{ "outputMeterFill", BoundsI{ 588, 927, 191, 5, true }, BoundsI{ 588, 927, 191, 5, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 37, "capsule", false },
    UILayoutEntry{ "spaceKnob", BoundsI{ 1236, 890, 98, 98, true }, BoundsI{ 1236, 890, 98, 98, true }, BoundsI{ 1223, 878, 124, 124, true }, BoundsI{ 0, 0, 0, 0, false }, 37, "circle", true },
    UILayoutEntry{ "advancedDropdownText", BoundsI{ 1552, 906, 127, 38, true }, BoundsI{ 1552, 906, 127, 38, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 1552, 906, 127, 38, true }, 38, "rectangle", false },
    UILayoutEntry{ "advancedTitle", BoundsI{ 1538, 844, 188, 32, true }, BoundsI{ 1538, 844, 188, 32, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 1538, 844, 188, 32, true }, 38, "rectangle", false },
    UILayoutEntry{ "inputIcon", BoundsI{ 102, 861, 49, 50, true }, BoundsI{ 102, 861, 49, 50, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 38, "rectangle", false },
    UILayoutEntry{ "inputTitle", BoundsI{ 186, 844, 143, 32, true }, BoundsI{ 186, 844, 143, 32, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 186, 844, 161, 32, true }, 38, "rectangle", false },
    UILayoutEntry{ "inputValue", BoundsI{ 186, 948, 201, 28, true }, BoundsI{ 186, 948, 201, 28, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 186, 948, 201, 28, true }, 38, "rectangle", false },
    UILayoutEntry{ "modeDescription", BoundsI{ 181, 690, 221, 34, true }, BoundsI{ 181, 690, 221, 34, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 181, 690, 221, 34, true }, 38, "rectangle", false },
    UILayoutEntry{ "modeTitle", BoundsI{ 180, 641, 190, 43, true }, BoundsI{ 180, 641, 190, 43, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 180, 641, 190, 43, true }, 38, "rectangle", false },
    UILayoutEntry{ "muteIcon", BoundsI{ 905, 858, 53, 58, true }, BoundsI{ 905, 858, 53, 58, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 38, "rectangle", false },
    UILayoutEntry{ "muteTitle", BoundsI{ 981, 844, 153, 32, true }, BoundsI{ 981, 844, 153, 32, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 981, 844, 153, 32, true }, 38, "rectangle", false },
    UILayoutEntry{ "outputIcon", BoundsI{ 489, 861, 49, 50, true }, BoundsI{ 489, 861, 49, 50, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 38, "rectangle", false },
    UILayoutEntry{ "outputTitle", BoundsI{ 572, 844, 161, 32, true }, BoundsI{ 572, 844, 161, 32, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 572, 844, 161, 32, true }, 38, "rectangle", false },
    UILayoutEntry{ "outputValue", BoundsI{ 587, 948, 201, 28, true }, BoundsI{ 587, 948, 201, 28, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 587, 948, 201, 28, true }, 38, "rectangle", false },
    UILayoutEntry{ "spaceTitle", BoundsI{ 1236, 844, 171, 32, true }, BoundsI{ 1236, 844, 171, 32, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 1236, 844, 171, 32, true }, 38, "rectangle", false },
    UILayoutEntry{ "spaceValue", BoundsI{ 1389, 906, 78, 53, true }, BoundsI{ 1389, 906, 78, 53, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 1389, 906, 78, 53, true }, 38, "rectangle", false },
    UILayoutEntry{ "advancedDropdownArrow", BoundsI{ 1774, 912, 31, 25, true }, BoundsI{ 1774, 912, 31, 25, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 39, "rectangle", false },
    UILayoutEntry{ "inputPeakDot", BoundsI{ 372, 923, 14, 14, true }, BoundsI{ 372, 923, 14, 14, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 39, "circle", true },
    UILayoutEntry{ "inputSettingsButton", BoundsI{ 380, 850, 46, 46, true }, BoundsI{ 380, 850, 46, 46, true }, BoundsI{ 376, 846, 54, 54, true }, BoundsI{ 0, 0, 0, 0, false }, 39, "circle", true },
    UILayoutEntry{ "muteStateText", BoundsI{ 993, 941, 53, 35, true }, BoundsI{ 993, 941, 53, 35, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 993, 941, 53, 35, true }, 39, "rectangle", false },
    UILayoutEntry{ "muteSwitchThumb", BoundsI{ 1049, 935, 50, 50, true }, BoundsI{ 1049, 935, 50, 50, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 39, "circle", true },
    UILayoutEntry{ "outputPeakDot", BoundsI{ 790, 923, 14, 14, true }, BoundsI{ 790, 923, 14, 14, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 39, "circle", true },
    UILayoutEntry{ "outputSettingsButton", BoundsI{ 799, 850, 46, 46, true }, BoundsI{ 799, 850, 46, 46, true }, BoundsI{ 795, 846, 54, 54, true }, BoundsI{ 0, 0, 0, 0, false }, 39, "circle", true },
    UILayoutEntry{ "spaceKnobIndicator", BoundsI{ 1281, 887, 6, 31, true }, BoundsI{ 1281, 887, 6, 31, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 0, 0, 0, 0, false }, 39, "line", false },
    UILayoutEntry{ "powerButton", BoundsI{ 63, 66, 108, 108, true }, BoundsI{ 63, 66, 108, 108, true }, BoundsI{ 63, 66, 108, 108, true }, BoundsI{ 0, 0, 0, 0, false }, 40, "circle", true },
    UILayoutEntry{ "redoButton", BoundsI{ 329, 72, 92, 92, true }, BoundsI{ 329, 80, 92, 76, true }, BoundsI{ 329, 72, 92, 92, true }, BoundsI{ 0, 0, 0, 0, false }, 40, "roundedSquare", false },
    UILayoutEntry{ "undoButton", BoundsI{ 209, 72, 92, 92, true }, BoundsI{ 209, 80, 92, 76, true }, BoundsI{ 209, 72, 92, 92, true }, BoundsI{ 0, 0, 0, 0, false }, 40, "roundedSquare", false },
    UILayoutEntry{ "goSubtitle", BoundsI{ 884, 555, 160, 29, true }, BoundsI{ 884, 555, 160, 29, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 884, 555, 160, 29, true }, 45, "rectangle", false },
    UILayoutEntry{ "goTitle", BoundsI{ 896, 495, 135, 55, true }, BoundsI{ 896, 495, 135, 55, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 896, 495, 135, 55, true }, 45, "rectangle", false },
    UILayoutEntry{ "goValue", BoundsI{ 925, 624, 77, 62, true }, BoundsI{ 925, 624, 77, 62, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 925, 624, 77, 62, true }, 45, "rectangle", false },
    UILayoutEntry{ "logoSubtitle", BoundsI{ 840, 158, 242, 28, true }, BoundsI{ 840, 158, 242, 28, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 840, 158, 242, 28, true }, 45, "rectangle", false },
    UILayoutEntry{ "superAudioLogo", BoundsI{ 883, 67, 156, 24, true }, BoundsI{ 883, 67, 156, 24, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 883, 67, 156, 24, true }, 45, "rectangle", false },
    UILayoutEntry{ "superVoxLogo", BoundsI{ 829, 96, 264, 55, true }, BoundsI{ 829, 96, 264, 55, true }, BoundsI{ 0, 0, 0, 0, false }, BoundsI{ 829, 96, 264, 55, true }, 45, "rectangle", false },
}};

inline constexpr BoundsI inputTitleTextBounds = BoundsI{ 186, 844, 161, 32, true };
inline constexpr BoundsI inputValueTextBounds = BoundsI{ 186, 948, 201, 28, true };
inline constexpr BoundsI outputTitleTextBounds = BoundsI{ 572, 844, 161, 32, true };
inline constexpr BoundsI outputValueTextBounds = BoundsI{ 587, 948, 201, 28, true };
inline constexpr BoundsI inputMeterTrackBounds = BoundsI{ 186, 925, 201, 9, true };
inline constexpr BoundsI inputMeterFillBounds = BoundsI{ 187, 927, 191, 5, true };
inline constexpr BoundsI inputPeakDotBounds = BoundsI{ 372, 923, 14, 14, true };
inline constexpr BoundsI outputMeterTrackBounds = BoundsI{ 587, 925, 201, 9, true };
inline constexpr BoundsI outputMeterFillBounds = BoundsI{ 588, 927, 191, 5, true };
inline constexpr BoundsI outputPeakDotBounds = BoundsI{ 790, 923, 14, 14, true };

struct MeterTravelRange { int startCenterX; int endCenterX; int centerY; };
inline constexpr MeterTravelRange inputPeakDotTravelRange { 193, 380, 930 };
inline constexpr MeterTravelRange outputPeakDotTravelRange { 594, 781, 930 };

} // namespace supervox::generated
