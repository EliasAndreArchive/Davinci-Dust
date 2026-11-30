#include "generated.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <vector>

namespace {
using Byte = std::uint8_t;
constexpr int frameSize = 1440;
constexpr int frameCount = 132;
constexpr std::size_t pixels = static_cast<std::size_t>(frameSize) * frameSize;

float ease(float value, float low, float high) {
    const float t = std::clamp((value - low) / (high - low), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

template<bool maximum>
void morph(const std::vector<Byte>& source, std::vector<Byte>& output,
           int width, int height, int radius, bool horizontal) {
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            Byte best = maximum ? 0 : 255;
            for (int offset = -radius; offset <= radius; ++offset) {
                const int sx = horizontal ? std::clamp(x + offset, 0, width - 1) : x;
                const int sy = horizontal ? y : std::clamp(y + offset, 0, height - 1);
                const Byte value = source[sy * width + sx];
                best = maximum ? std::max(best, value) : std::min(best, value);
            }
            output[y * width + x] = best;
        }
    }
}

class Analyze {
    const int width;
    const int height;
    const int count;
    const int pitch;
    std::vector<Byte> eligible, scratch, closed, keep, result;
    std::vector<double> integral;
    std::vector<int> member;

    void connect() {
        std::fill(keep.begin(), keep.end(), 0);
        for (int start = 0; start < count; ++start) {
            if (!closed[start])
                continue;
            member.clear();
            member.push_back(start);
            closed[start] = 0;
            int minX = start % width, maxX = minX;
            int minY = start / width, maxY = minY;
            for (std::size_t i = 0; i < member.size(); ++i) {
                const int x = member[i] % width;
                const int y = member[i] / width;
                minX = std::min(minX, x);
                maxX = std::max(maxX, x);
                minY = std::min(minY, y);
                maxY = std::max(maxY, y);
                for (int sy = std::max(0, y - 1); sy <= std::min(height - 1, y + 1); ++sy) {
                    for (int sx = std::max(0, x - 1); sx <= std::min(width - 1, x + 1); ++sx) {
                        const int at = sy * width + sx;
                        if (closed[at]) {
                            closed[at] = 0;
                            member.push_back(at);
                        }
                    }
                }
            }
            const float span = static_cast<float>(1 + std::max(maxX - minX, maxY - minY));
            const float area = static_cast<float>(member.size());
            const float protect = std::max(ease(span, 18, 40), ease(area, 85, 225));
            if (protect > 0) {
                const auto value = static_cast<Byte>(protect * 255 + 0.5f);
                for (const int at : member)
                    keep[at] = value;
            }
        }
    }

public:
    Analyze(int w, int h) : width(w), height(h), count(w * h), pitch(w + 1),
        eligible(count), scratch(count), closed(count), keep(count), result(count),
        integral(static_cast<std::size_t>(pitch) * (height + 1)) {}

    const std::vector<Byte>& mask(const std::vector<float>& dark) {
        for (int y = 0; y < height; ++y) {
            double row = 0;
            for (int x = 0; x < width; ++x) {
                const int at = y * width + x;
                eligible[at] = dark[at] >= 0.038f ? 255 : 0;
                // Clipping dark outliers before the average keeps isolated black
                // pinholes from qualifying as diffuse, low-contrast stains.
                row += std::clamp(dark[at], -0.06f, 0.12f);
                integral[(y + 1) * pitch + x + 1] = integral[y * pitch + x + 1] + row;
            }
        }

        // Close tiny gaps between adjacent pixels of narrow scratches.
        morph<true>(eligible, scratch, width, height, 1, true);
        morph<true>(scratch, closed, width, height, 1, false);
        morph<false>(closed, scratch, width, height, 1, true);
        morph<false>(scratch, closed, width, height, 1, false);
        connect();
        morph<true>(keep, scratch, width, height, 2, true);
        morph<true>(scratch, keep, width, height, 2, false);

        for (int y = 0; y < height; ++y) {
            const int y0 = std::max(y - 7, 0);
            const int y1 = std::min(y + 8, height);
            for (int x = 0; x < width; ++x) {
                const int x0 = std::max(x - 7, 0);
                const int x1 = std::min(x + 8, width);
                const double sum = integral[y1 * pitch + x1] + integral[y0 * pitch + x0] -
                                   integral[y1 * pitch + x0] - integral[y0 * pitch + x1];
                const float mean = static_cast<float>(sum / ((x1 - x0) * (y1 - y0)));
                const Byte broad = static_cast<Byte>(ease(mean, 0.017f, 0.040f) * 255 + 0.5f);
                const int at = y * width + x;
                result[at] = 255 - std::max(broad, keep[at]);
            }
        }
        return result;
    }
};

bool testShape() {
    constexpr int w = 96, h = 96;
    Analyze analyzer(w, h);
    std::vector<float> sample(w * h, 0.007f);
    for (int y = 10; y < 15; ++y)
        for (int x = 10; x < 15; ++x)
            sample[y * w + x] = 0.92f;
    for (int y = 5; y < 70; ++y)
        sample[y * w + 38] = 0.16f;
    for (int y = 45; y < 80; ++y)
        for (int x = 61; x < 94; ++x)
            sample[y * w + x] = 0.032f;

    const auto& mask = analyzer.mask(sample);
    return mask[12*w+12] > 240 && mask[32*w+38] < 10 && mask[60*w+78] < 150;
}

}  // namespace

int main() {
    if (!testShape()) {
        std::cerr << "Cleanup shape check failed.\n";
        return 1;
    }
    std::ifstream input("LightBlack.rgbpack", std::ios::binary);
    std::ofstream output("LightBlackClean.rgbpack", std::ios::binary | std::ios::trunc);
    std::array<char, 24> header{};
    input.read(header.data(), header.size());
    if (!input || !output || std::memcmp(header.data(), "LBDUST1", 8) || header[20] != 3)
        return 1;
    header[6] = '2';
    header[20] = 4;
    output.write(header.data(), header.size());

    Analyze analyzer(frameSize, frameSize);
    std::vector<Byte> rgb(pixels * 3), rgba(pixels * 4);
    std::vector<float> darkness(pixels);
    for (int frame = 0; frame < frameCount; ++frame) {
        if (!input.read(reinterpret_cast<char*>(rgb.data()), rgb.size()))
            return 1;
        const float r = 0.2126f / (255 * filmBase[frame][0]);
        const float g = 0.7152f / (255 * filmBase[frame][1]);
        const float b = 0.0722f / (255 * filmBase[frame][2]);
        for (std::size_t i = 0; i < pixels; ++i)
            darkness[i] = 1 - (r * rgb[i*3] + g * rgb[i*3+1] + b * rgb[i*3+2]);
        const auto& mask = analyzer.mask(darkness);
        double original = 0, retained = 0;
        for (std::size_t i = 0; i < pixels; ++i) {
            std::memcpy(&rgba[i*4], &rgb[i*3], 3);
            rgba[i*4+3] = mask[i];
            const double mark = std::max(0.0f, darkness[i] - 0.012f);
            original += mark;
            retained += mark * (1 - mask[i] / 255.0);
        }
        if (!output.write(reinterpret_cast<const char*>(rgba.data()), rgba.size()))
            return 1;
        std::cout << frame << ',' << original << ',' << retained << '\n';
    }
    return input.peek() == EOF ? 0 : 1;
}
