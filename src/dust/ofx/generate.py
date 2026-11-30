import json
from pathlib import Path
import re


here = Path(__file__).resolve().parent
fuse = (here.parent / "LightBlackDustShuffle.fuse").read_text(encoding="utf-8")
block = re.search(r"local parameterBlock = \[\[(.*?)\]\]", fuse, re.S)[1]
block = block.replace("    int invert;", "    int invert;\n    int alphaMode;\n    int textureChannels;")
block = block.replace("    float mix;", "    float mix;\n    float cleanup;")
shader = re.search(r"local kernelSource = \[\[(.*?)\]\]", fuse, re.S)[1].strip()
helpers, kernel = shader.split("__KERNEL__", 1)
for name, coords in (("a", "x0, y0"), ("b", "x1, y0"), ("c", "x0, y1"), ("d", "x1, y1")):
    helpers = helpers.replace(f"float4 {name} = _tex2DVec4(tex, {coords});",
                              f"float4 {name} = readDust(tex, width, height, channels, {coords});")
helpers = helpers.replace("float u, float v, int width, int height)",
                          "float u, float v, int width, int height, int channels)")
helpers = helpers.replace("return (a + (b - a) * fx) * (1.0f - fy) + (c + (d - c) * fx) * fy;", """
    return PIXEL(
        (a.x + (b.x - a.x) * fx) * (1.0f - fy) + (c.x + (d.x - c.x) * fx) * fy,
        (a.y + (b.y - a.y) * fx) * (1.0f - fy) + (c.y + (d.y - c.y) * fx) * fy,
        (a.z + (b.z - a.z) * fx) * (1.0f - fy) + (c.z + (d.z - c.z) * fx) * fy,
        (a.w + (b.w - a.w) * fx) * (1.0f - fy) + (c.w + (d.w - c.w) * fx) * fy);
""")
core = kernel.split("    float4 image = _tex2DVec4(src, x, y);", 1)[1]
core = core.replace("_tex2DVec4Write(dst, x, y, image);\n        return;", "return image;")
core = core.replace("_tex2DVec4Write(dst, x, y, image);", "return image;")
core = core.replace("image.w <= 0.0f", "(p->alphaMode != 0 && image.w <= 0.0f)")
core = core.replace("    image.x = composite(image.x, image.w", """    const float white = p->alphaMode == 1 ? image.w : 1.0f;
    image.x = composite(image.x, white""")
core = core.replace("composite(image.y, image.w", "composite(image.y, white")
core = core.replace("composite(image.z, image.w", "composite(image.z, white")
core = core.replace("p->textureWidth, p->textureHeight);", "p->textureWidth, p->textureHeight, p->textureChannels);")
old_density = """    if (!p->color)
    {
        float luma = 0.2126f * r + 0.7152f * g + 0.0722f * b;
        r = luma;
        g = luma;
        b = luma;
    }
    r = unit(density(r, p->floorLevel, p->exponent) * p->gain) * p->mix;
    g = unit(density(g, p->floorLevel, p->exponent) * p->gain) * p->mix;
    b = unit(density(b, p->floorLevel, p->exponent) * p->gain) * p->mix;"""
new_density = """    if (!p->color)
    {
        float luma = 0.2126f * r + 0.7152f * g + 0.0722f * b;
        r = unit(density(luma, p->floorLevel, p->exponent) * p->gain) * p->mix;
        g = r;
        b = r;
    }
    else
    {
        r = unit(density(r, p->floorLevel, p->exponent) * p->gain) * p->mix;
        g = unit(density(g, p->floorLevel, p->exponent) * p->gain) * p->mix;
        b = unit(density(b, p->floorLevel, p->exponent) * p->gain) * p->mix;
    }"""
assert old_density in core
core = core.replace(old_density, new_density)
core = core.replace("    const float white =", """    const float keep = 1.0f - unit(texture.w * p->cleanup);
    r *= keep;
    g *= keep;
    b *= keep;
    const float white =""")
core = """
    if (p->mix <= 0.0f || p->gain <= 0.0f)
        return image;
""" + core
shared = """
__DEVICE__ float4 readDust(__TEXTURE2D__ tex, int width, int height, int channels, int x, int y)
{
    int pixel = ((height - 1 - y) * width + x) * channels;
    const float normalize = 1.0f / 255.0f;
    const float dustMask = channels == 4 ? tex[pixel + 3] * normalize : 0.0f;
    return PIXEL(tex[pixel] * normalize, tex[pixel + 1] * normalize, tex[pixel + 2] * normalize, dustMask);
}
""" + helpers + """__DEVICE__ float4 applyDust(const LightBlackDustParams* p, __TEXTURE2D__ dust,
    int x, int y, float4 image)
{""" + core
struct = "typedef struct LightBlackDustParams {" + block + "} LightBlackDustParams;\n"

gpu = struct + """
#define __DEVICE__ static inline
#define __TEXTURE2D__ __global const uchar*
#define PIXEL(r,g,b,a) ((float4)((r),(g),(b),(a)))
#define _fminf fmin
#define _fmaxf fmax
#define _powf pow
""" + shared + """
typedef struct Layout
{
    int x;
    int y;
    int width;
    int height;
    int pitch;
} Layout;

__kernel void LightBlackOfx(__global const float4* src, __global float4* dst,
    __global const uchar* dust, LightBlackDustParams p, Layout in, Layout out, int wx, int wy)
{
    int lx = get_global_id(0);
    int ly = get_global_id(1);
    if (lx >= p.width || ly >= p.height)
        return;

    int x = lx + wx;
    int y = ly + wy;
    int sx = x - in.x;
    int sy = y - in.y;
    float4 image = (float4)(0.0f);
    if (sx >= 0 && sy >= 0 && sx < in.width && sy < in.height)
        image = applyDust(&p, dust, lx, ly, src[sy * in.pitch + sx]);
    dst[(y - out.y) * out.pitch + x - out.x] = image;
}
"""

reference = json.loads((here.parent / "reference.json").read_text())
assert len(reference) == 132
cpp = "#pragma once\n#include <cmath>\n#include <cstdint>\n\n" + struct
cpp += "\ninline constexpr float filmBase[132][3] = {\n"
for color in reference:
    cpp += "    { " + ", ".join(f"{value:.5f}f" for value in color) + " },\n"
cpp += """};

struct float4 { float x, y, z, w; };

#define __DEVICE__ inline
#define __TEXTURE2D__ const std::uint8_t*
#define PIXEL(r,g,b,a) float4{(r),(g),(b),(a)}
#define _fminf std::fmin
#define _fmaxf std::fmax
#define _powf std::pow
""" + shared + """
#undef __DEVICE__
#undef __TEXTURE2D__
#undef PIXEL
#undef _fminf
#undef _fmaxf
#undef _powf
"""
cpp += 'inline constexpr char dustOpenClSource[] = R"DUSTCL(\n' + gpu + ')DUSTCL";\n'
(here / "generated.hpp").write_text(cpp, encoding="ascii")

classification = json.loads((here / "frame_categories.json").read_text(encoding="utf-8"))
categories = classification["categories"]
labels = sorted((frame, index) for index, category in enumerate(categories) for frame in category["frames"])
assert [frame for frame, _ in labels] == list(range(132))
assert len(categories) < 31 and all(category["frames"] for category in categories)
filter_header = """#pragma once
#include <cstdint>

struct DustCategory { const char* key; const char* label; const char* hint; int count; };
inline constexpr DustCategory dustCategories[] = {
"""
for category in categories:
    entries = (json.dumps(category[key], ensure_ascii=True) for key in ("key", "label", "description"))
    filter_header += "    { " + ", ".join(entries) + f", {len(category['frames'])} }},\n"
filter_header += "};\n\ninline constexpr std::uint8_t dustFrameCategories[132] = {\n"
for start in range(0, 132, 16):
    filter_header += "    " + ", ".join(str(code) for _, code in labels[start:start + 16]) + ",\n"
filter_header += "};\n"
(here / "categories.hpp").write_text(filter_header, encoding="ascii")


