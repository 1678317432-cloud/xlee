#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <cstdint>

namespace supervox::ui
{
enum class HostKind
{
    logicAU,
    standalone,
    obsSuperBridge,
    other,
};

struct HostRuntimeProfile
{
    HostKind hostKind = HostKind::other;
    juce::Rectangle<int> nativeEditorBounds;
    double devicePixelRatio = 1.0;
    double hostScaleFactor = 1.0;
    double measuredRefreshRate = 0.0;
    bool visible = false;
    bool focused = false;
    juce::String audioDeviceStatus;
    std::uintptr_t parentWindowHandle = 0;
    juce::BorderSize<int> safeAreaInsets;
    bool resizeCapability = false;
};

class HostRuntimeAdapter final
{
public:
    explicit HostRuntimeAdapter(juce::AudioProcessorEditor& editorIn)
        : editor(editorIn)
    {
        profile.hostKind = detectHostKind();
        refresh();
    }

    void refresh()
    {
        profile.nativeEditorBounds = editor.getBounds();
        profile.visible = editor.isShowing();
        profile.focused = editor.hasKeyboardFocus(true);
        profile.resizeCapability = editor.isResizable();

        if (auto* peer = editor.getPeer())
        {
            profile.hostScaleFactor = juce::jmax(0.25, static_cast<double>(peer->getPlatformScaleFactor()));
            profile.devicePixelRatio = profile.hostScaleFactor;
            profile.parentWindowHandle = reinterpret_cast<std::uintptr_t>(peer->getNativeHandle());
        }
    }

    [[nodiscard]] const HostRuntimeProfile& getProfile() const noexcept
    {
        return profile;
    }

    [[nodiscard]] juce::String hostKindName() const
    {
        switch (profile.hostKind)
        {
            case HostKind::logicAU: return "logic-au";
            case HostKind::standalone: return "standalone";
            case HostKind::obsSuperBridge: return "obs-superbridge";
            case HostKind::other: return "other";
        }
        return "other";
    }

    [[nodiscard]] bool supportsWebInitiatedResize() const noexcept
    {
        // Standalone and SuperBridge both expose a native top-level window;
        // keeping that window as the sole authority avoids resize feedback.
        return profile.hostKind != HostKind::standalone
            && profile.hostKind != HostKind::obsSuperBridge;
    }

    [[nodiscard]] juce::var toInitialisationData() const
    {
        auto* value = new juce::DynamicObject();
        value->setProperty("hostKind", hostKindName());
        value->setProperty("nativeEditorWidth", profile.nativeEditorBounds.getWidth());
        value->setProperty("nativeEditorHeight", profile.nativeEditorBounds.getHeight());
        value->setProperty("devicePixelRatio", profile.devicePixelRatio);
        value->setProperty("hostScaleFactor", profile.hostScaleFactor);
        value->setProperty("measuredRefreshRate", profile.measuredRefreshRate);
        value->setProperty("visible", profile.visible);
        value->setProperty("focused", profile.focused);
        value->setProperty("audioDeviceStatus", profile.audioDeviceStatus);
        value->setProperty("parentWindowHandle",
                           juce::String::toHexString(static_cast<juce::int64>(profile.parentWindowHandle)));
        value->setProperty("safeAreaTop", profile.safeAreaInsets.getTop());
        value->setProperty("safeAreaRight", profile.safeAreaInsets.getRight());
        value->setProperty("safeAreaBottom", profile.safeAreaInsets.getBottom());
        value->setProperty("safeAreaLeft", profile.safeAreaInsets.getLeft());
        value->setProperty("resizeCapability", profile.resizeCapability);
        return juce::var(value);
    }

private:
    static HostKind detectHostKind()
    {
        // The shared-code target defines every enabled format macro. Query the
        // wrapper and JUCE's host detector instead of compile-time format flags.
        if (juce::PluginHostType::getPluginLoadedAs()
                == juce::AudioProcessor::wrapperType_Standalone
            || juce::JUCEApplicationBase::isStandaloneApp())
            return HostKind::standalone;

        if (juce::PluginHostType {}.isLogic())
            return HostKind::logicAU;

        const auto executable = juce::File::getSpecialLocation(
            juce::File::currentExecutableFile).getFileNameWithoutExtension().toLowerCase();
        if (executable.contains("obs"))
            return HostKind::obsSuperBridge;
        if (executable.contains("logic") || executable.contains("auhostingservice"))
            return HostKind::logicAU;
        return HostKind::other;
    }

    juce::AudioProcessorEditor& editor;
    HostRuntimeProfile profile;
};
} // namespace supervox::ui
