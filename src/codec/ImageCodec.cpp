#include "ImageCodec.hpp"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#define STBI_NO_STDIO
#include <stb_image.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include <stb_image_write.h>
#include <webp/decode.h>
#include <cstring>

namespace i2e {
namespace {
constexpr long long kMaxPixels = 64LL * 1024 * 1024;   // about 256 MB of RGBA

bool isWebp(std::vector<std::uint8_t> const& b) {
    return b.size() > 12 && !std::memcmp(b.data(), "RIFF", 4) && !std::memcmp(b.data() + 8, "WEBP", 4);
}
Decoded take(std::uint8_t* px, int w, int h) {
    return {Image{w, h, std::vector<std::uint8_t>(px, px + std::size_t(w) * h * 4)}, ""};
}
}

Decoded decodeImage(std::vector<std::uint8_t> const& b) {
    if (b.empty() || b.size() > 256u * 1024 * 1024) return {{}, "File is empty or larger than 256 MB"};
    int w = 0, h = 0, n = 0;
    if (isWebp(b)) {
        if (!WebPGetInfo(b.data(), b.size(), &w, &h) || (long long)w * h > kMaxPixels)
            return {{}, "Invalid or oversized WebP"};
        auto* px = WebPDecodeRGBA(b.data(), b.size(), &w, &h);
        if (!px) return {{}, "Could not decode WebP (animated WebP is not supported)"};
        auto out = take(px, w, h);
        WebPFree(px);
        return out;
    }
    if (!stbi_info_from_memory(b.data(), int(b.size()), &w, &h, &n)) return {{}, "Unsupported image format"};
    if ((long long)w * h > kMaxPixels) return {{}, "Image is larger than 64 megapixels"};
    auto* px = stbi_load_from_memory(b.data(), int(b.size()), &w, &h, &n, 4);
    if (!px) return {{}, std::string("Decode failed: ") + stbi_failure_reason()};
    auto out = take(px, w, h);
    stbi_image_free(px);
    return out;
}

std::vector<std::uint8_t> encodePng(Image const& img) {
    std::vector<std::uint8_t> out;
    stbi_write_png_to_func([](void* ctx, void* data, int size) {
        auto* v = static_cast<std::vector<std::uint8_t>*>(ctx);
        auto* p = static_cast<std::uint8_t*>(data);
        v->insert(v->end(), p, p + size);
    }, &out, img.width, img.height, 4, img.rgba.data(), img.width * 4);
    return out;
}

}
