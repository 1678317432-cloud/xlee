#pragma once

#include <array>
#include <memory>
#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/SuperVoxAssetSkin.h"
#include "UI/SuperVoxChrome.h"
#include "UI/SuperVoxUILayoutAdapter.h"
#include "UI/SuperVoxVisualScene.h"
#include "UI/SuperVoxMotionCompositor.h"
#include "UI/SuperVoxVisualState.h"

namespace supervox::core
{
struct SuperVoxPreset;
}

#ifndef SHOW_BLUEPRINT_OVERLAY
#define SHOW_BLUEPRINT_OVERLAY 0
#endif

class SuperVoxAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                           public juce::DragAndDropContainer,
                                           public juce::DragAndDropTarget,
                                           private juce::Timer,
                                           private juce::AsyncUpdater
{
public:
    explicit SuperVoxAudioProcessorEditor(SuperVoxAudioProcessor&);
    ~SuperVoxAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void mouseEnter(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    struct RotaryLookAndFeel : juce::LookAndFeel_V4
    {
        void setOwner(SuperVoxAudioProcessorEditor* ownerIn) noexcept { owner = ownerIn; }
        void drawRotarySlider(juce::Graphics&,
                              int x,
                              int y,
                              int width,
                              int height,
                              float sliderPos,
                              float rotaryStartAngle,
                              float rotaryEndAngle,
                              juce::Slider&) override;
        void drawLinearSlider(juce::Graphics&,
                              int x,
                              int y,
                              int width,
                              int height,
                              float sliderPos,
                              float minSliderPos,
                              float maxSliderPos,
                              const juce::Slider::SliderStyle,
                              juce::Slider&) override;
        void drawButtonBackground(juce::Graphics&,
                                  juce::Button&,
                                  const juce::Colour& backgroundColour,
                                  bool shouldDrawButtonAsHighlighted,
                                  bool shouldDrawButtonAsDown) override;
        void drawButtonText(juce::Graphics&,
                            juce::TextButton&,
                            bool shouldDrawButtonAsHighlighted,
                            bool shouldDrawButtonAsDown) override;
        void drawToggleButton(juce::Graphics&,
                              juce::ToggleButton&,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;
        void drawComboBox(juce::Graphics&,
                          int width,
                          int height,
                          bool isButtonDown,
                          int buttonX,
                          int buttonY,
                          int buttonW,
                          int buttonH,
                          juce::ComboBox&) override;
        juce::Label* createComboBoxTextBox(juce::ComboBox&) override;
        juce::Font getComboBoxFont(juce::ComboBox&) override;
        void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
        juce::PopupMenu::Options getOptionsForComboBoxPopupMenu(juce::ComboBox&, juce::Label&) override;
        void drawPopupMenuBackground(juce::Graphics&, int width, int height) override;
        void drawPopupMenuBackgroundWithOptions(juce::Graphics&, int width, int height, const juce::PopupMenu::Options&) override;
        void drawPopupMenuItem(juce::Graphics&,
                               const juce::Rectangle<int>& area,
                               bool isSeparator,
                               bool isActive,
                               bool isHighlighted,
                               bool isTicked,
                               bool hasSubMenu,
                               const juce::String& text,
                               const juce::String& shortcutKeyText,
                               const juce::Drawable* icon,
                               const juce::Colour* textColour) override;
        juce::Font getPopupMenuFont() override;
        int getPopupMenuBorderSize() override;
        int getPopupMenuBorderSizeWithOptions(const juce::PopupMenu::Options&) override;
        void preparePopupMenuWindow(juce::Component&) override;
        void drawLabel(juce::Graphics&, juce::Label&) override;
        juce::Font getLabelFont(juce::Label&) override;

    private:
        SuperVoxAudioProcessorEditor* owner = nullptr;
    };

    struct SafePresetLookAndFeel final : RotaryLookAndFeel
    {
        juce::PopupMenu::Options getOptionsForComboBoxPopupMenu(juce::ComboBox&, juce::Label&) override;
        void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
        void drawPopupMenuItem(juce::Graphics&,
                               const juce::Rectangle<int>& area,
                               bool isSeparator,
                               bool isActive,
                               bool isHighlighted,
                               bool isTicked,
                               bool hasSubMenu,
                               const juce::String& text,
                               const juce::String& shortcutKeyText,
                               const juce::Drawable* icon,
                               const juce::Colour* textColour) override;
        void drawLabel(juce::Graphics&, juce::Label&) override;
    };

    struct Block
    {
        juce::String title;
        juce::Rectangle<int> bounds;
    };

    class GoHitSlider final : public juce::Slider
    {
    public:
        using juce::Slider::Slider;

        void paint(juce::Graphics&) override {}
        void paintOverChildren(juce::Graphics&) override {}
    };

#if SHOW_BLUEPRINT_OVERLAY
    enum class BlueprintSlot : std::size_t
    {
        ui1Streamer = 0,
        ui1Music,
        ui2Streamer,
        ui2Music,
        count
    };
#endif

    struct TargetLayout
    {
        juce::Rectangle<int> canvas;
        juce::Rectangle<int> mainPanel;
        juce::Rectangle<int> topBar;
        juce::Rectangle<int> titleBlock;
        juce::Rectangle<int> modeRow;
        juce::Rectangle<int> goOrb;
        juce::Rectangle<int> goValue;
        juce::Rectangle<int> spaceCard;
        juce::Rectangle<int> spaceSlider;
        juce::Rectangle<int> layer2Card;
        juce::Rectangle<int> layer2Button;
        juce::Rectangle<int> inputCard;
        juce::Rectangle<int> inputSlider;
        juce::Rectangle<int> inputLabel;
        juce::Rectangle<int> outputCard;
        juce::Rectangle<int> outputSlider;
        juce::Rectangle<int> outputLabel;
        juce::Rectangle<int> globalMuteButton;
        juce::Rectangle<int> advancedPanel;
        juce::Rectangle<int> advancedTitleRow;
        juce::Rectangle<int> advancedTabs;
        std::array<juce::Rectangle<int>, 5> routeCards {};
        std::array<juce::Rectangle<int>, 4> advancedColumns {};
    };

    struct GeneratedStaticChromeThemeImages
    {
        juce::Image powerIdle;
        juce::Image undoIdle;
        juce::Image redoIdle;
        juce::Image muteOff;
        juce::Image muteOn;
        juce::Image muteDisabled;
        juce::Image inputMeterFill;
        juce::Image outputMeterFill;
        juce::Image inputPeakDot;
        juce::Image outputPeakDot;
    };

    class RouteDragHandle final : public juce::Component,
                                  public juce::DragAndDropTarget
    {
    public:
        RouteDragHandle(SuperVoxAudioProcessorEditor& ownerIn, int moduleIdIn);
        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        bool isInterestedInDragSource(const SourceDetails&) override;
        void itemDragEnter(const SourceDetails&) override;
        void itemDragExit(const SourceDetails&) override;
        void itemDropped(const SourceDetails&) override;

    private:
        SuperVoxAudioProcessorEditor& owner;
        int moduleId = 0;
        bool draggingStarted = false;
        bool highlighted = false;
    };

    enum class PendingPresetActionType
    {
        none,
        selectFactoryPreset,
        selectUserPreset,
        saveUserPreset,
        openPresetFolder,
        switchMode
    };

    struct PendingPresetAction
    {
        PendingPresetActionType type = PendingPresetActionType::none;
        int selectedId = 0;
        int itemIndex = 0;
        int modeIndex = 0;
        bool preserveLanguageCn = true;
    };

    void timerCallback() override;
    void handleAsyncUpdate() override;
    static float smoothVisualValue(float current, float target, float attack, float release) noexcept;
    void advanceMotionFoundation(float rmsTarget, float peakTarget, float goTarget);
    bool isInterestedInDragSource(const juce::DragAndDropTarget::SourceDetails&) override;
    void itemDragMove(const juce::DragAndDropTarget::SourceDetails&) override;
    void itemDragExit(const juce::DragAndDropTarget::SourceDetails&) override;
    void itemDropped(const juce::DragAndDropTarget::SourceDetails&) override;
    void configureMainControls();
    void configureLayer2Controls();
    void updateLanguageText();
    void rebuildLocalizedChoices();
    void rebuildLocalizedChoicesNow();
    void rebuildPresetChoices();
    void rebuildPresetChoicesNow();
    void handlePresetMenuSelection(int selectedId);
    void queuePresetAction(PendingPresetAction action);
    void executePendingPresetAction(const PendingPresetAction& action);
    void clearPendingPresetAction() noexcept;
    void requestPresetChoicesRebuild();
    void requestLocalizedChoicesRebuild();
    void requestControlsRefresh();
    void flushDeferredUiRefresh();
    bool canRefreshUiImmediately() const noexcept;
    void promptAndSaveUserPreset();
    void saveUserPresetWithName(const juce::String& requestedName, int modeIndex, bool allowOverwrite);
    void openCurrentUserPresetFolder();
    void refreshControlsFromApvts();
    void refreshControlsFromApvtsNow();
    void refreshAfterPresetLoad();
    void refreshAfterPresetLoadNow();
    void layoutSliderWithLabel(juce::Slider&, juce::Label&, juce::Rectangle<int>);
    void layoutFaderWithLabel(juce::Slider&, juce::Label&, juce::Rectangle<int>);
    void renderSunsetLayer(juce::Graphics&, juce::Rectangle<int>, float goAmount, float phase, bool generatedBackgroundActive);
    void prepareGeneratedStaticScenes(float preferredScale);
    void prepareGeneratedStaticChrome(float preferredScale);
    void prepareGeneratedGoSprite(float preferredScale);
    bool drawGeneratedGoSprite(juce::Graphics&, juce::Rectangle<float> targetBounds);
    void prepareGeneratedSpaceSprites(float preferredScale);
    void prepareGeneratedMotion(float preferredScale);
    bool drawGeneratedSpaceSprite(juce::Graphics&, bool warmMode, juce::Rectangle<float> targetBounds);
    void drawGeneratedStaticChrome(juce::Graphics&, bool warmMode);
    bool drawGeneratedInteractionState(juce::Graphics&,
                                       juce::Component&,
                                       std::string_view componentId,
                                       supervox::ui::VisualStateFamily,
                                       bool active,
                                       std::string_view theme,
                                       const supervox::ui::SuperVoxUILayoutAdapter&);
    void drawGeneratedSliderOverlays(juce::Graphics&);
    bool isPrimaryStateComponent(const juce::Component*) const noexcept;
    void repaintPrimaryStateComponent(const juce::Component*);
    void setGeneratedStaticChromeProperties(bool enabled);
    supervox::ui::GeneratedStaticSceneLayout getGeneratedStaticSceneLayout() const;
    void drawMeterFader(juce::Graphics&, juce::Slider&, const juce::String& name, float peakDb, float displayedPeakDb, bool outputMeter, bool generatedChromeActive);
    void drawCompGainReductionMeter(juce::Graphics&, juce::Rectangle<int>);
    void drawGoTypography(juce::Graphics&, juce::Rectangle<float> orbBounds);
    void drawAiEnhanceTextShimmer(juce::Graphics&);
    juce::Rectangle<int> getGoEnergyRepaintBounds() const;
    void drawTargetPill(juce::Graphics&, juce::Rectangle<int>, float alpha);
    supervox::ui::ChromeState getChromeState() const;
    void drawAdvancedPanel(juce::Graphics&, juce::Rectangle<int>);
    void drawBlock(juce::Graphics&, const Block&, float alpha);
    void drawGlassCard(juce::Graphics&, juce::Rectangle<int>, const juce::String& title, float alpha, bool drawUi2ModuleOverlay = false);
    void drawUi2ModuleCardOverlay(juce::Graphics&, juce::Rectangle<int>, float alpha);
    void loadReferenceLayers();
#if SHOW_BLUEPRINT_OVERLAY
    void loadBlueprintOverlays();
    void drawBlueprintOverlay(juce::Graphics&);
    BlueprintSlot getActiveBlueprintSlot() const;
#endif
    TargetLayout getTargetLayout() const;
    float getGoNormalised() const;
    bool usesWarmModeVisuals() const;
    juce::Colour getModeAccent() const;
    juce::Colour getModeAccent2() const;
    bool isChinese() const;
    juce::String getText(const char* enText, const char* cnText) const;
    juce::String getPresetDisplayText(const supervox::core::SuperVoxPreset& preset) const;
    void updateViewVisibility();
    juce::String getRouteModuleTitle(int moduleId) const;
    juce::Rectangle<int> getTopRouteSlotBounds(int slotIndex) const;
    int getRouteSlotForModule(int moduleId) const;
    int getRouteDropSlot(juce::Point<int> editorPosition) const;
    void handleRouteDrop(int sourceModuleId, int targetSlot);
    void syncRoutingParameterFromModuleOrder();
    void refreshRouteOrderFromParameters();
    void setTubeCrushMode(bool crushMode);

    SuperVoxAudioProcessor& voxProcessor;
    RotaryLookAndFeel rotaryLookAndFeel;
    SafePresetLookAndFeel safePresetLookAndFeel;

    juce::ComboBox modeSelector;
    juce::ComboBox presetSelector;
    juce::TextButton beastModeButton;
    juce::ToggleButton languageButton;
    juce::TextButton advancedButton;
    juce::TextButton backButton;
    GoHitSlider goSlider;
    juce::Slider spaceMiniSlider;
    juce::Slider inputGainSlider;
    juce::Slider outputGainSlider;
    juce::Slider advancedInputGainSlider;
    juce::Slider advancedOutputGainSlider;
    juce::ToggleButton globalMuteButton;
    juce::Label goValueLabel;
    juce::Label inputLevelLabel;
    juce::Label outputLevelLabel;
    juce::Label advancedInputGainLabel;
    juce::Label advancedOutputGainLabel;

    juce::ComboBox delayModeSelector;
    juce::ComboBox spaceRoutingSelector;
    juce::ComboBox delayLeftDivisionSelector;
    juce::ComboBox delayRightDivisionSelector;
    juce::ToggleButton eqEnableButton;
    juce::ToggleButton compEnableButton;
    juce::ToggleButton compSmartButton;
    juce::ToggleButton eqSmartButton;
    juce::ToggleButton airExciterButton;
    juce::ToggleButton reverbSmartButton;
    juce::ToggleButton delaySmartButton;
    juce::ToggleButton delayBpmSyncButton;
    juce::TextButton tubeMod1Button;
    juce::TextButton tubeMod2Button;
    juce::TextButton tapTempoButton;

    juce::Slider compThresholdSlider;
    juce::Slider compRatioSlider;
    juce::Slider compAttackSlider;
    juce::Slider compReleaseSlider;
    juce::Slider compAttackHelperSlider;
    juce::Slider compReleaseHelperSlider;
    juce::Slider compGainSlider;
    juce::Slider eqFrequencySlider;
    juce::Slider eqGainSlider;
    juce::Slider eq1FreqSlider;
    juce::Slider eq2FreqSlider;
    juce::Slider eq3FreqSlider;
    juce::Slider eq4FreqSlider;
    juce::Slider eq5FreqSlider;
    juce::Slider eq1GainSlider;
    juce::Slider eq2GainSlider;
    juce::Slider eq3GainSlider;
    juce::Slider eq4GainSlider;
    juce::Slider eq5GainSlider;
    juce::Slider airFreqSlider;
    juce::Slider airMixSlider;
    juce::Slider smartEqMixSlider;
    juce::Slider crushSlider;
    juce::Slider colorDriveSlider;
    juce::Slider parallelCompSlider;
    juce::Slider widenerSlider;
    juce::Slider wideRateSlider;
    juce::Slider spaceSlider;
    juce::Slider reverbMixSlider;
    juce::Slider reverbLengthSlider;
    juce::Slider reverbPredelaySlider;
    juce::Slider reverbHighCutSlider;
    juce::Slider reverbLowCutSlider;
    juce::Slider reverbDampHighSlider;
    juce::Slider reverbDampLowSlider;
    juce::Slider delayAmountSlider;
    juce::Slider delayLeftSlider;
    juce::Slider delayRightSlider;
    juce::Slider delayFeedbackSlider;

    std::vector<juce::Slider*> layer2Sliders;
    std::vector<juce::Label*> layer2Labels;
    std::vector<std::unique_ptr<juce::Label>> ownedLabels;
    std::vector<juce::Component*> mainViewComponents;
    std::vector<juce::Component*> layer2Components;
    std::array<int, 5> routeOrder {{ 0, 1, 2, 3, 4 }};
    std::array<std::unique_ptr<RouteDragHandle>, 5> routeDragHandles;
    juce::Array<SuperVoxAudioProcessor::UserPresetInfo> userPresetEntries;
    std::array<juce::String, 2> selectedUserPresetNameByMode;
    PendingPresetAction pendingPresetAction;
    bool hasPendingPresetAction = false;
    bool isDestroying = false;
    bool presetActionExecuting = false;
    bool presetMenuRebuildPending = false;
    bool localizedChoicesRebuildPending = false;
    bool controlsRefreshPending = false;
    bool repaintRefreshPending = false;
    supervox::ui::SuperVoxAssetSkin generatedAssetSkin;
    supervox::ui::PagedMotionRuntime generatedMotionRuntime;
    supervox::ui::GeneratedStaticSceneImages blueGeneratedStaticScene;
    supervox::ui::GeneratedStaticSceneImages goldGeneratedStaticScene;
    bool generatedStaticScenesReady = false;
    bool generatedStaticScenesPrepared = false;
    GeneratedStaticChromeThemeImages blueGeneratedStaticChrome;
    GeneratedStaticChromeThemeImages goldGeneratedStaticChrome;
    juce::Image generatedInputMeterTrack;
    juce::Image generatedOutputMeterTrack;
    bool generatedStaticChromeReady = false;
    bool generatedStaticChromePrepared = false;
    bool phase9Ui1Ready = false;
    std::optional<supervox::ui::SuperVoxAssetSkin::SpriteSpec> generatedGoSpriteSpec;
    std::array<juce::Image, 4> generatedGoSpritePages;
    bool generatedGoSpriteReady = false;
    bool generatedGoSpritePrepared = false;
    std::optional<supervox::ui::SuperVoxAssetSkin::SpriteSpec> generatedSpaceBlueSpriteSpec;
    std::optional<supervox::ui::SuperVoxAssetSkin::SpriteSpec> generatedSpaceGoldSpriteSpec;
    juce::Image generatedSpaceBlueAtlas;
    juce::Image generatedSpaceGoldAtlas;
    bool generatedSpaceSpritesReady = false;
    bool generatedSpaceSpritesPrepared = false;
    juce::Image bluePhase3SceneLayer;
    juce::Image goldPhase3SceneLayer;
    juce::Image bluePhase3ParticleLayer;
    juce::Image goldPhase3ParticleLayer;
    juce::Image bluePhase3OrbSparkleLayer;
    juce::Image goldPhase3OrbSparkleLayer;
    juce::Image bluePhase3Layer2GlassLayer;
    juce::Image goldPhase3Layer2GlassLayer;
    juce::Image blueUi2ModuleCardOverlay;
    juce::Image goldUi2ModuleCardOverlay;
    juce::Image ui2SpaceReadabilityOverlay;
    juce::Image blueUi2KnobCenterOverlay;
    juce::Image goldUi2KnobCenterOverlay;
    juce::Image blueUi2KnobRingOverlay;
    juce::Image goldUi2KnobRingOverlay;
    juce::Image ui2OutputKnobOverlay;
    int highlightedDropSlot = -1;
    bool suppressPresetCallbacks = false;
    int lastPresetSelectorId = 1;
    bool goOrbHovered = false;
    bool goOrbPressed = false;
    float goEnergyPhase = 0.0f;
    float goIdleBreath = 0.0f;
    float goHoverVisual = 0.0f;
    float goPressVisual = 0.0f;
#if SHOW_BLUEPRINT_OVERLAY
    std::array<juce::Image, static_cast<std::size_t>(BlueprintSlot::count)> blueprintImages;
#endif

    ComboBoxAttachment modeAttachment;
    ButtonAttachment beastAttachment;
    ButtonAttachment languageAttachment;
    SliderAttachment goAttachment;
    SliderAttachment spaceMiniAttachment;
    SliderAttachment inputGainAttachment;
    SliderAttachment outputGainAttachment;
    SliderAttachment advancedInputGainAttachment;
    SliderAttachment advancedOutputGainAttachment;
    ButtonAttachment globalMuteAttachment;
    ComboBoxAttachment delayModeAttachment;
    ComboBoxAttachment spaceRoutingAttachment;
    ComboBoxAttachment delayLeftDivisionAttachment;
    ComboBoxAttachment delayRightDivisionAttachment;
    ButtonAttachment eqEnableAttachment;
    ButtonAttachment compEnableAttachment;
    ButtonAttachment compSmartAttachment;
    ButtonAttachment eqSmartAttachment;
    ButtonAttachment airExciterAttachment;
    ButtonAttachment reverbSmartAttachment;
    ButtonAttachment delaySmartAttachment;
    ButtonAttachment delayBpmSyncAttachment;
    SliderAttachment compThresholdAttachment;
    SliderAttachment compRatioAttachment;
    SliderAttachment compAttackAttachment;
    SliderAttachment compReleaseAttachment;
    SliderAttachment compAttackHelperAttachment;
    SliderAttachment compReleaseHelperAttachment;
    SliderAttachment compGainAttachment;
    SliderAttachment eqFrequencyAttachment;
    SliderAttachment eqGainAttachment;
    SliderAttachment eq1FreqAttachment;
    SliderAttachment eq2FreqAttachment;
    SliderAttachment eq3FreqAttachment;
    SliderAttachment eq4FreqAttachment;
    SliderAttachment eq5FreqAttachment;
    SliderAttachment eq1GainAttachment;
    SliderAttachment eq2GainAttachment;
    SliderAttachment eq3GainAttachment;
    SliderAttachment eq4GainAttachment;
    SliderAttachment eq5GainAttachment;
    SliderAttachment airFreqAttachment;
    SliderAttachment airMixAttachment;
    SliderAttachment smartEqMixAttachment;
    SliderAttachment crushAttachment;
    SliderAttachment colorDriveAttachment;
    SliderAttachment parallelCompAttachment;
    SliderAttachment widenerAttachment;
    SliderAttachment wideRateAttachment;
    SliderAttachment spaceAttachment;
    SliderAttachment reverbMixAttachment;
    SliderAttachment reverbLengthAttachment;
    SliderAttachment reverbPredelayAttachment;
    SliderAttachment reverbHighCutAttachment;
    SliderAttachment reverbLowCutAttachment;
    SliderAttachment reverbDampHighAttachment;
    SliderAttachment reverbDampLowAttachment;
    SliderAttachment delayAmountAttachment;
    SliderAttachment delayLeftAttachment;
    SliderAttachment delayRightAttachment;
    SliderAttachment delayFeedbackAttachment;

    float visualPhase = 0.0f;
    float motionIdlePhase = 0.0f;
    float motionSlowPhase = 0.0f;
    float smoothedGo = 0.65f;
    float audioEnv = 0.0f;
    float peakEnv = 0.0f;
    float compGrDb = 0.0f;
    float displayedInputPeakDb = -60.0f;
    float displayedOutputPeakDb = -60.0f;
    int inputPeakHoldFrames = 0;
    int outputPeakHoldFrames = 0;
    bool meterDisplayInitialised = false;
    bool lastLanguageState = false;
    bool isAdvancedView = false;
    double lastTapMs = 0.0;
    float displayedTapBpm = 120.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SuperVoxAudioProcessorEditor)
};
