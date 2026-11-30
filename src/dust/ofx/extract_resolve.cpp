#include <windows.h>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
}

namespace {
void check(int result, const char* message) {
    if (result < 0)
        throw std::runtime_error(message);
}

std::string utf8(const wchar_t* path) {
    const auto size = WideCharToMultiByte(CP_UTF8, 0, path, -1, nullptr, 0, nullptr, nullptr);
    if (!size) throw std::runtime_error("Invalid source path.");
    std::string result(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, path, -1, result.data(), size, nullptr, nullptr);
    return result;
}

void extract(const wchar_t* input, const std::filesystem::path& output) {
    const auto path = utf8(input);
    AVFormatContext* opened = nullptr;
    check(avformat_open_input(&opened, path.c_str(), nullptr, nullptr), "Could not open the MOV.");
    const auto closeFormat = [](AVFormatContext* f) { avformat_close_input(&f); };
    const std::unique_ptr<AVFormatContext, decltype(closeFormat)> format(opened, closeFormat);
    check(avformat_find_stream_info(format.get(), nullptr), "Could not read the MOV's streams.");
    const AVCodec* codec = nullptr;
    const auto video = av_find_best_stream(format.get(), AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);
    check(video, "Could not find a video stream.");
    const auto* stream = format->streams[video];
    if (stream->codecpar->codec_id != AV_CODEC_ID_PRORES || stream->codecpar->width != 3840 ||
        stream->codecpar->height != 2160 || (stream->nb_frames && stream->nb_frames != 132))
        throw std::runtime_error("Select the original 4K, 132-frame LightBlack008.mov.");
    const auto closeCodec = [](AVCodecContext* c) { avcodec_free_context(&c); };
    std::unique_ptr<AVCodecContext, decltype(closeCodec)> decoder(avcodec_alloc_context3(codec), closeCodec);
    if (!decoder) throw std::runtime_error("Could not allocate the decoder.");
    check(avcodec_parameters_to_context(decoder.get(), stream->codecpar), "Could not configure the decoder.");
    decoder->thread_count = 4;
    check(avcodec_open2(decoder.get(), codec, nullptr), "Could not initialize ProRes decoding.");
    const auto closeFrame = [](AVFrame* f) { av_frame_free(&f); };
    const auto closePacket = [](AVPacket* p) { av_packet_free(&p); };
    const std::unique_ptr<AVFrame, decltype(closeFrame)> frame(av_frame_alloc(), closeFrame);
    const std::unique_ptr<AVPacket, decltype(closePacket)> packet(av_packet_alloc(), closePacket);
    if (!frame || !packet) throw std::runtime_error("Could not allocate the frame buffers.");

    std::ofstream file(output, std::ios::binary | std::ios::trunc);
    if (!file) throw std::runtime_error("Could not create the texture pack.");
    constexpr char magic[8] = "LBDUST1";
    constexpr std::array<unsigned, 4> spec{1440, 1440, 132, 3};
    file.write(magic, sizeof(magic));
    file.write(reinterpret_cast<const char*>(spec.data()), sizeof(spec));
    std::vector<unsigned char> rgb(1440u * 1440u * 3);
    std::unique_ptr<SwsContext, decltype(&sws_freeContext)> scaler(nullptr, sws_freeContext);
    int total = 0;
    const auto drain = [&] {
        int status = 0;
        while ((status = avcodec_receive_frame(decoder.get(), frame.get())) >= 0) {
            if (total >= 132 || frame->format != AV_PIX_FMT_YUV422P10LE)
                throw std::runtime_error("The MOV does not match the original LightBlack sample.");
            if (!scaler) {
                scaler.reset(sws_getContext(2160, 2160, AV_PIX_FMT_YUV422P10LE,
                    1440, 1440, AV_PIX_FMT_RGB24, SWS_LANCZOS, nullptr, nullptr, nullptr));
                if (!scaler) throw std::runtime_error("Could not initialize the resize.");
                // The original texture-pack build uses swscale's default matrix.
                const int* matrix = sws_getCoefficients(SWS_CS_DEFAULT);
                check(sws_setColorspaceDetails(scaler.get(), matrix, 0, matrix, 1, 0, 1 << 16, 1 << 16),
                    "Could not configure texture levels.");
            }
            const std::uint8_t* src[4] = {frame->data[0] + 1680, frame->data[1] + 840,
                                         frame->data[2] + 840, nullptr};
            std::uint8_t* dst[4] = {rgb.data(), nullptr, nullptr, nullptr};
            const int stride[4] = {1440 * 3, 0, 0, 0};
            if (sws_scale(scaler.get(), src, frame->linesize, 0, 2160, dst, stride) != 1440)
                throw std::runtime_error("Could not resize a texture frame.");
            file.write(reinterpret_cast<const char*>(rgb.data()), rgb.size());
            if (!file) throw std::runtime_error("Could not write a texture frame.");
            ++total;
        }
        if (status != AVERROR(EAGAIN) && status != AVERROR_EOF)
            check(status, "Could not decode a texture frame.");
    };
    while (av_read_frame(format.get(), packet.get()) >= 0) {
        if (packet->stream_index == video) {
            check(avcodec_send_packet(decoder.get(), packet.get()), "Could not submit a video frame.");
            drain();
        }
        av_packet_unref(packet.get());
    }
    check(avcodec_send_packet(decoder.get(), nullptr), "Could not finish decoding.");
    drain();
    if (total != 132) throw std::runtime_error("The sample should contain exactly 132 frames.");
    std::cout << "Prepared " << total << " texture frames.\n";
}
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 3) return 2;
    const std::filesystem::path output(argv[2]);
    try {
        extract(argv[1], output);
    } catch (const std::exception& error) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        std::cerr << error.what() << '\n';
        return 1;
    }
}
