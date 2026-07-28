#include "PluginProcessor.h"
#include "Core/SuperVoxPreset.h"
#include "Parameters/SuperVoxParameters.h"

#include <cmath>
#include <iomanip>
#include <iostream>

namespace
{
void setParameter(juce::AudioProcessorValueTreeState& apvts, const char* id, float value)
{
    if (auto* parameter = apvts.getParameter(id))
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

float getParameter(const juce::AudioProcessorValueTreeState& apvts, const char* id)
{
    if (auto* value = apvts.getRawParameterValue(id))
        return value->load(std::memory_order_relaxed);

    return 0.0f;
}

bool close(float actual, float expected, float tolerance = 0.003f)
{
    return std::abs(actual - expected) <= tolerance;
}
} // namespace

int main()
{
    SuperVoxAudioProcessor processor;
    auto& apvts = processor.getApvts();

    constexpr auto inputCalibrationDb = 3.3f;
    constexpr auto outputCalibrationDb = -2.7f;
    constexpr auto globalMute = 1.0f;
    setParameter(apvts, supervox::params::INPUT_GAIN_DB, inputCalibrationDb);
    setParameter(apvts, supervox::params::OUTPUT_GAIN_DB, outputCalibrationDb);
    setParameter(apvts, supervox::params::GLOBAL_INPUT_MUTE, globalMute);

    auto pass = true;
    auto visiblePresetCount = 0;
    std::cout << std::fixed << std::setprecision(4);
    std::cout << "preset_id,mode,go_expected,go_actual,space_expected,space_actual,"
                 "processing_expected,processing_actual,input_expected,input_actual,"
                 "output_expected,output_actual,mute_expected,mute_actual,result\n";

    for (const auto& folder : supervox::core::kPresetFolders)
    {
        const auto modeIndex = supervox::core::indexFromCategory(folder.category);
        processor.switchToMode(modeIndex);

        for (std::size_t presetIndex = 0; presetIndex < folder.presetCount; ++presetIndex)
        {
            const auto& preset = folder.presets[presetIndex];
            if (! preset.visibleInPresetMenu)
                continue;

            ++visiblePresetCount;
            setParameter(apvts,
                         supervox::params::PRESET_SELECT,
                         static_cast<float>(presetIndex));
            processor.applyCurrentPresetToParameters();

            const auto goActual = getParameter(apvts, supervox::params::GO_AMOUNT);
            const auto spaceActual = getParameter(apvts, supervox::params::SPACE_AMOUNT);
            const auto modeActual = getParameter(apvts, supervox::params::MODE_SELECT);
            const auto processingActual = getParameter(apvts, supervox::params::BEAST_MODE);
            const auto inputActual = getParameter(apvts, supervox::params::INPUT_GAIN_DB);
            const auto outputActual = getParameter(apvts, supervox::params::OUTPUT_GAIN_DB);
            const auto muteActual = getParameter(apvts, supervox::params::GLOBAL_INPUT_MUTE);
            const auto processingExpected = preset.parameters.beastMode ? 1.0f : 0.0f;

            const auto rowPass = close(goActual, preset.parameters.goAmount)
                && close(spaceActual, preset.parameters.spaceAmount)
                && close(modeActual, static_cast<float>(modeIndex))
                && close(processingActual, processingExpected)
                && close(inputActual, inputCalibrationDb)
                && close(outputActual, outputCalibrationDb)
                && close(muteActual, globalMute);
            pass = pass && rowPass;

            std::cout << preset.id << ","
                      << modeIndex << ","
                      << preset.parameters.goAmount << ","
                      << goActual << ","
                      << preset.parameters.spaceAmount << ","
                      << spaceActual << ","
                      << processingExpected << ","
                      << processingActual << ","
                      << inputCalibrationDb << ","
                      << inputActual << ","
                      << outputCalibrationDb << ","
                      << outputActual << ","
                      << globalMute << ","
                      << muteActual << ","
                      << (rowPass ? "PASS" : "FAIL") << "\n";
        }
    }

    std::cout << "visible_preset_count=" << visiblePresetCount << "\n";
    std::cout << "ui1_preset_value_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
