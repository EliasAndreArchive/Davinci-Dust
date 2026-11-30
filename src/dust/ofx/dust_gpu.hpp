#pragma once

#include "opencl_api.hpp"
#include "assets.hpp"
#include "generated.hpp"
#include <type_traits>

namespace lightBlack {

class DustGpu {
    using Api = filmGate::OpenClApi;
    using Layout = filmGate::BufferLayout;
    using Texture = std::shared_ptr<std::remove_pointer_t<Api::Buffer>>;
    struct CachedTexture {
        Api::Context context;
        int index;
        Texture buffer;
    };
    std::mutex mutex;
    std::map<std::pair<Api::Context, Api::Device>, Api::Program> programs;
    std::list<CachedTexture> textures;

    Api::Program program(Api::Context context, Api::Device device) {
        const auto& api = Api::get();
        const auto key = std::make_pair(context, device);
        const std::lock_guard lock(mutex);
        const auto position = programs.find(key);
        if (position != programs.end())
            return position->second;
        const char* source = dustOpenClSource;
        int error = 0;
        const auto compiled = api.createProgram(context, 1, &source, nullptr, &error);
        if (error || !compiled)
            return nullptr;
        if (api.buildProgram(compiled, 1, &device, "-cl-std=CL1.2", nullptr, nullptr)) {
            api.releaseProgram(compiled);
            return nullptr;
        }
        programs.emplace(key, compiled);
        return compiled;
    }

    Texture texture(Api::Context context, int index, const std::uint8_t* pixels, int channels) {
        const std::lock_guard lock(mutex);
        const auto found = std::find_if(textures.begin(), textures.end(), [&](const auto& cached) {
            return cached.context == context && cached.index == index;
        });
        if (found != textures.end()) {
            textures.splice(textures.begin(), textures, found);
            return textures.front().buffer;
        }
        constexpr unsigned long long readOnly = 1ULL << 2;
        constexpr unsigned long long copyFromHost = 1ULL << 5;
        const auto& api = Api::get();
        int error = 0;
        const auto buffer = api.createBuffer(context, readOnly | copyFromHost,
            index >= 0 ? texturePixels * channels : 1, const_cast<std::uint8_t*>(pixels), &error);
        if (!buffer)
            return {};
        Texture owner(buffer, [release = api.releaseBuffer](Api::Buffer value) { release(value); });
        if (error)
            return {};
        textures.push_front({context, index, owner});
        if (textures.size() > 8)
            textures.pop_back();
        return owner;
    }

public:
    ~DustGpu() {
        const auto& api = Api::get();
        for (const auto& entry : programs)
            api.releaseProgram(entry.second);
    }

    bool render(void* commandQueue, void* input, void* output, int index, const std::uint8_t* pixels,
                const LightBlackDustParams& p, const Layout& in, const Layout& out, int x, int y) {
        const auto& api = Api::get();
        const auto queue = static_cast<Api::Queue>(commandQueue);
        if (!api.available() || !queue || !input || !output)
            return false;
        Api::Context context = nullptr;
        Api::Device device = nullptr;
        if (api.queueInfo(queue, api.QueueContext, sizeof(context), &context, nullptr) ||
            api.queueInfo(queue, api.QueueDevice, sizeof(device), &device, nullptr))
            return false;
        const auto compiled = program(context, device);
        if (!compiled)
            return false;
        int error = 0;
        const auto kernel = api.createKernel(compiled, "LightBlackOfx", &error);
        if (error || !kernel)
            return false;

        const auto held = texture(context, index, pixels, p.textureChannels);
        const auto dust = held.get();
        const auto src = static_cast<Api::Buffer>(input);
        const auto dst = static_cast<Api::Buffer>(output);
        const size_t size[] = { static_cast<size_t>(p.width), static_cast<size_t>(p.height) };
        const bool success = dust &&
            !api.setArgument(kernel, 0, sizeof(src), &src) &&
            !api.setArgument(kernel, 1, sizeof(dst), &dst) &&
            !api.setArgument(kernel, 2, sizeof(dust), &dust) &&
            !api.setArgument(kernel, 3, sizeof(p), &p) &&
            !api.setArgument(kernel, 4, sizeof(in), &in) &&
            !api.setArgument(kernel, 5, sizeof(out), &out) &&
            !api.setArgument(kernel, 6, sizeof(x), &x) &&
            !api.setArgument(kernel, 7, sizeof(y), &y) &&
            !api.enqueue(queue, kernel, 2, nullptr, size, nullptr, 0, nullptr, nullptr);
        api.releaseKernel(kernel);
        return success;
    }
};

}  // namespace lightBlack
