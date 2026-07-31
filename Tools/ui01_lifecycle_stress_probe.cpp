#include "PluginProcessor.h"
#include "Parameters/SuperVoxParameters.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <mach/mach.h>
#include <memory>

namespace
{
std::uint64_t residentBytes() noexcept
{
    mach_task_basic_info_data_t info {};
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(),
                  MACH_TASK_BASIC_INFO,
                  reinterpret_cast<task_info_t>(&info),
                  &count) != KERN_SUCCESS)
        return 0;
    return static_cast<std::uint64_t>(info.resident_size);
}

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

void dispatchMessages()
{
    if (auto* manager = juce::MessageManager::getInstanceWithoutCreating())
        manager->runDispatchLoopUntil(1);
}

bool hasNativeResizeHandle(const juce::Component& component)
{
    for (int i = 0; i < component.getNumChildComponents(); ++i)
        if (dynamic_cast<const juce::ResizableCornerComponent*>(
                component.getChildComponent(i)) != nullptr)
            return true;

    return false;
}
}

int main()
{
    juce::ScopedJuceInitialiser_GUI initialiseGui;
    SuperVoxAudioProcessor processor;
    processor.prepareToPlay(48000.0, 64);

    auto& apvts = processor.getApvts();
    bool pass = true;
    bool editorDefaultSizePass = false;
    bool nativeResizeHandlePass = false;
    bool resizeLimitsPass = false;

    {
        auto warmEditor = std::unique_ptr<juce::AudioProcessorEditor>(processor.createEditor());
        pass = pass && warmEditor != nullptr;
        if (warmEditor != nullptr)
        {
            const auto* constrainer = warmEditor->getConstrainer();
            editorDefaultSizePass = warmEditor->getWidth() == 1180
                && warmEditor->getHeight() == 664;
            nativeResizeHandlePass = warmEditor->isResizable()
                && hasNativeResizeHandle(*warmEditor);
            resizeLimitsPass = constrainer != nullptr
                && constrainer->getMinimumWidth() == 860
                && constrainer->getMinimumHeight() == 484
                && constrainer->getMaximumWidth() == 1920
                && constrainer->getMaximumHeight() == 1080;
            pass = pass && editorDefaultSizePass
                && nativeResizeHandlePass
                && resizeLimitsPass;
        }
        dispatchMessages();
    }
    dispatchMessages();

    const auto memoryAfterWarmup = residentBytes();

    for (int iteration = 0; iteration < 500; ++iteration)
    {
        auto editor = std::unique_ptr<juce::AudioProcessorEditor>(processor.createEditor());
        if (editor == nullptr)
        {
            pass = false;
            break;
        }

        constexpr std::array<std::pair<int, int>, 4> sizes {{
            { 960, 540 }, { 1280, 720 }, { 1600, 900 }, { 1920, 1080 }
        }};
        const auto [width, height] = sizes[static_cast<std::size_t>(iteration) % sizes.size()];
        editor->setSize(width, height);
        editor->setVisible(true);
        dispatchMessages();
        editor->setVisible(false);
    }
    dispatchMessages();

    for (int iteration = 0; iteration < 500; ++iteration)
    {
        const auto phase = static_cast<float>(iteration % 101) / 100.0f;
        pass = setPlainValue(apvts, supervox::params::MODE_SELECT,
                             static_cast<float>(iteration & 1)) && pass;
        pass = setPlainValue(apvts, supervox::params::PRESET_SELECT,
                             static_cast<float>(iteration % 12)) && pass;
        pass = setPlainValue(apvts, supervox::params::LANGUAGE_CN,
                             static_cast<float>(iteration & 1)) && pass;
        pass = setPlainValue(apvts, supervox::params::GO_AMOUNT, phase) && pass;
        pass = setPlainValue(apvts, supervox::params::INPUT_GAIN_DB,
                             -12.0f + 24.0f * phase) && pass;
        pass = setPlainValue(apvts, supervox::params::OUTPUT_GAIN_DB,
                             12.0f - 24.0f * phase) && pass;
        pass = setPlainValue(apvts, supervox::params::GLOBAL_INPUT_MUTE,
                             static_cast<float>(iteration & 1)) && pass;
        pass = setPlainValue(apvts, supervox::params::REVERB_MIX, phase) && pass;
        dispatchMessages();
    }

    const auto memoryAtEnd = residentBytes();
    const auto memoryGrowth = memoryAtEnd > memoryAfterWarmup
        ? memoryAtEnd - memoryAfterWarmup
        : 0;
    constexpr std::uint64_t maxExpectedGrowth = 256ULL * 1024ULL * 1024ULL;
    const auto memoryPass = memoryGrowth <= maxExpectedGrowth;
    pass = pass && memoryPass;

    processor.releaseResources();

    std::cout << "editor_create_destroy_500_pass=" << (pass ? 1 : 0) << '\n'
              << "editor_default_size_pass=" << (editorDefaultSizePass ? 1 : 0) << '\n'
              << "native_resize_handle_pass=" << (nativeResizeHandlePass ? 1 : 0) << '\n'
              << "resize_limits_pass=" << (resizeLimitsPass ? 1 : 0) << '\n'
              << "parameter_switch_500_pass=" << (pass ? 1 : 0) << '\n'
              << "resize_matrix_pass=" << (pass ? 1 : 0) << '\n'
              << "memory_after_warmup_bytes=" << memoryAfterWarmup << '\n'
              << "memory_at_end_bytes=" << memoryAtEnd << '\n'
              << "memory_growth_bytes=" << memoryGrowth << '\n'
              << "memory_growth_pass=" << (memoryPass ? 1 : 0) << '\n'
              << "UI01_LIFECYCLE_STRESS=" << (pass ? "PASS" : "FAIL") << '\n';
    return pass ? 0 : 1;
}
