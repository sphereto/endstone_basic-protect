/// @file chunk_key.h
/// Positions, dimensions and the chunk grid. The chunk is the unit the write buffer and the database index by.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace basic_protect {

/// The plugin maps Endstone's dimension to these numbers; they are stored in the database, so never renumber them.
enum class Dimension : std::uint8_t {
    Overworld = 0,
    Nether = 1,
    End = 2,
};

[[nodiscard]] std::string_view dimensionName(Dimension dimension);

inline constexpr int kChunkSize = 16;

struct BlockPosition {
    Dimension dimension = Dimension::Overworld;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t z = 0;
};

struct ChunkKey {
    Dimension dimension = Dimension::Overworld;
    std::int32_t chunk_x = 0;
    std::int32_t chunk_z = 0;

    /// Negative coordinates round down: block x = -1 is in chunk -1, not chunk 0.
    [[nodiscard]] static ChunkKey fromBlock(Dimension dimension, std::int32_t x, std::int32_t z);

    [[nodiscard]] bool operator==(const ChunkKey &other) const = default;
};

struct ChunkKeyHash {
    [[nodiscard]] std::size_t operator()(const ChunkKey &key) const noexcept;
};

/// An inclusive cuboid of blocks in one dimension.
struct BlockBox {
    Dimension dimension = Dimension::Overworld;
    std::int32_t min_x = 0;
    std::int32_t min_y = 0;
    std::int32_t min_z = 0;
    std::int32_t max_x = 0;
    std::int32_t max_y = 0;
    std::int32_t max_z = 0;

    /// The cube of blocks within `radius` of a position (a negative radius is treated as 0). Saturates at the
    /// limits of the coordinate type instead of overflowing.
    [[nodiscard]] static BlockBox around(const BlockPosition &center, std::int32_t radius);

    [[nodiscard]] bool contains(std::int32_t x, std::int32_t y, std::int32_t z) const;

    /// How many chunk columns the box touches.
    [[nodiscard]] std::uint64_t chunkCount() const;
};

} // namespace basic_protect
