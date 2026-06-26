#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <functional>

namespace Mosaic
{
    using TtsSettingsChangedCallback = std::function<void()>;

    class TtsSettings final
    {
    public:
        static TtsSettings& get();

        String getProvider() const;
        void setProvider(String const& providerName);

        String getLanguage() const;
        void setLanguage(String const& languageTag);

        String getVoice() const;
        void setVoice(String const& voiceId);

        float getSpeed() const;
        void setSpeed(float speed);

        float getPitchSemitones() const;
        void setPitchSemitones(float pitchSemitones);

        String getStyle() const;
        void setStyle(String const& styleId);

        size_t addChangedCallback(TtsSettingsChangedCallback cb);
        void removeChangedCallback(size_t token);

    private:
        Vector<TtsSettingsChangedCallback> callbacks;
        void notifyChanged() const;
    };
}
