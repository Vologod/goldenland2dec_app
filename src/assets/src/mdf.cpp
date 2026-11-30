#include "gl/assets/mdf.hpp"
#include "gl/assets/byte_reader.hpp"
#include "gl/assets/cp1251.hpp"

#include <array>
#include <cstring>
#include <utility>

namespace gl::assets {
namespace {
constexpr std::size_t kMaxRecordsPerBlock = 5;
constexpr std::size_t kKeyWords = 10;
constexpr std::array<std::size_t, 7> kHeaderOrder{2, 0, 1, 3, 4, 5, 6};
constexpr std::array<std::size_t, 10> kKeyOrder{2, 3, 5, 9, 6, 1, 4, 7, 8, 0};
constexpr std::uint32_t kTrailer = 1;

Result<std::string> read_string(ByteReader& reader) {
    std::uint32_t length = 0;
    if (!reader.read_u32le(length))
        return Error{ErrorCode::format, "truncated mdf string length"};
    if (length > reader.remaining().size())
        return Error{ErrorCode::format, "mdf string exceeds file"};
    std::span<const std::uint8_t> bytes;
    if (!reader.read_bytes(length, bytes))
        return Error{ErrorCode::format, "truncated mdf string"};
    return cp1251_to_utf8(bytes);
}
} // namespace

std::uint32_t MdfKey::word(std::size_t byte_offset) const {
    const std::size_t index = byte_offset / 4;
    return index < words.size() ? words[index] : 0;
}

float MdfKey::f32(std::size_t byte_offset) const {
    const std::uint32_t bits = word(byte_offset);
    float value = 0.0f;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

Result<MdfFile> parse_mdf(std::span<const std::uint8_t> data) {
    ByteReader reader(data);
    std::span<const std::uint8_t> magic;
    if (!reader.read_bytes(4, magic))
        return Error{ErrorCode::format, "truncated mdf magic"};
    if (std::memcmp(magic.data(), "MDF ", 4) != 0)
        return Error{ErrorCode::format, "bad MDF magic"};

    MdfFile file;
    if (!reader.read_u32le(file.timeline_ms))
        return Error{ErrorCode::format, "truncated mdf timeline"};

    for (auto& block : file.blocks) {
        std::uint32_t count = 0;
        if (!reader.read_u32le(count))
            return Error{ErrorCode::format, "truncated mdf block count"};
        if (count > kMaxRecordsPerBlock)
            return Error{ErrorCode::format, "mdf block count exceeds 5"};
        block.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i) {
            MdfRecord record;
            std::array<std::uint32_t, 7> header{};
            for (std::size_t slot = 0; slot < kHeaderOrder.size(); ++slot) {
                if (!reader.read_u32le(header[kHeaderOrder[slot]]))
                    return Error{ErrorCode::format, "truncated mdf record header"};
            }
            record.offset_x = static_cast<std::int32_t>(header[0]);
            record.offset_y = static_cast<std::int32_t>(header[1]);
            record.frame_count = header[2];
            record.field_0c = header[3];
            record.field_10 = header[4];
            record.field_14 = header[5];
            record.duration_ms = header[6];

            auto startsprite = read_string(reader);
            if (!startsprite) return startsprite.error();
            auto sprite = read_string(reader);
            if (!sprite) return sprite.error();
            record.startsprite = std::move(startsprite.value());
            record.sprite = std::move(sprite.value());

            std::uint32_t key_count = 0;
            if (!reader.read_u32le(key_count))
                return Error{ErrorCode::format, "truncated mdf key count"};
            const std::size_t remaining_words = reader.remaining().size() / 4;
            if (key_count > remaining_words / kKeyWords)
                return Error{ErrorCode::format, "mdf key count exceeds file"};
            record.keys.resize(key_count);
            for (MdfKey& key : record.keys) {
                for (std::size_t slot = 0; slot < kKeyOrder.size(); ++slot) {
                    if (!reader.read_u32le(key.words[kKeyOrder[slot]]))
                        return Error{ErrorCode::format, "truncated mdf key"};
                }
            }
            block.push_back(std::move(record));
        }
    }

    std::uint32_t trailer = 0;
    if (!reader.read_u32le(trailer))
        return Error{ErrorCode::format, "missing mdf trailer"};
    if (trailer != kTrailer)
        return Error{ErrorCode::format, "bad mdf trailer"};
    if (!reader.at_end())
        return Error{ErrorCode::format, "trailing mdf bytes"};
    return file;
}
} // namespace gl::assets
