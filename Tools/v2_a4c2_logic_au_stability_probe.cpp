#include "Core/SpecialFxTypes.h"
#include "DSP/SpecialFxProcessor.h"
#include "Parameters/SuperVoxParameters.h"
#include "PluginProcessor.h"

#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
constexpr double kPi = 3.1415926535897932384626433832795;

std::string readFile(const char* path)
{
    std::ifstream in(path);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

void setParameter(juce::AudioProcessorValueTreeState& apvts, const char* id, float plainValue)
{
    if (auto* parameter = apvts.getParameter(id))
        parameter->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, parameter->convertTo0to1(plainValue)));
}

float deterministicNoise(int sample, int channel)
{
    auto x = static_cast<unsigned int>(sample * 1103515245u + channel * 12345u + 0x9e3779b9u);
    x ^= x >> 13;
    x *= 2246822519u;
    x ^= x >> 15;
    return (static_cast<float>(x & 0xffffu) / 32768.0f) - 1.0f;
}

void fillBuffer(juce::AudioBuffer<float>& buffer, double sampleRate, int seed)
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* data = buffer.getWritePointer(channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const auto t = static_cast<double>(sample + seed * 17) / sampleRate;
            const auto f0 = 120.0 + 35.0 * std::sin(2.0 * kPi * 0.73 * t + static_cast<double>(channel));
            const auto voice = 0.055 * std::sin(2.0 * kPi * f0 * t)
                + 0.024 * std::sin(2.0 * kPi * f0 * 2.0 * t)
                + 0.012 * std::sin(2.0 * kPi * 2600.0 * t);
            data[sample] = static_cast<float>(voice) + deterministicNoise(sample + seed * 313, channel) * 0.006f;
        }
    }
}

bool allFinite(const juce::AudioBuffer<float>& buffer)
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* data = buffer.getReadPointer(channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            if (! std::isfinite(data[sample]))
                return false;
    }

    return true;
}

bool sameBuffer(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, float tolerance = 1.0e-7f)
{
    if (a.getNumChannels() != b.getNumChannels() || a.getNumSamples() != b.getNumSamples())
        return false;

    for (int channel = 0; channel < a.getNumChannels(); ++channel)
    {
        const auto* ad = a.getReadPointer(channel);
        const auto* bd = b.getReadPointer(channel);
        for (int sample = 0; sample < a.getNumSamples(); ++sample)
            if (std::abs(ad[sample] - bd[sample]) > tolerance)
                return false;
    }

    return true;
}

bool runSpecialFxStress()
{
    const std::array<double, 3> sampleRates { 44100.0, 48000.0, 96000.0 };
    const std::array<int, 8> blockSizes { 0, 1, 16, 32, 64, 128, 512, 1024 };
    const std::array<int, 2> channelCounts { 1, 2 };
    const std::array<supervox::core::SpecialFxType, 9> modes {
        supervox::core::SpecialFxType::none,
        supervox::core::SpecialFxType::telephone,
        static_cast<supervox::core::SpecialFxType>(2),
        static_cast<supervox::core::SpecialFxType>(3),
        static_cast<supervox::core::SpecialFxType>(4),
        static_cast<supervox::core::SpecialFxType>(5),
        static_cast<supervox::core::SpecialFxType>(6),
        static_cast<supervox::core::SpecialFxType>(-7),
        static_cast<supervox::core::SpecialFxType>(99)
    };

    auto pass = true;
    for (const auto sampleRate : sampleRates)
    {
        for (const auto blockSize : blockSizes)
        {
            for (const auto channels : channelCounts)
            {
                supervox::dsp::SpecialFxProcessor fx;
                fx.prepare({ sampleRate, static_cast<juce::uint32>(std::max(1, blockSize)), static_cast<juce::uint32>(channels) });

                for (int repeat = 0; repeat < 5; ++repeat)
                {
                    for (const auto mode : modes)
                    {
                        juce::AudioBuffer<float> buffer(channels, blockSize);
                        fillBuffer(buffer, sampleRate, repeat + static_cast<int>(mode));
                        juce::AudioBuffer<float> before(buffer);
                        fx.process(buffer, mode);
                        pass = pass && allFinite(buffer);

                        const auto modeIndex = static_cast<int>(mode);
                        if (modeIndex < 0 || modeIndex > 6)
                            pass = pass && sameBuffer(buffer, before);
                    }
                }
            }
        }
    }

    return pass;
}

bool runProcessorStress()
{
    const std::array<double, 3> sampleRates { 44100.0, 48000.0, 96000.0 };
    const std::array<int, 8> blockSizes { 0, 1, 16, 32, 64, 128, 512, 1024 };
    const std::array<supervox::core::SpecialFxType, 7> modes {
        supervox::core::SpecialFxType::none,
        supervox::core::SpecialFxType::telephone,
        static_cast<supervox::core::SpecialFxType>(2),
        static_cast<supervox::core::SpecialFxType>(3),
        static_cast<supervox::core::SpecialFxType>(4),
        static_cast<supervox::core::SpecialFxType>(5),
        static_cast<supervox::core::SpecialFxType>(6)
    };

    const std::array<juce::AudioProcessor::BusesLayout, 3> layouts {
        juce::AudioProcessor::BusesLayout { { juce::AudioChannelSet::mono() }, { juce::AudioChannelSet::mono() } },
        juce::AudioProcessor::BusesLayout { { juce::AudioChannelSet::mono() }, { juce::AudioChannelSet::stereo() } },
        juce::AudioProcessor::BusesLayout { { juce::AudioChannelSet::stereo() }, { juce::AudioChannelSet::stereo() } }
    };

    auto pass = true;
    for (const auto& layout : layouts)
    {
        for (const auto sampleRate : sampleRates)
        {
            for (const auto blockSize : blockSizes)
            {
                SuperVoxAudioProcessor processor;
                pass = pass && processor.setBusesLayout(layout);
                processor.prepareToPlay(sampleRate, std::max(1, blockSize));
                pass = pass && processor.getLatencySamples() == 0;

                auto& apvts = processor.getApvts();
                setParameter(apvts, supervox::params::INPUT_GAIN_DB, 0.0f);
                setParameter(apvts, supervox::params::OUTPUT_GAIN_DB, 0.0f);
                setParameter(apvts, supervox::params::GO_AMOUNT, 0.0f);

                for (const auto mode : modes)
                {
                    setParameter(apvts, supervox::params::SPECIAL_FX_TYPE, static_cast<float>(mode));
                    const auto outputChannels = std::max(1, processor.getTotalNumOutputChannels());
                    juce::AudioBuffer<float> buffer(outputChannels, blockSize);
                    juce::MidiBuffer midi;
                    fillBuffer(buffer, sampleRate, static_cast<int>(mode) + blockSize);
                    processor.processBlock(buffer, midi);
                    pass = pass && allFinite(buffer);
                }

                processor.releaseResources();
                processor.prepareToPlay(sampleRate, std::max(1, blockSize));
                juce::AudioBuffer<float> buffer(std::max(1, processor.getTotalNumOutputChannels()), blockSize);
                juce::MidiBuffer midi;
                fillBuffer(buffer, sampleRate, blockSize + 77);
                processor.processBlock(buffer, midi);
                pass = pass && allFinite(buffer);
                pass = pass && processor.getLatencySamples() == 0;

                if (blockSize == 16)
                {
                    juce::AudioBuffer<float> oversizedBuffer(std::max(1, processor.getTotalNumOutputChannels()), 4096);
                    fillBuffer(oversizedBuffer, sampleRate, 4096);
                    processor.processBlock(oversizedBuffer, midi);
                    pass = pass && allFinite(oversizedBuffer);
                }
            }
        }
    }

    return pass;
}

bool runEditorOpenCloseStress()
{
    juce::ScopedJuceInitialiser_GUI gui;

    auto pass = true;
    for (int i = 0; i < 12; ++i)
    {
        SuperVoxAudioProcessor processor;
        processor.prepareToPlay(i % 2 == 0 ? 48000.0 : 44100.0, i % 3 == 0 ? 32 : 512);
        std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
        pass = pass && editor != nullptr;
        if (editor != nullptr)
        {
            editor->setBounds(0, 0, 1000, 700);
            editor->resized();
            editor.reset();
        }
        processor.releaseResources();
        juce::Thread::sleep(1);
    }

    return pass;
}
} // namespace

int main()
{
    const auto editorSource = readFile("Source/PluginEditor.cpp");
    const auto processorSource = readFile("Source/PluginProcessor.cpp");
    const auto specialFxSource = readFile("Source/DSP/SpecialFxProcessor.cpp");
    const auto realtimeStateSource = readFile("Source/DSP/RealtimeState.cpp");

    const auto presetPopupV1SyncPathPass = editorSource.find("PresetComboBox::showPopup()") == std::string::npos
        && editorSource.find("getRootMenu()") == std::string::npos
        && editorSource.find("PopupMenu::MenuItemIterator") == std::string::npos
        && editorSource.find("menu.showMenuAsync(options,") == std::string::npos
        && editorSource.find("popupRows") == std::string::npos
        && editorSource.find("presetSelector.addItem(getPresetDisplayText(preset), itemId);") != std::string::npos;
    const auto popupCloseOnDestruct = editorSource.find("presetSelector.hidePopup();") != std::string::npos
        && editorSource.find("modeSelector.hidePopup();") != std::string::npos
        && editorSource.find("dismissAllActiveMenus") == std::string::npos;
    const auto timerStopOnDestruct = editorSource.find("stopTimer();") != std::string::npos;
    const auto callbackClearOnDestruct = editorSource.find("presetSelector.onChange = nullptr") != std::string::npos
        && editorSource.find("modeSelector.onChange = nullptr") != std::string::npos
        && editorSource.find("advancedButton.onClick = nullptr") != std::string::npos;
    const auto modalSafePointerPass = editorSource.find("SafePointer<SuperVoxAudioProcessorEditor>") != std::string::npos;
    const auto redTextSafePass = editorSource.find("specialPresetLookAndFeelRed()") == std::string::npos
        && editorSource.find("juce::Colour(235, 75, 75)") == std::string::npos
        && editorSource.find("PresetUiColorHint::red") == std::string::npos
        && editorSource.find("juce::Colour::fromRGB(255, 72, 58)") == std::string::npos
        && editorSource.find("SafePresetLookAndFeel::positionComboBoxText") != std::string::npos
        && editorSource.find("SafePresetLookAndFeel::drawPopupMenuItem") != std::string::npos
        && editorSource.find("specialPresetRed()") == std::string::npos
        && editorSource.find("updatePresetSelectorTextColourForId") == std::string::npos
        && editorSource.find("presetSelector.setColour(juce::ComboBox::textColourId") == std::string::npos
        && editorSource.find("presetSelector.setColour(juce::Label::textColourId") == std::string::npos
        && editorSource.find("specialPrefix") == std::string::npos
        && editorSource.find("0xffff5b63") == std::string::npos
        && editorSource.find("\xF0\x9F\x94\xB4") == std::string::npos;
    const auto meterClampPass = processorSource.find("const auto meterChannels = juce::jlimit(0, bufferChannels, outputChannels)") != std::string::npos;
    const auto specialFxClampPass = specialFxSource.find("type == core::SpecialFxType::telephone") != std::string::npos
        && specialFxSource.find("processTelephoneMonoSample") != std::string::npos
        && specialFxSource.find("processCleanPitchBlock") == std::string::npos
        && realtimeStateSource.find("loadSpecialFxType") != std::string::npos
        && realtimeStateSource.find("index == static_cast<int>(core::SpecialFxType::telephone)") != std::string::npos;

    const auto specialFxStressPass = runSpecialFxStress();
    const auto processorStressPass = runProcessorStress();
    const auto editorOpenClosePass = runEditorOpenCloseStress();

    std::cout << "preset_popup_v1_sync_path_pass=" << presetPopupV1SyncPathPass << "\n";
    std::cout << "popup_local_close_on_destruct=" << popupCloseOnDestruct << "\n";
    std::cout << "timer_stop_on_destruct=" << timerStopOnDestruct << "\n";
    std::cout << "callback_clear_on_destruct=" << callbackClearOnDestruct << "\n";
    std::cout << "modal_safe_pointer_pass=" << modalSafePointerPass << "\n";
    std::cout << "red_text_safe_pass=" << redTextSafePass << "\n";
    std::cout << "meter_channel_clamp_pass=" << meterClampPass << "\n";
    std::cout << "special_fx_clamp_pass=" << specialFxClampPass << "\n";
    std::cout << "special_fx_stress_pass=" << specialFxStressPass << "\n";
    std::cout << "processor_stress_pass=" << processorStressPass << "\n";
    std::cout << "editor_open_close_pass=" << editorOpenClosePass << "\n";

    const auto pass = presetPopupV1SyncPathPass
        && popupCloseOnDestruct
        && timerStopOnDestruct
        && callbackClearOnDestruct
        && modalSafePointerPass
        && redTextSafePass
        && meterClampPass
        && specialFxClampPass
        && specialFxStressPass
        && processorStressPass
        && editorOpenClosePass;

    std::cout << "v2_a4c2_logic_au_stability_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
