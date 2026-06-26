#include "TtsSettings.hpp"

#include "Mosaic/Extensions/ExtensionSettings.hpp"

namespace Mosaic
{
    TtsSettings& TtsSettings::get()
    {
        static TtsSettings s_instance;
        return s_instance;
    }

    String TtsSettings::getProvider() const
    {
        return ExtensionSettings::get<String>("provider");
    }

    void TtsSettings::setProvider(String const& providerName)
    {
        ExtensionSettings::set("provider", providerName);
        notifyChanged();
    }

    String TtsSettings::getLanguage() const
    {
        return ExtensionSettings::get<String>("language");
    }

    void TtsSettings::setLanguage(String const& languageTag)
    {
        ExtensionSettings::set("language", languageTag);
        notifyChanged();
    }

    String TtsSettings::getVoice() const
    {
        return ExtensionSettings::get<String>("voice");
    }

    void TtsSettings::setVoice(String const& voiceId)
    {
        ExtensionSettings::set("voice", voiceId);
        notifyChanged();
    }

    float TtsSettings::getSpeed() const
    {
        return ExtensionSettings::get<float>("speed");
    }

    void TtsSettings::setSpeed(float speed)
    {
        ExtensionSettings::set("speed", speed);
        notifyChanged();
    }

    float TtsSettings::getPitchSemitones() const
    {
        return ExtensionSettings::get<float>("pitch");
    }

    void TtsSettings::setPitchSemitones(float pitchSemitones)
    {
        ExtensionSettings::set("pitch", pitchSemitones);
        notifyChanged();
    }

    String TtsSettings::getStyle() const
    {
        return ExtensionSettings::get<String>("style");
    }

    void TtsSettings::setStyle(String const& styleId)
    {
        ExtensionSettings::set("style", styleId);
        notifyChanged();
    }

    size_t TtsSettings::addChangedCallback(TtsSettingsChangedCallback cb)
    {
        auto& cbs = TtsSettings::get().callbacks;
        cbs.append(std::move(cb));
        return cbs.getCount() - 1;
    }

    void TtsSettings::removeChangedCallback(size_t token)
    {
        auto& cbs = TtsSettings::get().callbacks;
        if (token < cbs.getCount())
        {
            cbs[token] = nullptr;
        }
    }

    void TtsSettings::notifyChanged() const
    {
        auto const& cbs = TtsSettings::get().callbacks;
        for (auto const& cb : cbs)
        {
            if (cb)
            {
                cb();
            }
        }
    }
}
