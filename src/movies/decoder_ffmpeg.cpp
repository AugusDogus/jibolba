// Movies by FFmpeg's libavcodec. It is a shared library beside the program, which a player may replace (LGPL): only its public functions are used, and any build
// with the same main version and Bink will do.
#include "decoder.h"
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/channel_layout.h>
}
#include <stdio.h>
#include <string.h>

namespace {
struct FreeContext { void operator()(AVCodecContext* c) const { avcodec_free_context(&c); } };
struct FreePacket { void operator()(AVPacket* p) const { av_packet_free(&p); } };
struct FreeFrame { void operator()(AVFrame* f) const { av_frame_free(&f); } };
typedef std::unique_ptr<AVCodecContext, FreeContext> Context;

class FfmpegDecoder : public MovieDecoder {
public:
    bool Open(const MovieFormat& format)
    {
        packet.reset(av_packet_alloc());
        frame.reset(av_frame_alloc());
        shown.reset(av_frame_alloc());
        if (!packet || !frame || !shown) return false;
        AVCodecContext* c = New(video, AV_CODEC_ID_BINKVIDEO);
        if (!c) return false;
        c->width = format.width;
        c->height = format.height;
        memcpy(&c->codec_tag, format.signature, 4);
        const unsigned char flags[4] = { (unsigned char)format.flags, (unsigned char)(format.flags >> 8), (unsigned char)(format.flags >> 16), (unsigned char)(format.flags >> 24) };
        if (!Start(c, flags) || c->pix_fmt != AV_PIX_FMT_YUV420P) return false;
        if (!format.soundRate) return true;
        c = New(sound, format.soundIsDct ? AV_CODEC_ID_BINKAUDIO_DCT : AV_CODEC_ID_BINKAUDIO_RDFT);
        if (!c) return false;
        c->sample_rate = format.soundRate;
        av_channel_layout_default(&c->ch_layout, format.soundChannels);
        return Start(c, (const unsigned char*)format.signature);
    }

    bool DecodePicture(const unsigned char* data, size_t size, bool isKey, MoviePicture* picture) override
    {
        if (!Send(video.get(), data, size, isKey) || avcodec_receive_frame(video.get(), frame.get()) < 0) return false;
        std::swap(frame, shown);
        for (int i = 0; i < 3; i++) {
            picture->planes[i] = shown->data[i];
            picture->pitches[i] = shown->linesize[i];
        }
        return true;
    }

    bool DecodeSound(const unsigned char* data, size_t size, std::vector<float>* samples) override
    {
        if (!sound || !Send(sound.get(), data, size, true)) return false;
        int error;
        while ((error = avcodec_receive_frame(sound.get(), frame.get())) >= 0) {
            const int channels = sound->ch_layout.nb_channels, count = frame->nb_samples;
            const float* first = (const float*)frame->data[0];
            if (sound->sample_fmt == AV_SAMPLE_FMT_FLT) samples->insert(samples->end(), first, first + count * channels);
            else for (int i = 0; i < count; i++) for (int c = 0; c < channels; c++) samples->push_back(((const float*)frame->data[c])[i]);
        }
        return error == AVERROR(EAGAIN);
    }

private:
    Context video, sound;
    std::unique_ptr<AVPacket, FreePacket> packet;
    std::unique_ptr<AVFrame, FreeFrame> frame, shown;

    static AVCodecContext* New(Context& context, AVCodecID id)
    {
        const AVCodec* codec = avcodec_find_decoder(id);
        if (codec) context.reset(avcodec_alloc_context3(codec));
        return context.get();
    }
    // `extra`: the 4 bytes that FFmpeg's reader of the file would hand over.
    static bool Start(AVCodecContext* c, const unsigned char* extra)
    {
        c->extradata = (unsigned char*)av_mallocz(4 + AV_INPUT_BUFFER_PADDING_SIZE);
        if (!c->extradata) return false;
        memcpy(c->extradata, extra, 4);
        c->extradata_size = 4;
        c->thread_count = 1;
        return avcodec_open2(c, c->codec, 0) >= 0;
    }
    bool Send(AVCodecContext* c, const unsigned char* data, size_t size, bool isKey)
    {
        if (!size || av_new_packet(packet.get(), (int)size) < 0) return false;
        memcpy(packet->data, data, size);
        packet->flags = isKey ? AV_PKT_FLAG_KEY : 0;
        bool good = avcodec_send_packet(c, packet.get()) >= 0;
        av_packet_unref(packet.get());
        return good;
    }
};

std::unique_ptr<MovieDecoder> Make(const MovieFormat& format)
{
    std::unique_ptr<FfmpegDecoder> decoder(new FfmpegDecoder);
    if (!decoder->Open(format)) decoder.reset();
    return decoder;
}
}

MovieDecoderMaker MovieDecoder__Find()
{
    // The memory of its objects changes with the main version.
    unsigned found = avcodec_version() >> 16;
    if (found != LIBAVCODEC_VERSION_MAJOR) {
        fprintf(stderr, "The movies are left out: libavcodec has version %u, and the program was built for %d.\n", found, LIBAVCODEC_VERSION_MAJOR);
        return 0;
    }
    if (!avcodec_find_decoder(AV_CODEC_ID_BINKVIDEO) || !avcodec_find_decoder(AV_CODEC_ID_BINKAUDIO_DCT)) {
        fprintf(stderr, "The movies are left out: this libavcodec was built without Bink.\n");
        return 0;
    }
    av_log_set_level(AV_LOG_QUIET);         // bink.cpp says what is damaged
    return Make;
}
