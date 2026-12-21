#include "logging/chunk_key.h"
#include "test_framework.h"

#include <limits>

using basic_protect::BlockBox;
using basic_protect::BlockPosition;
using basic_protect::ChunkKey;
using basic_protect::Dimension;

TEST(negativeCoordinatesFallIntoNegativeChunks)
{
    CHECK(ChunkKey::fromBlock(Dimension::Overworld, 0, 0) == (ChunkKey{Dimension::Overworld, 0, 0}));
    CHECK(ChunkKey::fromBlock(Dimension::Overworld, 15, 15) == (ChunkKey{Dimension::Overworld, 0, 0}));
    CHECK(ChunkKey::fromBlock(Dimension::Overworld, 16, -1) == (ChunkKey{Dimension::Overworld, 1, -1}));
    CHECK(ChunkKey::fromBlock(Dimension::Nether, -16, -17) == (ChunkKey{Dimension::Nether, -1, -2}));
}

TEST(chunkKeysOfDifferentDimensionsAreDifferent)
{
    CHECK(!(ChunkKey::fromBlock(Dimension::Overworld, 5, 5) == ChunkKey::fromBlock(Dimension::Nether, 5, 5)));
    const basic_protect::ChunkKeyHash hash;
    CHECK(hash(ChunkKey{Dimension::Overworld, 1, 2}) != hash(ChunkKey{Dimension::Overworld, 2, 1}));
}

TEST(boxAroundAPositionIsACube)
{
    const BlockBox box = BlockBox::around(BlockPosition{Dimension::Nether, 10, 64, -10}, 5);
    CHECK(box.dimension == Dimension::Nether);
    CHECK(box.contains(5, 59, -15));
    CHECK(box.contains(15, 69, -5));
    CHECK(!box.contains(16, 64, -10));
    CHECK(!box.contains(10, 64, -16));
}

TEST(boxAroundSaturatesInsteadOfOverflowing)
{
    constexpr auto kMax = std::numeric_limits<std::int32_t>::max();
    constexpr auto kMin = std::numeric_limits<std::int32_t>::min();
    const BlockBox box = BlockBox::around(BlockPosition{Dimension::Overworld, kMax - 1, kMin + 1, 0}, 100);
    CHECK_EQ(box.max_x, kMax);
    CHECK_EQ(box.min_y, kMin);
}

TEST(negativeRadiusActsLikeZero)
{
    const BlockBox box = BlockBox::around(BlockPosition{Dimension::Overworld, 3, 4, 5}, -7);
    CHECK(box.contains(3, 4, 5));
    CHECK(!box.contains(4, 4, 5));
}

TEST(chunkCountCoversEveryTouchedColumn)
{
    CHECK_EQ(BlockBox::around(BlockPosition{Dimension::Overworld, 8, 64, 8}, 1).chunkCount(), std::uint64_t{1});
    CHECK_EQ(BlockBox::around(BlockPosition{Dimension::Overworld, 0, 64, 0}, 1).chunkCount(), std::uint64_t{4});
    CHECK_EQ(BlockBox::around(BlockPosition{Dimension::Overworld, 0, 64, 0}, 16).chunkCount(), std::uint64_t{9});
}
