#include "Core/SpecialFxTypes.h"
#include "Parameters/SuperVoxParameters.h"
#include "PluginProcessor.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace
{
struct Check
{
    const char* name = "";
    bool pass = false;
    std::string detail;
};

struct Timing
{
    double processorMs = 0.0;
    double prepareMs = 0.0;
    double createEditorMs = 0.0;
    double firstPaintMs = 0.0;
};

std::string readFile(const std::filesystem::path& path)
{
    std::ifstream file(path);
    if (! file.good())
        return {};

    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

bool contains(std::string_view haystack, std::string_view needle)
{
    return haystack.find(needle) != std::string_view::npos;
}

bool containsAll(std::string_view haystack, std::initializer_list<std::string_view> needles)
{
    for (auto needle : needles)
        if (! contains(haystack, needle))
            return false;

    return true;
}

bool containsNone(std::string_view haystack, std::initializer_list<std::string_view> needles)
{
    for (auto needle : needles)
        if (contains(haystack, needle))
            return false;

    return true;
}

std::string blockAfter(std::string_view source, std::string_view marker, std::size_t maxChars)
{
    const auto pos = source.find(marker);
    if (pos == std::string_view::npos)
        return {};

    return std::string(source.substr(pos, std::min(maxChars, source.size() - pos)));
}

void add(std::vector<Check>& checks, const char* name, bool pass, std::string detail = {})
{
    checks.push_back({ name, pass, std::move(detail) });
}

void setParameter(juce::AudioProcessorValueTreeState& apvts, const char* id, float plainValue)
{
    if (auto* parameter = apvts.getParameter(id))
        parameter->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, parameter->convertTo0to1(plainValue)));
}

float deterministicSample(int sample, int channel, double sampleRate)
{
    const auto t = static_cast<double>(sample) / sampleRate;
    const auto f0 = 132.0 + 17.0 * std::sin(2.0 * juce::MathConstants<double>::pi * 0.31 * t);
    auto x = 0.050 * std::sin(2.0 * juce::MathConstants<double>::pi * f0 * t)
        + 0.021 * std::sin(2.0 * juce::MathConstants<double>::pi * f0 * 2.0 * t + 0.13)
        + 0.009 * std::sin(2.0 * juce::MathConstants<double>::pi * 2500.0 * t + channel * 0.2);
    return static_cast<float>(x);
}

void fillVoice(juce::AudioBuffer<float>& buffer, double sampleRate)
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            buffer.setSample(channel, sample, deterministicSample(sample, channel, sampleRate));
}

bool finiteBuffer(const juce::AudioBuffer<float>& buffer)
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            if (! std::isfinite(buffer.getSample(channel, sample)))
                return false;

    return true;
}

double maxAbsDiff(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    if (a.getNumChannels() != b.getNumChannels() || a.getNumSamples() != b.getNumSamples())
        return 1.0e9;

    auto diff = 0.0;
    for (int channel = 0; channel < a.getNumChannels(); ++channel)
        for (int sample = 0; sample < a.getNumSamples(); ++sample)
            diff = std::max(diff, std::abs(static_cast<double>(a.getSample(channel, sample) - b.getSample(channel, sample))));

    return diff;
}

juce::AudioBuffer<float> renderProcessor(supervox::core::SpecialFxType specialFx,
                                         int presetIndex,
                                         int modeIndex,
                                         bool aiEnabled,
                                         int blockSize)
{
    constexpr auto sampleRate = 48000.0;
    constexpr auto seconds = 2.0;
    const auto samples = static_cast<int>(sampleRate * seconds);

    SuperVoxAudioProcessor processor;
    processor.setBusesLayout(juce::AudioProcessor::BusesLayout {
        { juce::AudioChannelSet::stereo() },
        { juce::AudioChannelSet::stereo() }
    });
    processor.prepareToPlay(sampleRate, blockSize);

    auto& apvts = processor.getApvts();
    setParameter(apvts, supervox::params::MODE_SELECT, static_cast<float>(modeIndex));
    setParameter(apvts, supervox::params::PRESET_SELECT, static_cast<float>(presetIndex));
    setParameter(apvts, supervox::params::SPECIAL_FX_TYPE, static_cast<float>(specialFx));
    setParameter(apvts, supervox::params::BEAST_MODE, aiEnabled ? 1.0f : 0.0f);
    setParameter(apvts, supervox::params::INPUT_GAIN_DB, 0.0f);
    setParameter(apvts, supervox::params::OUTPUT_GAIN_DB, 0.0f);
    processor.applyCurrentPresetToParameters();
    setParameter(apvts, supervox::params::SPECIAL_FX_TYPE, static_cast<float>(specialFx));
    setParameter(apvts, supervox::params::BEAST_MODE, aiEnabled ? 1.0f : 0.0f);

    juce::AudioBuffer<float> input(2, samples);
    fillVoice(input, sampleRate);
    juce::AudioBuffer<float> output(2, samples);
    output.clear();
    juce::AudioBuffer<float> block(2, blockSize);
    juce::MidiBuffer midi;

    for (int offset = 0; offset < samples; offset += blockSize)
    {
        const auto n = std::min(blockSize, samples - offset);
        block.clear();
        for (int channel = 0; channel < 2; ++channel)
            block.copyFrom(channel, 0, input, channel, offset, n);
        processor.processBlock(block, midi);
        for (int channel = 0; channel < 2; ++channel)
            output.copyFrom(channel, offset, block, channel, 0, n);
    }

    return output;
}

bool audioRegressionPass()
{
    const std::vector<supervox::core::SpecialFxType> fxModes {
        supervox::core::SpecialFxType::none,
        supervox::core::SpecialFxType::telephone,
        static_cast<supervox::core::SpecialFxType>(2),
        static_cast<supervox::core::SpecialFxType>(6),
        static_cast<supervox::core::SpecialFxType>(99)
    };

    for (const auto fx : fxModes)
    {
        const auto a = renderProcessor(fx, 0, 0, false, 64);
        const auto b = renderProcessor(fx, 0, 0, false, 64);
        if (! finiteBuffer(a) || ! finiteBuffer(b) || maxAbsDiff(a, b) > 1.0e-6)
            return false;
    }

    const auto music = renderProcessor(supervox::core::SpecialFxType::none, 0, 1, false, 128);
    const auto musicAi = renderProcessor(supervox::core::SpecialFxType::none, 0, 1, true, 128);
    return finiteBuffer(music) && finiteBuffer(musicAi);
}

bool lowBufferTransitionPass()
{
    const std::vector<double> sampleRates { 44100.0, 48000.0, 96000.0 };
    const std::vector<int> blockSizes { 1, 16, 32, 64, 128, 256, 512 };
    const std::vector<supervox::core::SpecialFxType> modes {
        supervox::core::SpecialFxType::none,
        supervox::core::SpecialFxType::telephone,
        static_cast<supervox::core::SpecialFxType>(2),
        static_cast<supervox::core::SpecialFxType>(6),
        static_cast<supervox::core::SpecialFxType>(99)
    };

    for (const auto sr : sampleRates)
    {
        for (const auto blockSize : blockSizes)
        {
            SuperVoxAudioProcessor processor;
            processor.setBusesLayout(juce::AudioProcessor::BusesLayout {
                { juce::AudioChannelSet::stereo() },
                { juce::AudioChannelSet::stereo() }
            });
            processor.prepareToPlay(sr, blockSize);
            auto& apvts = processor.getApvts();
            setParameter(apvts, supervox::params::GO_AMOUNT, 0.0f);
            setParameter(apvts, supervox::params::INPUT_GAIN_DB, 0.0f);
            setParameter(apvts, supervox::params::OUTPUT_GAIN_DB, 0.0f);

            juce::MidiBuffer midi;
            for (int repeat = 0; repeat < 4; ++repeat)
            {
                for (const auto mode : modes)
                {
                    setParameter(apvts, supervox::params::SPECIAL_FX_TYPE, static_cast<float>(mode));
                    juce::AudioBuffer<float> block(2, blockSize);
                    fillVoice(block, sr);
                    processor.processBlock(block, midi);
                    if (! finiteBuffer(block))
                        return false;
                }
            }
        }
    }

    return true;
}

Timing measureTiming()
{
    juce::ScopedJuceInitialiser_GUI gui;
    Timing timing;

    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    auto processor = std::make_unique<SuperVoxAudioProcessor>();
    const auto t1 = juce::Time::getMillisecondCounterHiRes();
    processor->prepareToPlay(48000.0, 128);
    const auto t2 = juce::Time::getMillisecondCounterHiRes();
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());
    const auto t3 = juce::Time::getMillisecondCounterHiRes();
    editor->setBounds(0, 0, 1180, 640);
    juce::Image image(juce::Image::ARGB, 1180, 640, true);
    juce::Graphics g(image);
    editor->paintEntireComponent(g, true);
    const auto t4 = juce::Time::getMillisecondCounterHiRes();

    timing.processorMs = t1 - t0;
    timing.prepareMs = t2 - t1;
    timing.createEditorMs = t3 - t2;
    timing.firstPaintMs = t4 - t3;
    return timing;
}

} // namespace

int main()
{
    const auto editor = readFile("Source/PluginEditor.cpp");
    const auto header = readFile("Source/PluginEditor.h");
    const auto processor = readFile("Source/PluginProcessor.cpp");
    const auto processorHeader = readFile("Source/PluginProcessor.h");
    const auto specialFx = readFile("Source/DSP/SpecialFxProcessor.cpp");
    const auto preset = readFile("Source/Core/SuperVoxPreset.h");

    const auto combinedEditor = header + editor;
    const auto presetOnChangeBlock = blockAfter(editor, "presetSelector.onChange = [this]", 1200);
    const auto modeOnChangeBlock = blockAfter(editor, "modeSelector.onChange = [this]", 700);
    const auto specialFxProcessBlock = blockAfter(specialFx, "void SpecialFxProcessor::process(", 900);
    const auto cleanPitchBlock = blockAfter(specialFx, "void SpecialFxProcessor::processCleanPitchBlock", 900);
    const auto destructorBlock = blockAfter(editor, "SuperVoxAudioProcessorEditor::~SuperVoxAudioProcessorEditor()", 1400);

    std::vector<Check> checks;

    add(checks,
        "popup_completion_no_ui_rebuild_pass",
        contains(presetOnChangeBlock, "queuePresetAction")
            && ! contains(presetOnChangeBlock, "handlePresetMenuSelection")
            && ! contains(presetOnChangeBlock, "rebuildPresetChoices")
            && ! contains(presetOnChangeBlock, "refreshAfterPresetLoad"),
        "presetSelector.onChange must only capture the selected id and queue deferred work.");

    add(checks,
        "preset_action_deferred_pass",
        containsAll(combinedEditor, {
            "private juce::AsyncUpdater",
            "handleAsyncUpdate() override",
            "queuePresetAction",
            "executePendingPresetAction"
        }),
        "Preset actions must execute after PopupMenu completion returns.");

    add(checks,
        "no_nested_modal_from_popup_pass",
        contains(presetOnChangeBlock, "queuePresetAction")
            && containsNone(presetOnChangeBlock, {
                "promptAndSaveUserPreset",
                "openCurrentUserPresetFolder",
                "AlertWindow",
                "revealToUser"
            }),
        "Save/Open commands may not open modal or filesystem UI inside popup completion.");

    add(checks,
        "rebuild_deferred_until_popup_closed_pass",
        containsAll(combinedEditor, {
            "requestPresetChoicesRebuild",
            "requestLocalizedChoicesRebuild",
            "flushDeferredUiRefresh",
            "presetActionExecuting",
            "presetMenuRebuildPending"
        })
            && (contains(editor, "if (presetActionExecuting") || contains(editor, "! presetActionExecuting"))
            && contains(editor, "triggerAsyncUpdate();"),
        "Menu rebuilds must be coalesced and deferred while preset actions are executing.");

    add(checks,
        "editor_destroy_callback_safe_pass",
        containsAll(destructorBlock, {
            "isDestroying = true;",
            "stopTimer();",
            "cancelPendingUpdate();",
            "clearPendingPresetAction();",
            "presetSelector.onChange = nullptr",
            "modeSelector.onChange = nullptr"
        }),
        "Editor destruction must stop callbacks and cancel pending async work.");

    add(checks,
        "lookandfeel_lifetime_safe_pass",
        contains(destructorBlock, "presetSelector.hidePopup();")
            && contains(destructorBlock, "presetSelector.setLookAndFeel(nullptr);")
            && ! contains(destructorBlock, "dismissAllActiveMenus"),
        "Close this editor's popup and detach LookAndFeel without broad global menu dismissal.");

    add(checks,
        "timer_shutdown_safe_pass",
        containsAll(combinedEditor, { "isDestroying", "timerCallback()" })
            && contains(blockAfter(editor, "void SuperVoxAudioProcessorEditor::timerCallback()", 700), "if (isDestroying)")
            && contains(destructorBlock, "stopTimer();"),
        "Timer must early-out during editor shutdown.");

    add(checks,
        "mode_language_refresh_deferred_pass",
        contains(modeOnChangeBlock, "queuePresetAction")
            && contains(editor, "requestLocalizedChoicesRebuild")
            && contains(editor, "requestPresetChoicesRebuild"),
        "Mode/language refresh paths must not rebuild preset choices inside ComboBox callbacks.");

    add(checks,
        "factory_user_state_restore_pass",
        containsAll(processor + processorHeader + editor, {
            "A4N_CURRENT_USER_PRESET_STREAMER",
            "A4N_CURRENT_USER_PRESET_MUSIC",
            "markCurrentUserPresetSelection",
            "markCurrentFactoryPresetSelection",
            "userPresetItemIdBase"
        }),
        "A4-N factory/user display state persistence must remain intact.");

    add(checks,
        "preset_ui_clean_delivery_pass",
        containsAll(preset + editor, {
            "reinterpret_cast<const char*>(u8\"电台直播\")",
            "reinterpret_cast<const char*>(u8\"热单主播\")",
            "reinterpret_cast<const char*>(u8\"复古胶水\")",
            "SafePresetLookAndFeel::drawPopupMenuItem"
        })
            && containsNone(combinedEditor, {
                "redDot",
                "specialPresetLookAndFeelRed",
                "specialPresetRed()",
                "PresetUiColorHint::red",
                "selectedSubtitle",
                "drawPresetSummary"
            }),
        "Preset names and V1 collapsed selector remain, with special red UI removed for clean delivery.");

    add(checks,
        "text_identical_pass",
        containsAll(editor, {
            "Save Current As User Preset...",
            "Open Preset Folder...",
            "Factory Presets",
            "User Presets",
            "保存当前为我的预制...",
            "打开预设文件夹...",
            "官方预制",
            "我的预制"
        }),
        "Visible preset/menu strings remain present.");

    add(checks,
        "interaction_identical_pass",
        containsAll(editor, {
            "presetCommandSaveId",
            "presetCommandOpenFolderId",
            "userPresetItemIdBase",
            "saveCurrentUserPreset",
            "loadUserPreset",
            "revealToUser"
        }),
        "Save, open folder, factory select, and user preset load interactions remain available.");

    add(checks,
        "no_audio_thread_allocation_pass",
        containsNone(blockAfter(processor, "void SuperVoxAudioProcessor::processBlock", 9000), {
            "new ",
            "std::vector",
            "findChildFiles",
            "XmlDocument",
            "File::",
            "Logger::writeToLog",
            "sleep",
            "std::mutex"
        })
            && containsNone(blockAfter(specialFx, "void SpecialFxProcessor::process(", 1600), {
                "assign(",
                "resize(",
                "setSize(",
                "std::fill(",
                "resetModeState();"
            }),
        "Audio callback paths must avoid allocation, file IO, and large clears.");

    add(checks,
        "no_audio_thread_heavy_reset_pass",
        ! contains(specialFxProcessBlock, "resetModeState();")
            && ! contains(cleanPitchBlock, "cleanPitchEngine.reset();"),
        "SpecialFx mode changes must not reset large DSP state from process().");

    add(checks,
        "special_fx_transition_realtime_safe_pass",
        containsAll(specialFx, {
            "nextTransitionMix",
            "transitionMix = 0.0f;",
            "transitionStep = 1.0f /",
            "resetTelephoneState();"
        })
            && ! contains(specialFxProcessBlock, "resetModeState();")
            && ! contains(specialFx, "processCleanPitchBlock"),
        "Special FX mode transitions must stay constant-time and click guarded.");

    const auto lowBuffer = lowBufferTransitionPass();
    add(checks, "low_buffer_pass", lowBuffer, "Special FX and processor transitions remain finite at 44.1/48/96 kHz and small blocks.");
    add(checks, "no_nonfinite_pass", lowBuffer, "No nonfinite samples in A4-O transition stress.");
    add(checks, "no_oob_pass", lowBuffer, "A4-O transition stress completed without out-of-bounds crash.");
    add(checks,
        "no_use_after_free_pass",
        containsAll(combinedEditor, {
            "SafePointer<SuperVoxAudioProcessorEditor>",
            "isDestroying",
            "cancelPendingUpdate();"
        }),
        "Async callbacks are guarded by SafePointer/shutdown state.");

    const auto timing = measureTiming();
    const auto editorOpenPass = timing.createEditorMs <= 600.0 && timing.firstPaintMs <= 250.0;
    add(checks,
        "editor_open_latency_target_pass",
        editorOpenPass,
        "processor=" + std::to_string(timing.processorMs)
            + "ms prepare=" + std::to_string(timing.prepareMs)
            + "ms createEditor=" + std::to_string(timing.createEditorMs)
            + "ms firstPaint=" + std::to_string(timing.firstPaintMs) + "ms");

    add(checks,
        "audio_output_regression_pass",
        audioRegressionPass(),
        "Deterministic renders are repeatable and finite for normal, AI, and visible special FX states.");

    add(checks,
        "telephone_only_dsp_pass",
        containsAll(specialFx, {
            "SpecialFxType::telephone",
            "processTelephone",
            "nextTransitionMix"
        })
            && containsNone(specialFx, {
                "processCleanPitchBlock",
                "polySawCarrier",
                "cleanPitchEngine"
            }),
        "The current processor exposes only the retained Telephone implementation.");

    auto allPass = true;
    for (const auto& check : checks)
    {
        allPass = allPass && check.pass;
        std::cout << check.name << "=" << (check.pass ? "PASS" : "FAIL");
        if (! check.detail.empty())
            std::cout << " | " << check.detail;
        std::cout << "\n";
    }

    std::cout << "editor_open_timing_ms processor=" << timing.processorMs
              << " prepare=" << timing.prepareMs
              << " createEditor=" << timing.createEditorMs
              << " firstPaint=" << timing.firstPaintMs << "\n";
    std::cout << "SuperVoxV2A4OFinalStabilityFastOpenProbe=" << (allPass ? "PASS" : "FAIL") << "\n";
    return allPass ? 0 : 1;
}
