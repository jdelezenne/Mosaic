#include "MacTtsProvider.hpp"

#import <AppKit/AppKit.h>
#import <AVFoundation/AVFoundation.h>

namespace Mosaic
{ 
    MOSAIC_REGISTER_TYPE_INFO(MacTtsProvider)
}

@interface MacTTSDelegate : NSObject <AVSpeechSynthesizerDelegate>
@property (nonatomic, copy) void (^completionBlock)(void);
@end

@implementation MacTTSDelegate
- (void)speechSynthesizer:(AVSpeechSynthesizer *)synthesizer didFinishSpeechUtterance:(AVSpeechUtterance *)utterance
{
    if (self.completionBlock)
    {
        self.completionBlock();
    }
}

- (void)speechSynthesizer:(AVSpeechSynthesizer *)synthesizer didCancelSpeechUtterance:(AVSpeechUtterance *)utterance
{
    if (self.completionBlock)
    {
        self.completionBlock();
    }
}
@end

namespace Mosaic
{
    Vector<String> MacTtsProvider::getAvailableVoices() const
    {
        Vector<String> out;
        @autoreleasepool
        {
            NSArray<AVSpeechSynthesisVoice*>* voices = [AVSpeechSynthesisVoice speechVoices];

            for (AVSpeechSynthesisVoice* v in voices)
            {
                if (v.identifier != nil)
                {
                    out.emplaceLast([[v identifier] UTF8String]);
                }
            }
        }
        return out;
    }

    String MacTtsProvider::getVoiceLanguage(String const& voiceIdentifier) const
    {
        @autoreleasepool
        {
            if (voiceIdentifier.isEmpty())
            {
                return String();
            }

            NSString* vid = [NSString stringWithUTF8String:voiceIdentifier.asPointer()];
            AVSpeechSynthesisVoice* voice = [AVSpeechSynthesisVoice voiceWithIdentifier:vid];

            if (voice && voice.language)
            {
                return String([[voice language] UTF8String]);
            }

            return String();
        }
    }

    String MacTtsProvider::getVoiceDisplayName(String const& voiceIdentifier) const
    {
        @autoreleasepool
        {
            if (voiceIdentifier.isEmpty())
            {
                return String("Default");
            }

            NSString* vid = [NSString stringWithUTF8String:voiceIdentifier.asPointer()];
            AVSpeechSynthesisVoice* voice = [AVSpeechSynthesisVoice voiceWithIdentifier:vid];

            if (voice && voice.name)
            {
                return String([[voice name] UTF8String]);
            }

            return voiceIdentifier;
        }
    }

    Vector<String> MacTtsProvider::getAvailableStyles(String const& language, String const& voiceIdentifier) const
    {
        (void)language;
        (void)voiceIdentifier;
        // AVFoundation does not expose style variants per voice. Return a single Default.
        return {"Default"};
    }

    bool MacTtsProvider::getVoiceInfo(String const& voiceIdentifier, TtsVoiceInfo& outInfo) const
    {
        @autoreleasepool
        {
            outInfo.identifier = voiceIdentifier;
            outInfo.name = getVoiceDisplayName(voiceIdentifier);
            outInfo.language = getVoiceLanguage(voiceIdentifier);
            outInfo.gender = TtsVoiceGender::Unknown;
            outInfo.quality = TtsVoiceQuality::Default;

            if (!voiceIdentifier.isEmpty())
            {
                NSString* vid = [NSString stringWithUTF8String:voiceIdentifier.asPointer()];
                AVSpeechSynthesisVoice* voice = [AVSpeechSynthesisVoice voiceWithIdentifier:vid];

                if (voice)
                {
                    if ([voice respondsToSelector:@selector(gender)])
                    {
                        AVSpeechSynthesisVoiceGender g = (AVSpeechSynthesisVoiceGender)[voice gender];
                        if (g == AVSpeechSynthesisVoiceGenderMale) outInfo.gender = TtsVoiceGender::Male;
                        else if (g == AVSpeechSynthesisVoiceGenderFemale) outInfo.gender = TtsVoiceGender::Female;
                    }

                    if ([voice respondsToSelector:@selector(quality)])
                    {
                        AVSpeechSynthesisVoiceQuality q = (AVSpeechSynthesisVoiceQuality)[voice quality];
                        if (q == AVSpeechSynthesisVoiceQualityEnhanced) outInfo.quality = TtsVoiceQuality::Enhanced;
                        else if (q == AVSpeechSynthesisVoiceQualityPremium) outInfo.quality = TtsVoiceQuality::Premium;
                    }

                    return true;
                }
            }

            return false;
        }
    }

    Vector<String> MacTtsProvider::getSupportedLanguages() const
    {
        Vector<String> langs;
        @autoreleasepool
        {
            NSMutableSet<NSString*>* uniq = [NSMutableSet set];
            NSArray<AVSpeechSynthesisVoice*>* voices = [AVSpeechSynthesisVoice speechVoices];

            for (AVSpeechSynthesisVoice* v in voices)
            {
                if (v.language)
                {
                    [uniq addObject:v.language];
                }
            }
        }

        return langs;
    }

    void MacTtsProvider::finalize()
    {
        stopPlay();

        if (synthRef != nullptr)
        {
            CFBridgingRelease(synthRef);
            synthRef = nullptr;
        }

        if (delegateRef != nullptr)
        {
            CFBridgingRelease(delegateRef);
            delegateRef = nullptr;
        }
    }

    bool MacTtsProvider::synthesizeToPCM(String const& text, TtsSynthesisParameters const& parameters, TtsAudioPcm& outPCM)
    {
        __block Vector<float> samples;
        __block int sr = 0;
        __block int ch = 0;

        @autoreleasepool
        {
            AVSpeechSynthesizer* synth = [[AVSpeechSynthesizer alloc] init];
            if (!synth)
            {
                return false;
            }

            NSString* nsText = [NSString stringWithUTF8String:text.asPointer()];
            AVSpeechUtterance* utt = [AVSpeechUtterance speechUtteranceWithString:nsText];

            if (!parameters.voice.isEmpty())
            {
                NSString* voiceId = [NSString stringWithUTF8String:parameters.voice.asPointer()];
                AVSpeechSynthesisVoice* voice = [AVSpeechSynthesisVoice voiceWithIdentifier:voiceId];

                if (voice)
                {
                    utt.voice = voice;
                }
            }

            if (!parameters.language.isEmpty() && !utt.voice)
            {
                NSString* lang = [NSString stringWithUTF8String:parameters.language.asPointer()];
                AVSpeechSynthesisVoice* voice = [AVSpeechSynthesisVoice voiceWithLanguage:lang];

                if (voice)
                {
                    utt.voice = voice;
                }
            }

            float rate = parameters.speakingRate;
            if (rate < 0.2f)
                rate = 0.2f;
            else if (rate > 2.0f)
                rate = 2.0f;

            float pitch = 1.0f + (parameters.pitchShiftSemiTones / 24.0f);
            if (pitch < 0.5f)
                pitch = 0.5f;
            else if (pitch > 2.0f)
                pitch = 2.0f;

            utt.rate = AVSpeechUtteranceDefaultSpeechRate * rate;
            utt.pitchMultiplier = pitch;

            dispatch_semaphore_t sema = dispatch_semaphore_create(0);
            [synth writeUtterance:utt toBufferCallback:^(AVAudioBuffer * _Nonnull audioBuffer) {
                if (![audioBuffer isKindOfClass:[AVAudioPCMBuffer class]])
                {
                        return;
                }

                AVAudioPCMBuffer* pcm = (AVAudioPCMBuffer*)audioBuffer;
                if (pcm.frameLength == 0)
                {
                    dispatch_semaphore_signal(sema);
                    return;
                }

                AVAudioFormat* fmt = pcm.format;
                if (sr == 0)
                {
                    sr = (int)fmt.sampleRate;
                    ch = (int)fmt.channelCount;
                }

                float const* const* data = pcm.floatChannelData;
                if (data == nullptr)
                {
                        return;
                }

                size_t frames = (size_t)pcm.frameLength;
                samples.reserve(samples.getCount() + frames * (size_t)ch);
                for (size_t i = 0; i < frames; ++i)
                {
                    for (int c = 0; c < ch; ++c)
                    {
                        samples.append(data[c][i]);
                    }
                }
            }];

            dispatch_semaphore_wait(sema, DISPATCH_TIME_FOREVER);
        }

        outPCM.samples = std::move(samples);
        outPCM.sampleRate = sr;
        outPCM.numChannels = ch;
        outPCM.numFrames = (int)(outPCM.samples.getCount() / (size_t)std::max(1, ch));
        return outPCM.getIsValid();
    }

    bool MacTtsProvider::play(String const& text, TtsSynthesisParameters const& parameters)
    {
        @autoreleasepool
        {
            // Keep synthesizer alive on the provider instance so it isn't deallocated immediately
            AVSpeechSynthesizer* synth = (__bridge AVSpeechSynthesizer*)synthRef;

            if (synth == nil)
            {
                synth = [[AVSpeechSynthesizer alloc] init];
                synthRef = (__bridge_retained void*)synth; // retain to outlive the scope
            }

            // Set up delegate for completion detection
            MacTTSDelegate* delegate = (__bridge MacTTSDelegate*)delegateRef;

            if (delegate == nil)
            {
                delegate = [[MacTTSDelegate alloc] init];
                delegateRef = (__bridge_retained void*)delegate; // retain to outlive the scope
            }

            // Set up completion callback
            if (completionCallback)
            {
                delegate.completionBlock = ^{
                    completionCallback();
                };
            }

            synth.delegate = delegate;

            NSString* nsText = [NSString stringWithUTF8String:text.asPointer()];
            AVSpeechUtterance* utt = [AVSpeechUtterance speechUtteranceWithString:nsText];

            if (!parameters.voice.isEmpty())
            {
                NSString* voiceId = [NSString stringWithUTF8String:parameters.voice.asPointer()];
                AVSpeechSynthesisVoice* voice = [AVSpeechSynthesisVoice voiceWithIdentifier:voiceId];
                if (voice) utt.voice = voice;
            }

            if (!parameters.language.isEmpty() && !utt.voice)
            {
                NSString* lang = [NSString stringWithUTF8String:parameters.language.asPointer()];
                AVSpeechSynthesisVoice* voice = [AVSpeechSynthesisVoice voiceWithLanguage:lang];
                if (voice) utt.voice = voice;
            }

            // speakingRate maps roughly: 1.0 ~ default, clamp per AVSpeechUtterance API range
            float rate = parameters.speakingRate;
            if (rate < 0.2f)
                rate = 0.2f;
            else if (rate > 2.0f)
                rate = 2.0f;

            utt.rate = AVSpeechUtteranceDefaultSpeechRate * rate;

            // AVSpeechUtterance pitch is 0.5..2.0; map semitones +/-12 to 0.5..2.0 roughly
            float pitch = 1.0f + (parameters.pitchShiftSemiTones / 24.0f);
            if (pitch < 0.5f)
                pitch = 0.5f;
            else if (pitch > 2.0f)
                pitch = 2.0f;

            utt.pitchMultiplier = pitch;
            [synth speakUtterance:utt];
            return true;
        }
    }

    void MacTtsProvider::stopPlay()
    {
        @autoreleasepool
        {
            AVSpeechSynthesizer* synth = (__bridge AVSpeechSynthesizer*)synthRef;

            if (synth != nil)
            {
                [synth stopSpeakingAtBoundary:AVSpeechBoundaryImmediate];
            }

            // Clear the completion callback when stopping
            MacTTSDelegate* delegate = (__bridge MacTTSDelegate*)delegateRef;
            if (delegate != nil)
            {
                delegate.completionBlock = nil;
            }
        }
    }

    bool MacTtsProvider::isPlaying() const
    {
        @autoreleasepool
        {
            AVSpeechSynthesizer* synth = (__bridge AVSpeechSynthesizer*)synthRef;

            if (synth != nil)
            {
                return [synth isSpeaking];
            }

            return false;
        }
    }
}
