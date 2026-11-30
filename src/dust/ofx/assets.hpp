#pragma once

#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <list>
#include <memory>
#include <mutex>
#include <vector>

namespace lightBlack {

constexpr int frameCount = 132;
constexpr int textureSize = 1440;
constexpr size_t texturePixels = static_cast<size_t>(textureSize) * textureSize;
constexpr size_t packHeaderBytes = 24;

inline std::filesystem::path resourceDirectory() {
    static const int anchor = 0;
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&anchor), &module))
        return {};
    std::array<wchar_t, 32768> path{};
    const DWORD length = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
    if (length == 0 || length >= path.size())
        return {};
    return std::filesystem::path(path.data()).parent_path().parent_path() / L"Resources";
}

class ComScope {
    const HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
public:
    ~ComScope() {
        if (SUCCEEDED(result))
            CoUninitialize();
    }
    bool available() const {
        return SUCCEEDED(result) || result == RPC_E_CHANGED_MODE;
    }
};

using Frame = std::shared_ptr<const std::uint8_t>;

inline Frame mapPack(const std::filesystem::path& path, int channels) {
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return {};
    LARGE_INTEGER length{};
    HANDLE mapping = nullptr;
    if (GetFileSizeEx(file, &length) &&
        length.QuadPart == static_cast<LONGLONG>(packHeaderBytes + texturePixels * channels * frameCount))
        mapping = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
    CloseHandle(file);
    if (!mapping)
        return {};
    const auto* data = static_cast<const std::uint8_t*>(MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0));
    CloseHandle(mapping);
    if (!data)
        return {};

    Frame owner(data, [](const std::uint8_t* view) { UnmapViewOfFile(view); });
    const std::array<std::uint32_t, 4> expected{ textureSize, textureSize, frameCount,
                                               static_cast<std::uint32_t>(channels) };
    std::array<std::uint32_t, 4> header{};
    std::memcpy(header.data(), data + 8, sizeof(header));
    if (std::memcmp(data, channels == 4 ? "LBDUST2" : "LBDUST1", 8) || header != expected)
        return {};
    return owner;
}

inline Frame decodeFrame(const std::filesystem::path& path) {
    const ComScope com;
    if (!com.available())
        return {};
    using Microsoft::WRL::ComPtr;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    UINT width = 0, height = 0;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(factory.GetAddressOf()))) ||
        FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                  WICDecodeMetadataCacheOnDemand, decoder.GetAddressOf())) ||
        FAILED(decoder->GetFrame(0, frame.GetAddressOf())) ||
        FAILED(frame->GetSize(&width, &height)) ||
        width != textureSize || height != textureSize ||
        FAILED(factory->CreateFormatConverter(converter.GetAddressOf())) ||
        FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat24bppRGB, WICBitmapDitherTypeNone,
                                     nullptr, 0.0, WICBitmapPaletteTypeCustom)))
        return {};

    const UINT stride = width * 3;
    auto pixels = std::make_shared<std::vector<std::uint8_t>>(stride * height);
    if (FAILED(converter->CopyPixels(nullptr, stride, static_cast<UINT>(pixels->size()), pixels->data())))
        return {};
    return Frame(pixels, pixels->data());
}

class FrameCache {
    using Entry = std::pair<int, Frame>;
    const std::filesystem::path directory = resourceDirectory();
    const Frame cleanupPack = directory.empty() ? Frame{} : mapPack(directory / L"LightBlackClean.rgbpack", 4);
    const Frame legacyPack = directory.empty() || cleanupPack ? Frame{} : mapPack(directory / L"LightBlack.rgbpack", 3);
    std::mutex mutex;
    std::list<Entry> frames;

    Frame lookup(int index) {
        const auto match = std::find_if(frames.begin(), frames.end(), [=](const auto& entry) {
            return entry.first == index;
        });
        if (match == frames.end())
            return {};
        frames.splice(frames.begin(), frames, match);
        return frames.front().second;
    }

public:
    bool usesPack() const { return cleanupPack || legacyPack; }
    int channels() const { return cleanupPack ? 4 : 3; }

    Frame get(int index) {
        if (directory.empty() || index < 0 || index >= frameCount)
            return {};
        const auto& pack = cleanupPack ? cleanupPack : legacyPack;
        if (pack)
            return Frame(pack, pack.get() + packHeaderBytes + index * texturePixels * channels());
        {
            const std::lock_guard lock(mutex);
            if (auto frame = lookup(index))
                return frame;
        }
        const std::wstring number = std::to_wstring(index);
        const auto file = directory / L"LightBlack" /
            (L"LightBlack" + std::wstring(4 - number.size(), L'0') + number + L".png");
        auto decoded = decodeFrame(file);
        if (!decoded)
            return {};

        const std::lock_guard lock(mutex);
        if (auto frame = lookup(index))
            return frame;
        frames.emplace_front(index, decoded);
        if (frames.size() > 8)
            frames.pop_back();
        return decoded;
    }
};

inline FrameCache& frameCache() {
    static FrameCache cache;
    return cache;
}

}  // namespace lightBlack
