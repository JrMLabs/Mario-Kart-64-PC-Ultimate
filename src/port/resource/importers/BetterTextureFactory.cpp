#include "BetterTextureFactory.h"
#include "fast/resource/type/Texture.h"
#include "spdlog/spdlog.h"
#include <stb_image.h>

#include <cstring>
#include <limits>
#include <memory>
#include <string_view>
#include <ship/Context.h>
#include "ship/resource/archive/ArchiveManager.h"
#include "ship/resource/archive/Archive.h"
#include "fast/resource/ResourceType.h"
#include "ship/resource/ResourceManager.h"

namespace MK64 {

static std::shared_ptr<Ship::IResource> loadReplacementTexture(const std::shared_ptr<Ship::File>& file,
                                                              const std::shared_ptr<Ship::ResourceInitData>& initData) {
    if (!file->Buffer || file->Buffer->empty() || file->Buffer->size() > std::numeric_limits<int>::max()) {
        return nullptr;
    }

    int width = 0;
    int height = 0;
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(file->Buffer->data()),
                              static_cast<int>(file->Buffer->size()), &width, &height, nullptr, STBI_rgb_alpha),
        stbi_image_free);
    if (!pixels || width <= 0 || height <= 0 || width > std::numeric_limits<uint16_t>::max() ||
        height > std::numeric_limits<uint16_t>::max()) {
        return nullptr;
    }

    const uint64_t imageSize = static_cast<uint64_t>(width) * height * STBI_rgb_alpha;
    if (imageSize > std::numeric_limits<uint32_t>::max()) {
        return nullptr;
    }

    auto texture = std::make_shared<Fast::Texture>(initData);
    texture->Width = static_cast<uint16_t>(width);
    texture->Height = static_cast<uint16_t>(height);
    texture->Type = Fast::TextureType::RGBA32bpp;
    texture->ImageDataSize = static_cast<uint32_t>(imageSize);
    texture->Flags = TEX_FLAG_LOAD_AS_IMG;
    // Fast::Texture owns ImageData with delete[]. stb_image releases its buffer separately.
    texture->ImageData = new uint8_t[texture->ImageDataSize];
    std::memcpy(texture->ImageData, pixels.get(), texture->ImageDataSize);
    return texture;
}

static std::shared_ptr<Ship::IResource> findReplacementTexture(
    const std::shared_ptr<Ship::ResourceInitData>& initData) {
    const std::string_view path = initData->Path;
    // The minimap renderer and marker positions use the original texture format and dimensions.
    if (path.starts_with("textures/other_textures/minimap_") ||
        path.starts_with("textures/common_data/common_texture_minimap_")) {
        return nullptr;
    }

    constexpr const char* extensions[] = {".png", ".PNG", ".jpg", ".JPG", ".jpeg", ".JPEG", ".bmp", ".BMP"};
    auto resources = Ship::Context::GetRawInstance()->GetResourceManager();
    for (const char* ext : extensions) {
        if (auto file = resources->LoadFileProcess(initData->Path + ext)) {
            if (auto texture = loadReplacementTexture(file, initData)) {
                return texture;
            }
        }
    }
    return nullptr;
}

std::shared_ptr<Ship::IResource>
ResourceFactoryBinaryTextureV0::ReadResource(std::shared_ptr<Ship::File> file,
                                             std::shared_ptr<Ship::ResourceInitData> initData) {
    if (!FileHasValidFormatAndReader(file, initData)) {
        return nullptr;
    }

    if (auto texture = findReplacementTexture(initData)) {
        return texture;
    }

    auto texture = std::make_shared<Fast::Texture>(initData);
    auto reader = std::get<std::shared_ptr<Ship::BinaryReader>>(file->Reader);

    texture->Type = (Fast::TextureType)reader->ReadUInt32();
    texture->Width = reader->ReadUInt32();
    texture->Height = reader->ReadUInt32();
    texture->ImageDataSize = reader->ReadUInt32();
    texture->ImageData = new uint8_t[texture->ImageDataSize];

    reader->Read((char*)texture->ImageData, texture->ImageDataSize);

    return texture;
}

std::shared_ptr<Ship::IResource>
ResourceFactoryBinaryTextureV1::ReadResource(std::shared_ptr<Ship::File> file,
                                             std::shared_ptr<Ship::ResourceInitData> initData) {
    if (!FileHasValidFormatAndReader(file, initData)) {
        return nullptr;
    }

    if (auto texture = findReplacementTexture(initData)) {
        return texture;
    }

    auto texture = std::make_shared<Fast::Texture>(initData);
    auto reader = std::get<std::shared_ptr<Ship::BinaryReader>>(file->Reader);

    texture->Type = (Fast::TextureType)reader->ReadUInt32();
    texture->Width = reader->ReadUInt32();
    texture->Height = reader->ReadUInt32();
    texture->Flags = reader->ReadUInt32();
    texture->HByteScale = reader->ReadFloat();
    texture->VPixelScale = reader->ReadFloat();
    texture->ImageDataSize = reader->ReadUInt32();
    texture->ImageData = new uint8_t[texture->ImageDataSize];

    reader->Read((char*)texture->ImageData, texture->ImageDataSize);

    return texture;
}
} // namespace Fast

// Read rank artwork from the base archive, not from the replacement texture
// cache. Reloaded can replace the same resource with a larger RGBA PNG.
// The normal HUD remains free to use those HD replacements.
extern "C" int RankPlace_CopyNativeI4(const char* name, uint8_t* out) {
    if (!name || !out) return 0;
    std::string_view path(name);
    if (path.starts_with("__OTR__")) path.remove_prefix(7);
    if (!path.starts_with("textures/common_data/common_texture_hud_")) return 0;
    auto archives = Ship::Context::GetRawInstance()->GetResourceManager()->GetArchiveManager()->GetArchives();
    if (!archives) return 0;
    constexpr size_t pixelBytes = 128 * 64 / 2;
    constexpr size_t header = 64;
    // The archive list is in ascending priority: prefer the original asset.
    for (const auto& archive : *archives) {
        if (!archive || !archive->HasFile(std::string(path))) continue;
        auto file = archive->LoadFile(std::string(path));
        if (!file || !file->Buffer || file->Buffer->size() < header + 16 + pixelBytes) continue;
        const auto& bytes = *file->Buffer;
        auto read32 = [&](size_t offset, bool big) -> uint32_t {
            uint32_t v = 0;
            for (size_t i = 0; i < 4; ++i)
                v |= uint32_t(uint8_t(bytes[offset + i])) << (8 * (big ? 3 - i : i));
            return v;
        };
        // Accept both byte orders; validate the texture magic and all lengths.
        constexpr uint32_t magic = static_cast<uint32_t>(Fast::ResourceType::Texture);
        const bool big = read32(4, false) != magic;
        if (read32(4, big) != magic) continue;
        const uint32_t version = read32(8, big);
        if (version > 1 || read32(header, big) != static_cast<uint32_t>(Fast::TextureType::Grayscale4bpp) ||
            read32(header + 4, big) != 128 || read32(header + 8, big) != 64) continue;
        const size_t sizeOffset = header + (version == 0 ? 12 : 24);
        const size_t dataOffset = sizeOffset + 4;
        if (bytes.size() < dataOffset + pixelBytes || read32(sizeOffset, big) != pixelBytes) continue;
        std::memcpy(out, bytes.data() + dataOffset, pixelBytes);
        return 1;
    }
    return 0;
}
