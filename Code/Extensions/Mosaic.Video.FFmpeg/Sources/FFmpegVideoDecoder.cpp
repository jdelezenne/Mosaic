#include "FFmpegVideoDecoder.hpp"

#include "Mosaic/Core/StringUtilities.hpp"

extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libavutil/samplefmt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

namespace Mosaic
{
    double FFmpegVideoDecoder::toSeconds(long long ts, AVRational timebase)
    {
        return (timebase.num != 0 && timebase.den != 0) ? (static_cast<double>(ts) * timebase.num / timebase.den) : 0.0;
    }

    FFmpegVideoDecoder::FFmpegVideoDecoder()
    {
    }

    FFmpegVideoDecoder::~FFmpegVideoDecoder()
    {
        close();
    }

    void FFmpegVideoDecoder::resetState()
    {
        if (packet)
        {
            av_packet_free(&packet);
            packet = nullptr;
        }

        if (frame)
        {
            av_frame_free(&frame);
            frame = nullptr;
        }

        if (aframe)
        {
            av_frame_free(&aframe);
            aframe = nullptr;
        }

        if (sws)
        {
            sws_freeContext(sws);
            sws = nullptr;
        }

        if (swr)
        {
            swr_free(&swr);
            swr = nullptr;
        }

        if (vdec)
        {
            avcodec_free_context(&vdec);
            vdec = nullptr;
        }

        if (adec)
        {
            avcodec_free_context(&adec);
            adec = nullptr;
        }

        if (fmt)
        {
            avformat_close_input(&fmt);
            fmt = nullptr;
        }
        videoStream = -1;
        audioStream = -1;
        reachedEOF = false;
        freePacketQueue(videoPktQueue);
        freePacketQueue(audioPktQueue);
    }

    void FFmpegVideoDecoder::close()
    {
        resetState();
        opened = false;
        currentPath.removeAll();
        info = {};
    }

    ErrorResult<Data::DecoderError> FFmpegVideoDecoder::decode()
    {
        close();
        auto& source = getSource();
        currentPath.removeAll();
        if (source.location.kind == Data::ResourceKind::File)
        {
            currentPath = std::get<Data::FileLocation>(source.location.value).absolutePath;
        }
        else if (source.location.kind == Data::ResourceKind::Url)
        {
            currentPath = std::get<Data::UrlLocation>(source.location.value).url;
        }

        if (currentPath.isEmpty())
        {
            return Data::DecoderError::InvalidData;
        }

        if (avformat_open_input(&fmt, currentPath.asPointer(), nullptr, nullptr) < 0)
        {
            resetState();
            return Data::DecoderError::InvalidData;
        }

        if (avformat_find_stream_info(fmt, nullptr) < 0)
        {
            resetState();
            return Data::DecoderError::InvalidData;
        }

        videoStream = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        audioStream = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
        if (videoStream < 0)
        {
            resetState();
            return Data::DecoderError::InvalidData;
        }

        AVStream* vstr = fmt->streams[videoStream];
        AVCodec const* vcodec = avcodec_find_decoder(vstr->codecpar->codec_id);
        if (!vcodec)
        {
            resetState();
            return Data::DecoderError::InvalidData;
        }
        vdec = avcodec_alloc_context3(vcodec);
        if (!vdec || avcodec_parameters_to_context(vdec, vstr->codecpar) < 0 || avcodec_open2(vdec, vcodec, nullptr) < 0)
        {
            resetState();
            return {};
        }

        if (audioStream >= 0)
        {
            AVStream* astr = fmt->streams[audioStream];
            AVCodec const* acodec = avcodec_find_decoder(astr->codecpar->codec_id);
            if (acodec)
            {
                adec = avcodec_alloc_context3(acodec);
                if (!adec || avcodec_parameters_to_context(adec, astr->codecpar) < 0 || avcodec_open2(adec, acodec, nullptr) < 0)
                {
                    if (adec)
                    {
                        avcodec_free_context(&adec);
                        adec = nullptr;
                    }
                    audioStream = -1;
                }
            }
        }

        frame = av_frame_alloc();
        aframe = av_frame_alloc();
        packet = av_packet_alloc();
        if (!frame || !packet || !aframe)
        {
            resetState();
            return {};
        }

        info.width = vdec->width;
        info.height = vdec->height;
        AVRational fr = vstr->avg_frame_rate.num ? vstr->avg_frame_rate : vstr->r_frame_rate;
        info.fps = (fr.den != 0) ? static_cast<double>(fr.num) / fr.den : 0.0;
        info.durationSec = (fmt->duration > 0) ? (fmt->duration / static_cast<double>(AV_TIME_BASE)) : 0.0;
        info.hasAudio = (audioStream >= 0);
        if (info.hasAudio && adec)
        {
            info.audioSampleRate = adec->sample_rate;
            info.audioChannels = adec->ch_layout.nb_channels > 0 ? adec->ch_layout.nb_channels : 0;
        }

        reachedEOF = false;
        opened = true;

        return makeSuccess<Data::DecoderError>();
    }

    bool FFmpegVideoDecoder::seek(double timeSec)
    {
        if (!opened || !fmt)
            return false;
        long long ts = static_cast<long long>(timeSec * AV_TIME_BASE);
        if (av_seek_frame(fmt, -1, ts, AVSEEK_FLAG_BACKWARD) < 0)
            return false;
        if (vdec)
            avcodec_flush_buffers(vdec);
        if (adec)
            avcodec_flush_buffers(adec);
        freePacketQueue(videoPktQueue);
        freePacketQueue(audioPktQueue);
        reachedEOF = false;
        return true;
    }

    bool FFmpegVideoDecoder::ensureSws(int srcW, int srcH, int srcPixFmt)
    {
        if (sws && swsW == srcW && swsH == srcH)
            return true;
        if (sws)
        {
            sws_freeContext(sws);
            sws = nullptr;
        }
        sws = sws_getContext(srcW, srcH, static_cast<AVPixelFormat>(srcPixFmt), srcW, srcH, AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
        if (sws)
        {
            swsW = srcW;
            swsH = srcH;
            return true;
        }
        return false;
    }

    void FFmpegVideoDecoder::freePacketQueue(Vector<AVPacket*>& q)
    {
        for (AVPacket* p : q)
        {
            if (p)
            {
                av_packet_free(&p);
            }
        }

        q.removeAll();
    }

    bool FFmpegVideoDecoder::readAndDistributePacket()
    {
        int ret = av_read_frame(fmt, packet);
        if (ret == AVERROR_EOF)
        {
            reachedEOF = true;
            return false;
        }

        if (ret < 0)
        {
            return false;
        }
        AVPacket* copy = av_packet_alloc();
        av_packet_ref(copy, packet);
        if (packet->stream_index == videoStream)
            videoPktQueue.append(copy);
        else if (packet->stream_index == audioStream)
            audioPktQueue.append(copy);
        else
            av_packet_free(&copy);
        av_packet_unref(packet);
        return true;
    }

    bool FFmpegVideoDecoder::readNextVideoFrame(Data::VideoFrame& outFrame)
    {
        if (!opened)
            return false;

        while (true)
        {
            if (!videoPktQueue.isEmpty())
            {
                AVPacket* vp = videoPktQueue.front();
                videoPktQueue.removeAt(videoPktQueue.begin());
                avcodec_send_packet(vdec, vp);
                av_packet_free(&vp);
            }
            else if (!readAndDistributePacket())
            {
                if (reachedEOF)
                    return false;
                return false;
            }

            int r = avcodec_receive_frame(vdec, frame);
            if (r == 0)
            {
                if (!ensureSws(frame->width, frame->height, frame->format))
                    return false;
                Data::ImageBuffer ib;
                ib.width = frame->width;
                ib.height = frame->height;
                ib.channels = 4;
                ib.format = Data::PixelFormat::RGBA8;
                ib.stride = frame->width * 4;
                ib.pixels.resize(static_cast<size_t>(frame->width) * static_cast<size_t>(frame->height) * 4);
                uint8* dstData[4] = {ib.pixels.asMutablePointer(), nullptr, nullptr, nullptr};
                int dstLinesize[4] = {ib.stride, 0, 0, 0};
                sws_scale(sws, frame->data, frame->linesize, 0, frame->height, dstData, dstLinesize);

                Data::Image img;
                Data::ImageFrame f;
                f.image = std::move(ib);
                img.frames.append(std::move(f));
                outFrame.image = std::move(img);
                double pts = (frame->best_effort_timestamp != AV_NOPTS_VALUE) ? toSeconds(frame->best_effort_timestamp, fmt->streams[videoStream]->time_base) : 0.0;
                outFrame.ptsSec = pts;
                return true;
            }
            else if (r == AVERROR(EAGAIN))
            {
            }
            else if (r == AVERROR_EOF)
            {
                return false;
            }
            else if (r < 0)
            {
                return false;
            }

            if (reachedEOF)
                return false;
        }
    }

    bool FFmpegVideoDecoder::readNextAudioChunk(Data::AudioChunk& outChunk, int maxFrames)
    {
        (void)maxFrames;
        if (!opened || audioStream < 0 || !adec)
            return false;

        while (true)
        {
            if (!audioPktQueue.isEmpty())
            {
                AVPacket* ap = audioPktQueue.front();
                audioPktQueue.removeAt(audioPktQueue.begin());
                avcodec_send_packet(adec, ap);
                av_packet_free(&ap);
                int r = avcodec_receive_frame(adec, aframe);
                if (r == 0)
                {
                    int inChannels = aframe->ch_layout.nb_channels > 0 ? aframe->ch_layout.nb_channels : adec->ch_layout.nb_channels;

                    if (!swr)
                    {
                        int ok = swr_alloc_set_opts2(&swr,
                                                     &adec->ch_layout,
                                                     AV_SAMPLE_FMT_FLT,
                                                     adec->sample_rate,
                                                     &aframe->ch_layout,
                                                     (AVSampleFormat)aframe->format,
                                                     aframe->sample_rate,
                                                     0,
                                                     nullptr);
                        if (ok < 0 || !swr || swr_init(swr) < 0)
                        {
                            return false;
                        }
                    }
                    int64 const delay = swr_get_delay(swr, aframe->sample_rate);
                    int const dstNbSamples = (int)av_rescale_rnd(delay + aframe->nb_samples, adec->sample_rate, aframe->sample_rate, AV_ROUND_UP);
                    Vector<float> out;
                    out.resize(static_cast<size_t>(dstNbSamples * inChannels));
                    uint8* outData[1] = {reinterpret_cast<uint8*>(out.asMutablePointer())};
                    int converted = swr_convert(swr, outData, dstNbSamples, (const uint8**)aframe->extended_data, aframe->nb_samples);

                    if (converted <= 0)
                    {
                        return false;
                    }

                    out.resize(static_cast<size_t>(converted * inChannels));
                    outChunk.samples = std::move(out);
                    outChunk.numChannels = inChannels;
                    outChunk.sampleRate = adec->sample_rate;
                    outChunk.ptsSec = (aframe->best_effort_timestamp != AV_NOPTS_VALUE) ? toSeconds(aframe->best_effort_timestamp, fmt->streams[audioStream]->time_base) : 0.0;
                    outChunk.durationSec = static_cast<double>(converted) / static_cast<double>(adec->sample_rate);
                    return true;
                }
                else if (r == AVERROR(EAGAIN))
                {
                    continue;
                }
                else
                {
                    return false;
                }
            }
            else if (!readAndDistributePacket())
            {
                return false;
            }
        }
    }
}
