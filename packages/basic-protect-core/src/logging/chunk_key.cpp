#include "logging/chunk_key.h"

#include <algorithm>
#include <limits>

namespace basic_protect {

namespace {

std::int32_t saturate(std::int64_t value)
{
    constexpr std::int64_t kLowest = std::numeric_limits<std::int32_t>::min();
    constexpr std::int64_t kHighest = std::numeric_limits<std::int32_t>::max();
    return static_cast<std::int32_t>(std::clamp(value, kLowest, kHighest));
}

} // namespace

std::string_view dimensionName(Dimension dimension)
{
    switch (dimension) {
    case Dimension::Overworld:
        return "overworld";
    case Dimension::Nether:
        return "nether";
    case Dimension::End:
        return "end";
    }
    return "unknown";
}

ChunkKey ChunkKey::fromBlock(Dimension dimension, std::int32_t x, std::int32_t z)
{
    // Right shift of a negative number rounds toward minus infinity (guaranteed since C++20), which is what a chunk
    // grid needs. kChunkSize is 16, so the shift is 4.
    static_assert(kChunkSize == 16, "fromBlock shifts by 4");
    return ChunkKey{dimension, x >> 4, z >> 4};
}

std::size_t ChunkKeyHash::operator()(const ChunkKey &key) const noexcept
{
    std::uint64_t value = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(key.chunk_x)) << 32) |
                          static_cast<std::uint32_t>(key.chunk_z);
    value ^= static_cast<std::uint64_t>(key.dimension) * 0x9E3779B97F4A7C15ULL;
    value ^= value >> 33;
    value *= 0xFF51AFD7ED558CCDULL;
    value ^= value >> 33;
    return static_cast<std::size_t>(value);
}

BlockBox BlockBox::around(const BlockPosition &center, std::int32_t radius)
{
    const std::int64_t reach = std::max<std::int32_t>(radius, 0);
    return BlockBox{center.dimension,
                    saturate(std::int64_t{center.x} - reach),
                    saturate(std::int64_t{center.y} - reach),
                    saturate(std::int64_t{center.z} - reach),
                    saturate(std::int64_t{center.x} + reach),
                    saturate(std::int64_t{center.y} + reach),
                    saturate(std::int64_t{center.z} + reach)};
}

bool BlockBox::contains(std::int32_t x, std::int32_t y, std::int32_t z) const
{
    return x >= min_x && x <= max_x && y >= min_y && y <= max_y && z >= min_z && z <= max_z;
}

std::uint64_t BlockBox::chunkCount() const
{
    const std::uint64_t width = static_cast<std::uint64_t>(std::int64_t{max_x >> 4} - (min_x >> 4)) + 1;
    const std::uint64_t depth = static_cast<std::uint64_t>(std::int64_t{max_z >> 4} - (min_z >> 4)) + 1;
    return width * depth;
}

} // namespace basic_protect
