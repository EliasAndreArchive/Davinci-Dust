#include "ofxsImageEffect.h"
#include "ofxsProcessing.h"
#include "ofxGPURender.h"
#include "dust_gpu.hpp"
#include "categories.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace {

using lightBlack::frameCount;
constexpr char name[] = "LightBlack Dust Shuffle";
constexpr char identifier[] = "org.filmgateleak.lightblackdustshuffle";
constexpr std::int64_t modulus = 2147483647;
constexpr int categoryCount = sizeof(dustCategories) / sizeof(dustCategories[0]);
constexpr unsigned allCategories = (1u << categoryCount) - 1;
using Weights = std::array<double, categoryCount>;

int positiveMod(std::int64_t value, int n) {
    const auto remainder = static_cast<int>(value % n);
    return remainder < 0 ? remainder + n : remainder;
}

std::int64_t next(std::int64_t state) {
    return (state * 48271 + 37) % modulus;
}

std::int64_t initial(int seed, std::int64_t cycle, int salt) {
    return next(1 + (seed * 104729LL + positiveMod(cycle, modulus - 1) * 65521LL +
                     salt * 7919LL) % (modulus - 1));
}

struct SourceFrame {
    int index;
    int rotation;
};

int quarterTurn(int seed, std::int64_t step) {
    constexpr std::int64_t rotationModulus = 16777213;
    auto turn = initial(seed, step, 47) % rotationModulus;
    turn = (turn * turn + 1399681) % rotationModulus;
    turn = (turn * turn + 524287) % rotationModulus;
    return static_cast<int>(turn % 4);
}

SourceFrame plan(int seed, std::int64_t step, unsigned mask = allCategories) {
    std::array<int, frameCount> eligible{};
    int count = 0;
    for (int frame = 0; frame < frameCount; ++frame) {
        if (mask & (1u << dustFrameCategories[frame]))
            eligible[count++] = frame;
    }
    if (count == 0)
        return { -1, 0 };

    const int turn = quarterTurn(seed, step);
    if (count == 2) {
        const int first = static_cast<int>(initial(seed, 0, 7) % 2);
        return { eligible[(first + positiveMod(step, 2)) % 2], turn };
    }

    const int index = positiveMod(step, count);
    const std::int64_t cycle = (step - index) / count;
    auto order = eligible;
    auto state = initial(seed, cycle, 7);
    for (int i = count - 1; i > 0; --i) {
        state = next(state);
        std::swap(order[i], order[state % (i + 1)]);
    }
    // With three or more frames, swapping the first two does not affect
    // the last entry of this cycle. A single draw recovers it later.
    if (count > 2 && index < 2) {
        const auto previousLast = eligible[next(initial(seed, cycle - 1, 7)) % count];
        if (order[0] == previousLast)
            std::swap(order[0], order[1]);
    }
    return { order[index], turn };
}

double weightSum(const Weights& weights) {
    double sum = 0;
    for (double weight : weights)
        sum += weight;
    return sum;
}

SourceFrame weightedPlan(int seed, std::int64_t step, const Weights& weights) {
    const auto total = weightSum(weights);
    if (total <= 0)
        return { -1, 0 };
    bool natural = true;
    unsigned active = 0;
    for (int i = 0; i < categoryCount; ++i) {
        natural = natural && std::abs(weights[i] * frameCount / total - dustCategories[i].count) < 1e-10;
        if (weights[i] > 0)
            active |= 1u << i;
    }
    if (natural)
        return plan(seed, step);
    if ((active & (active - 1)) == 0)
        return plan(seed, step, active);

    // Quantize each category's cumulative share independently. This keeps
    // tiny nonzero weights in play and gives any time a stable occurrence
    // count, even if Resolve renders the frames in reverse or out of order.
    Weights rates{};
    Weights offsets{};
    for (int i = 0; i < categoryCount; ++i) {
        rates[i] = weights[i] * frameCount / total;
        offsets[i] = (static_cast<double>(initial(seed, i, 113)) + 0.5) / modulus;
    }
    const auto prefix = [&](std::int64_t block, int category) {
        return static_cast<std::int64_t>(std::floor(static_cast<double>(block) * rates[category] + offsets[category]));
    };
    const auto start = [&](std::int64_t block) {
        std::int64_t sum = 0;
        for (int i = 0; i < categoryCount; ++i)
            sum += prefix(block, i);
        return sum;
    };
    auto block = (step - positiveMod(step, frameCount)) / frameCount;
    while (start(block) > step)
        --block;
    while (start(block + 1) <= step)
        ++block;

    std::array<int, frameCount + categoryCount> schedule{};
    int length = 0;
    for (int i = 0; i < categoryCount; ++i) {
        const auto count = prefix(block + 1, i) - prefix(block, i);
        for (std::int64_t j = 0; j < count; ++j)
            schedule[length++] = i;
    }
    auto state = initial(seed, block, 57);
    for (int i = length - 1; i > 0; --i) {
        state = next(state);
        std::swap(schedule[i], schedule[state % (i + 1)]);
    }
    const int index = static_cast<int>(step - start(block));
    const int category = schedule[index];
    auto draw = prefix(block, category);
    for (int i = 0; i < index; ++i) {
        if (schedule[i] == category)
            ++draw;
    }
    const auto frame = plan(seed + 8191 * (category + 1), draw, 1u << category);
    return { frame.index, quarterTurn(seed, step) };
}

OfxRectI intersect(OfxRectI a, OfxRectI b) {
    return { std::max(a.x1, b.x1), std::max(a.y1, b.y1), std::min(a.x2, b.x2), std::min(a.y2, b.y2) };
}

bool empty(OfxRectI r) {
    return r.x2 <= r.x1 || r.y2 <= r.y1;
}

filmGate::BufferLayout layout(const OFX::Image& image) {
    const auto r = image.getBounds();
    const int width = r.x2 - r.x1;
    const int stride = image.getRowBytes();
    return { r.x1, r.y1, width, r.y2 - r.y1, stride == 0 ? width : stride / static_cast<int>(sizeof(float4)) };
}

class Processor final : public OFX::ImageProcessor {
    OFX::Image& source;
    const std::uint8_t* texture;
    const LightBlackDustParams p;

public:
    Processor(OFX::ImageEffect& effect, OFX::Image& src, OFX::Image& dst,
              const std::uint8_t* pixels, const LightBlackDustParams& params, OfxRectI window)
        : ImageProcessor(effect), source(src), texture(pixels), p(params) {
        setDstImg(&dst);
        setRenderWindow(window);
    }

    void multiThreadProcessImages(OfxRectI window) override {
        const auto bounds = source.getBounds();
        for (int y = window.y1; y < window.y2; ++y) {
            if (_effect.abort())
                return;
            auto* dst = static_cast<float*>(_dstImg->getPixelAddress(window.x1, y));
            const auto* row = static_cast<const float*>(source.getPixelAddress(bounds.x1, y));
            for (int x = window.x1; x < window.x2; ++x, dst += 4) {
                if (row && x >= bounds.x1 && x < bounds.x2) {
                    const auto* src = row + static_cast<ptrdiff_t>(x - bounds.x1) * 4;
                    const auto pixel = applyDust(&p, texture, x - _renderWindow.x1, y - _renderWindow.y1,
                                                 { src[0], src[1], src[2], src[3] });
                    dst[0] = pixel.x;
                    dst[1] = pixel.y;
                    dst[2] = pixel.z;
                    dst[3] = pixel.w;
                } else {
                    std::fill_n(dst, 4, 0.0f);
                }
            }
        }
    }
};

enum Slider { FineCleanup, Brightness, Gain, Mix, CleanBase, SliderCount };
struct SliderDef {
    const char* id;
    const char* label;
    const char* hint;
    double initial;
    double low;
    double high;
};
constexpr SliderDef sliders[] = {
    { "fineCleanup", "Fine Dust Cleanup", "Fades fine specks and fine background texture while favoring scratches and broader marks.", 0, 0, 1 },
    { "brightness", "Brightness", "Adjusts the visibility of faint marks.", 0, -2, 2 },
    { "gain", "Gain", "Scales the strength of the marks.", 1, 0, 4 },
    { "mix", "Mix", "Blends the dust with the footage.", 0.80, 0, 1 },
    { "cleanBase", "Clean Base", "Rejects faint texture from the film base.", 0.012, 0, 0.18 },
};

class LightBlackDust final : public OFX::ImageEffect {
    OFX::Clip* source;
    OFX::Clip* output;
    std::array<OFX::DoubleParam*, categoryCount> weights;
    OFX::ChoiceParam* color;
    OFX::ChoiceParam* fit;
    OFX::BooleanParam* invert;
    OFX::BooleanParam* rotate;
    OFX::IntParam* seed;
    OFX::IntParam* hold;
    std::array<OFX::DoubleParam*, SliderCount> values;
    lightBlack::DustGpu gpu;

    float slider(Slider which, double time) const {
        return static_cast<float>(std::clamp(values[which]->getValueAtTime(time), sliders[which].low, sliders[which].high));
    }

    Weights categoryWeights(double time) const {
        Weights result{};
        for (int i = 0; i < categoryCount; ++i) {
            const double value = weights[i]->getValueAtTime(time);
            if (std::isfinite(value))
                result[i] = std::clamp(value, 0.0, 100.0);
        }
        return result;
    }

    OfxRectI frameBounds(const OFX::Image& img, const OFX::RenderArguments& args) {
        const auto rod = source->getRegionOfDefinition(args.time);
        const double par = img.getPixelAspectRatio();
        const double x = args.renderScale.x / (par > 0 ? par : 1);
        const double y = args.renderScale.y;
        const std::array bounds{ rod.x1 * x, rod.y1 * y, rod.x2 * x, rod.y2 * y };
        if (std::any_of(bounds.begin(), bounds.end(), [](double p) { return !std::isfinite(p) || std::abs(p) > 1000000; }))
            return img.getBounds();
        const OfxRectI pixels{ static_cast<int>(std::floor(bounds[0] + 1e-6)),
                              static_cast<int>(std::floor(bounds[1] + 1e-6)),
                              static_cast<int>(std::ceil(bounds[2] - 1e-6)),
                              static_cast<int>(std::ceil(bounds[3] - 1e-6)) };
        return empty(pixels) ? img.getBounds() : pixels;
    }

public:
    explicit LightBlackDust(OfxImageEffectHandle handle)
        : ImageEffect(handle),
          source(fetchClip(kOfxImageEffectSimpleSourceClipName)),
          output(fetchClip(kOfxImageEffectOutputClipName)),
          color(fetchChoiceParam("colorMode")), fit(fetchChoiceParam("fit")),
          invert(fetchBooleanParam("invert")), rotate(fetchBooleanParam("rotate")),
          seed(fetchIntParam("seed")), hold(fetchIntParam("holdFrames")) {
        for (int i = 0; i < SliderCount; ++i)
            values[i] = fetchDoubleParam(sliders[i].id);
        for (int i = 0; i < categoryCount; ++i)
            weights[i] = fetchDoubleParam(dustCategories[i].key);
    }

    bool isIdentity(const OFX::IsIdentityArguments& args, OFX::Clip*& clip, double& time) override {
        if (slider(Mix, args.time) > 0 && slider(Gain, args.time) > 0 &&
            weightSum(categoryWeights(args.time)) > 0)
            return false;
        clip = source;
        time = args.time;
        return true;
    }

    void render(const OFX::RenderArguments& args) override {
        const auto time = args.time;
        const double start = source->getFrameRange().min;
        const double relative = std::isfinite(start) ? time - start : time;
        const int holds = std::clamp(hold->getValueAtTime(time), 1, 16);
        const auto step = static_cast<std::int64_t>(std::floor(std::clamp(relative, -1e12, 1e12) / holds + 1e-6));
        const float mix = slider(Mix, time);
        const float gain = slider(Gain, time);
        const auto selected = mix > 0 && gain > 0
            ? weightedPlan(std::clamp(seed->getValueAtTime(time), 1, 9999), step, categoryWeights(time))
            : SourceFrame{ -1, 0 };
        const auto pixels = selected.index >= 0 ? lightBlack::frameCache().get(selected.index) : nullptr;
        if (selected.index >= 0 && !pixels) {
            setPersistentMessage(OFX::Message::eMessageError, "LightBlackAssets",
                "Could not read the LightBlack texture. Install the entire .ofx.bundle folder with its Contents/Resources folder.");
            OFX::throwSuiteStatusException(kOfxStatFailed);
        }

        const std::unique_ptr<OFX::Image> src(source->fetchImage(time));
        const std::unique_ptr<OFX::Image> dst(output->fetchImage(time));
        if (!src || !dst)
            OFX::throwSuiteStatusException(kOfxStatFailed);
        if (src->getPixelDepth() != OFX::eBitDepthFloat || dst->getPixelDepth() != OFX::eBitDepthFloat ||
            src->getPixelComponents() != OFX::ePixelComponentRGBA || dst->getPixelComponents() != OFX::ePixelComponentRGBA)
            OFX::throwSuiteStatusException(kOfxStatErrUnsupported);

        const auto window = intersect(args.renderWindow, dst->getBounds());
        if (empty(window))
            return;
        const auto frame = frameBounds(*src, args);
        LightBlackDustParams p{};
        p.width = window.x2 - window.x1;
        p.height = window.y2 - window.y1;
        p.frameWidth = std::max(1, frame.x2 - frame.x1);
        p.frameHeight = std::max(1, frame.y2 - frame.y1);
        p.originX = window.x1 - frame.x1;
        p.originY = window.y1 - frame.y1;
        p.textureWidth = p.textureHeight = lightBlack::textureSize;
        p.textureChannels = lightBlack::frameCache().channels();
        p.rotation = rotate->getValueAtTime(time) ? selected.rotation : 0;
        color->getValueAtTime(time, p.color);
        p.invert = invert->getValueAtTime(time);
        const auto premult = src->getPreMultiplication();
        p.alphaMode = premult == OFX::eImageOpaque ? 0 : (premult == OFX::eImagePreMultiplied ? 1 : 2);
        int fitMode = 0;
        fit->getValueAtTime(time, fitMode);
        const double par = src->getPixelAspectRatio();
        const float ratio = static_cast<float>(p.frameHeight / (p.frameWidth * (par > 0 ? par : 1)));
        p.fitX = fitMode == 0 ? std::max(1.0f, ratio) : std::min(1.0f, ratio);
        p.fitY = fitMode == 0 ? std::max(1.0f, 1.0f / ratio) : std::min(1.0f, 1.0f / ratio);
        p.gain = gain;
        p.mix = selected.index >= 0 ? mix : 0;
        p.cleanup = slider(FineCleanup, time);
        if (p.mix > 0 && p.cleanup > 0 && p.textureChannels < 4) {
            setPersistentMessage(OFX::Message::eMessageWarning, "LightBlackCleanupAssets",
                "Fine Dust Cleanup needs the v1.2 texture pack. Install the entire updated OFX bundle.");
        }
        p.floorLevel = slider(CleanBase, time);
        p.exponent = std::exp2(-slider(Brightness, time));
        if (selected.index >= 0) {
            p.referenceR = filmBase[selected.index][0];
            p.referenceG = filmBase[selected.index][1];
            p.referenceB = filmBase[selected.index][2];
        }
        static const std::uint8_t unusedTexture = 0;
        const auto* texture = pixels ? pixels.get() : &unusedTexture;

        if (args.isEnabledOpenCLRender) {
            const auto in = layout(*src);
            const auto out = layout(*dst);
            if (in.pitch < in.width || out.pitch < out.width ||
                !gpu.render(args.pOpenCLCmdQ, src->getPixelData(), dst->getPixelData(), selected.index, texture, p,
                            in, out, window.x1, window.y1))
                OFX::throwSuiteStatusException(kOfxStatGPURenderFailed);
        } else {
            Processor(*this, *src, *dst, texture, p, window).process();
        }
    }
};

class Factory final : public OFX::PluginFactoryHelper<Factory> {
public:
    Factory() : PluginFactoryHelper(identifier, 1, 2) {}

    void describe(OFX::ImageEffectDescriptor& d) override {
        d.setLabels(name, name, name);
        d.setPluginGrouping("Film");
        d.setPluginDescription("Randomized dust and scratches from a square-cropped LightBlack film scan.");
        d.addSupportedContext(OFX::eContextFilter);
        d.addSupportedContext(OFX::eContextGeneral);
        d.addSupportedBitDepth(OFX::eBitDepthFloat);
        d.setSupportsTiles(true);
        d.setSupportsMultiResolution(true);
        d.setSupportsOpenCLRender(filmGate::OpenClApi::get().available());
        d.setHostFrameThreading(false);
        d.setRenderThreadSafety(OFX::eRenderFullySafe);
    }

    void describeInContext(OFX::ImageEffectDescriptor& d, OFX::ContextEnum) override {
        for (const auto* id : { kOfxImageEffectSimpleSourceClipName, kOfxImageEffectOutputClipName }) {
            auto* clip = d.defineClip(id);
            clip->addSupportedComponent(OFX::ePixelComponentRGBA);
            clip->setSupportsTiles(true);
        }

        auto* page = d.definePageParam("Controls");
        const auto choice = [&](const char* id, const char* label, const char* first, const char* second) {
            auto* p = d.defineChoiceParam(id);
            p->setLabels(label, label, label);
            p->appendOption(first);
            p->appendOption(second);
            p->setDefault(0);
            p->setAnimates(false);
            page->addChild(*p);
        };
        const auto checkbox = [&](const char* id, const char* label, bool initial) {
            auto* p = d.defineBooleanParam(id);
            p->setLabels(label, label, label);
            p->setDefault(initial);
            page->addChild(*p);
        };
        const auto integer = [&](const char* id, const char* label, int initial, int maximum) {
            auto* p = d.defineIntParam(id);
            p->setLabels(label, label, label);
            p->setDefault(initial);
            p->setRange(1, maximum);
            p->setDisplayRange(1, maximum);
            p->setAnimates(false);
            page->addChild(*p);
        };

        auto* group = d.defineGroupParam("categoryWeights");
        group->setLabels("Category Weights", "Category Weights", "Category Weights");
        group->setHint("Each weight is relative to the total of all weights. Zero excludes a category.");
        group->setOpen(true);
        page->addChild(*group);
        for (const auto& item : dustCategories) {
            auto* p = d.defineDoubleParam(item.key);
            p->setLabels(item.label, item.label, item.label);
            p->setHint(std::string(item.hint) + " Zero excludes it. Increase the weight to use more of these frames.");
            p->setRange(0, 100);
            p->setDisplayRange(0, 100);
            p->setDefault(item.count);
            p->setIncrement(1);
            p->setAnimates(false);
            p->setParent(*group);
            page->addChild(*p);
        }

        choice("colorMode", "Texture Color", "Luma Only", "Color");
        checkbox("invert", "Invert", false);
        for (const auto& s : sliders) {
            auto* p = d.defineDoubleParam(s.id);
            p->setLabels(s.label, s.label, s.label);
            p->setHint(s.hint);
            p->setRange(s.low, s.high);
            p->setDisplayRange(s.low, s.high);
            p->setDefault(s.initial);
            p->setIncrement(0.01);
            page->addChild(*p);
        }
        integer("seed", "Seed", 33, 9999);
        checkbox("rotate", "Random Quarter Turns", true);
        integer("holdFrames", "Hold Frames", 1, 16);
        choice("fit", "Square Scaling", "Cover Frame", "Fit Entire Square");
    }

    OFX::ImageEffect* createInstance(OfxImageEffectHandle handle, OFX::ContextEnum) override {
        return new LightBlackDust(handle);
    }
};

}  // namespace

void OFX::Plugin::getPluginIDs(PluginFactoryArray& factories) {
    static Factory factory;
    factories.push_back(&factory);
}
