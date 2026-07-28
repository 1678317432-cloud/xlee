#include "PluginProcessor.h"
#include "Parameters/SuperVoxParameters.h"

#include <cmath>
#include <fstream>
#include <iostream>
#include <numbers>
#include <sstream>

namespace
{
bool setPlainValue(juce::AudioProcessorValueTreeState& apvts,
                   const char* parameterId,
                   float plainValue)
{
    auto* parameter = apvts.getParameter(parameterId);
    if (parameter == nullptr)
        return false;
    parameter->setValueNotifyingHost(parameter->convertTo0to1(plainValue));
    return true;
}

float plainValue(const juce::AudioProcessorValueTreeState& apvts, const char* parameterId)
{
    if (auto* value = apvts.getRawParameterValue(parameterId))
        return value->load(std::memory_order_relaxed);
    return -999.0f;
}

bool close(float actual, float expected)
{
    return std::abs(actual - expected) <= 0.001f;
}

std::string readSource(const char* relativePath)
{
    std::ifstream input(std::string(SUPERVOX_SOURCE_DIR) + "/" + relativePath);
    std::ostringstream contents;
    contents << input.rdbuf();
    return contents.str();
}
}

int main()
{
    SuperVoxAudioProcessor processor;
    auto& apvts = processor.getApvts();
    auto pass = true;

    setPlainValue(apvts, supervox::params::GO_AMOUNT, 0.70f);
    const auto beforeGo = processor.captureUiCommandState();
    setPlainValue(apvts, supervox::params::GO_AMOUNT, 0.85f);
    processor.commitUiCommand("GO probe", beforeGo);
    const auto goCommitPass = processor.canUndoUiCommand()
        && close(plainValue(apvts, supervox::params::GO_AMOUNT), 0.85f);

    const auto undoPass = processor.undoUiCommand()
        && close(plainValue(apvts, supervox::params::GO_AMOUNT), 0.70f)
        && processor.canRedoUiCommand();
    const auto redoPass = processor.redoUiCommand()
        && close(plainValue(apvts, supervox::params::GO_AMOUNT), 0.85f);

    const auto spaceBefore = plainValue(apvts, supervox::params::SPACE_AMOUNT);
    const auto beforeSpace = processor.captureUiCommandState();
    setPlainValue(apvts, supervox::params::SPACE_AMOUNT, 0.42f);
    processor.commitUiCommand("Space probe", beforeSpace);
    const auto multiTransactionPass = processor.undoUiCommand()
        && close(plainValue(apvts, supervox::params::SPACE_AMOUNT), spaceBefore)
        && close(plainValue(apvts, supervox::params::GO_AMOUNT), 0.85f);

    const auto editorSource = readSource("Source/PluginEditor.cpp");
    const auto appSource = readSource("WebUI/src/App.tsx");
    const auto stylesSource = readSource("WebUI/src/styles.css");
    const auto nativeUndoPass =
        editorSource.find("processorRef.undoUiCommand()") != std::string::npos
        && editorSource.find("processorRef.redoUiCommand()") != std::string::npos
        && editorSource.find("\"canUndo\"") != std::string::npos
        && editorSource.find("\"canRedo\"") != std::string::npos;
    const auto noBrowserHistoryPass =
        appSource.find("window.history") == std::string::npos
        && appSource.find("undoHistory") == std::string::npos
        && appSource.find("redoHistory") == std::string::npos;
    const auto canvasPointerPass =
        stylesSource.find(".signature-canvas") != std::string::npos
        && stylesSource.find("pointer-events: none") != std::string::npos;
    const auto* bypassParameter = processor.getBypassParameter();
    const auto initialPowerPass = bypassParameter != nullptr && processor.isPowerEnabled();
    processor.setPowerEnabled(false, false);
    const auto powerOffPass = ! processor.isPowerEnabled()
        && bypassParameter != nullptr
        && bypassParameter->getValue() >= 0.5f;
    processor.setPowerEnabled(true, false);
    const auto powerOnPass = processor.isPowerEnabled()
        && bypassParameter != nullptr
        && bypassParameter->getValue() < 0.5f;
    const auto powerBridgePass =
        editorSource.find("\"powerSupported\", true") != std::string::npos
        && editorSource.find("processorRef.setPowerEnabled") != std::string::npos
        && editorSource.find("no_v2003_power_mapping") == std::string::npos;
    const auto bypassIdPass =
        static_cast<juce::uint32>(juce::String("MCzakz_").hashCode()) == 0x62797073u;

    constexpr auto sampleRate = 48000.0;
    constexpr auto blockSize = 64;
    processor.prepareToPlay(sampleRate, blockSize);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> block(2, blockSize);
    juce::AudioBuffer<float> dryReference(2, blockSize);
    auto phase = 0.0;
    auto maxBypassError = 0.0f;
    auto allFinite = true;

    processor.setPowerEnabled(false, false);
    for (int blockIndex = 0; blockIndex < 20; ++blockIndex)
    {
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto input = static_cast<float>(std::sin(phase) * 0.17);
            phase += 2.0 * std::numbers::pi * 997.0 / sampleRate;
            for (int channel = 0; channel < block.getNumChannels(); ++channel)
            {
                block.setSample(channel, sample, input);
                dryReference.setSample(channel, sample, input);
            }
        }
        processor.processBlock(block, midi);
        if (blockIndex >= 12)
        {
            for (int channel = 0; channel < block.getNumChannels(); ++channel)
            {
                for (int sample = 0; sample < blockSize; ++sample)
                {
                    const auto output = block.getSample(channel, sample);
                    allFinite = allFinite && std::isfinite(output);
                    maxBypassError = juce::jmax(
                        maxBypassError,
                        std::abs(output - dryReference.getSample(channel, sample)));
                }
            }
        }
    }
    const auto bypassAudioPass = allFinite && maxBypassError <= 1.0e-6f;

    juce::MemoryBlock savedState;
    processor.getStateInformation(savedState);
    processor.setPowerEnabled(true, false);
    processor.setStateInformation(savedState.getData(), static_cast<int>(savedState.getSize()));
    const auto bypassStateRestorePass = ! processor.isPowerEnabled();
    processor.setPowerEnabled(true, false);

    pass = goCommitPass
        && undoPass
        && redoPass
        && multiTransactionPass
        && nativeUndoPass
        && noBrowserHistoryPass
        && canvasPointerPass
        && initialPowerPass
        && powerOffPass
        && powerOnPass
        && powerBridgePass
        && bypassIdPass
        && bypassAudioPass
        && bypassStateRestorePass;

    std::cout << "go_transaction_pass=" << goCommitPass << '\n'
              << "undo_real_manager_pass=" << undoPass << '\n'
              << "redo_real_manager_pass=" << redoPass << '\n'
              << "multi_transaction_pass=" << multiTransactionPass << '\n'
              << "native_bridge_command_pass=" << nativeUndoPass << '\n'
              << "no_browser_history_pass=" << noBrowserHistoryPass << '\n'
              << "canvas_pointer_passthrough_pass=" << canvasPointerPass << '\n'
              << "power_initial_state_pass=" << initialPowerPass << '\n'
              << "power_off_state_pass=" << powerOffPass << '\n'
              << "power_on_state_pass=" << powerOnPass << '\n'
              << "power_native_bridge_pass=" << powerBridgePass << '\n'
              << "power_vst3_stable_id_pass=" << bypassIdPass << '\n'
              << "power_bypass_audio_pass=" << bypassAudioPass << '\n'
              << "power_bypass_max_error=" << maxBypassError << '\n'
              << "power_state_restore_pass=" << bypassStateRestorePass << '\n'
              << "power_real_mapping=JUCE_STANDARD_HOST_BYPASS\n"
              << "SUPERVOX_POWER_UNDO_REDO_BRIDGE="
              << (pass ? "PASS" : "FAIL") << '\n';
    return pass ? 0 : 1;
}
