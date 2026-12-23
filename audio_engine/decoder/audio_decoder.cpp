#include "audio_decoder.h"
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/channel_layout.h>
#include <libswresample/swresample.h>
}
#include <memory>
#include <vector>

AudioBuffer AudioDecoder::decode(const std::string& path) {
    AudioBuffer buffer;
    AVFormatContext* fmt = nullptr;
    AVCodecContext* ctx = nullptr;
    SwrContext* swr = nullptr;
    AVPacket* pkt = nullptr;
    AVFrame* frame = nullptr;
    AVChannelLayout mono{};
    av_channel_layout_default(&mono, 1);
    auto cleanup = [&] {
        av_frame_free(&frame);
        av_packet_free(&pkt);
        swr_free(&swr);
        avcodec_free_context(&ctx);
        avformat_close_input(&fmt);
        av_channel_layout_uninit(&mono);
    };
    auto fail = [&]() { cleanup(); return AudioBuffer{}; };
    if (avformat_open_input(&fmt, path.c_str(), nullptr, nullptr) < 0 ||
        avformat_find_stream_info(fmt, nullptr) < 0) return fail();
    int stream = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
    if (stream < 0) return fail();
    auto* params = fmt->streams[stream]->codecpar;
    const AVCodec* codec = avcodec_find_decoder(params->codec_id);
    if (!codec || !(ctx = avcodec_alloc_context3(codec)) ||
        avcodec_parameters_to_context(ctx, params) < 0 ||
        avcodec_open2(ctx, codec, nullptr) < 0 || ctx->sample_rate <= 0) return fail();
    if (swr_alloc_set_opts2(&swr, &mono, AV_SAMPLE_FMT_FLT, 44100,
                            &ctx->ch_layout, ctx->sample_fmt, ctx->sample_rate, 0, nullptr) < 0 ||
        !swr || swr_init(swr) < 0) return fail();
    pkt = av_packet_alloc();
    frame = av_frame_alloc();
    if (!pkt || !frame) return fail();
    buffer.sampleRate = 44100;
    std::vector<float> converted;
    auto convert = [&](const uint8_t** input, int samples) {
        int capacity = swr_get_out_samples(swr, samples);
        if (capacity < 0) return -1;
        converted.resize(size_t(capacity) + 32);
        uint8_t* output[] = {reinterpret_cast<uint8_t*>(converted.data())};
        int n = swr_convert(swr, output, int(converted.size()), input, samples);
        if (n > 0) buffer.samples.insert(buffer.samples.end(), converted.begin(), converted.begin() + n);
        return n;
    };
    auto receive = [&]() {
        int status;
        while ((status = avcodec_receive_frame(ctx, frame)) >= 0) {
            if (convert(const_cast<const uint8_t**>(frame->extended_data), frame->nb_samples) < 0) return false;
        }
        return status == AVERROR(EAGAIN) || status == AVERROR_EOF;
    };
    int status;
    while ((status = av_read_frame(fmt, pkt)) >= 0) {
        if (pkt->stream_index == stream &&
            (avcodec_send_packet(ctx, pkt) < 0 || !receive())) return fail();
        av_packet_unref(pkt);
    }
    if (status != AVERROR_EOF || avcodec_send_packet(ctx, nullptr) < 0 || !receive()) return fail();
    int n;
    while ((n = convert(nullptr, 0)) > 0) {}
    if (n < 0) return fail();
    cleanup();
    return buffer;
}
