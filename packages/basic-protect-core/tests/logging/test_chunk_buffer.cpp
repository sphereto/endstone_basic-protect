#include "logging/chunk_buffer.h"
#include "test_framework.h"

using basic_protect::BlockBox;
using basic_protect::BlockPosition;
using basic_protect::ChunkBuffer;
using basic_protect::Dimension;
using basic_protect::LogRecord;

namespace {

LogRecord record(std::int32_t x, std::int32_t y, std::int32_t z, std::int64_t time,
                 Dimension dimension = Dimension::Overworld)
{
    LogRecord made;
    made.x = x;
    made.y = y;
    made.z = z;
    made.time = time;
    made.dimension = dimension;
    return made;
}

} // namespace

TEST(bufferGroupsRecordsByChunk)
{
    ChunkBuffer buffer(100);
    CHECK(buffer.push(record(1, 64, 1, 1)));
    CHECK(buffer.push(record(2, 64, 2, 2)));   // same chunk
    CHECK(buffer.push(record(40, 64, 40, 3))); // another chunk
    CHECK_EQ(buffer.size(), std::size_t{3});
    CHECK_EQ(buffer.chunkCount(), std::size_t{2});
}

TEST(takeAllEmptiesTheBufferAndKeepsOrderInsideAChunk)
{
    ChunkBuffer buffer(100);
    buffer.push(record(1, 64, 1, 10));
    buffer.push(record(2, 64, 2, 20));
    buffer.push(record(3, 64, 3, 30));
    const auto taken = buffer.takeAll();
    CHECK_EQ(taken.size(), std::size_t{3});
    CHECK_EQ(taken[0].time, std::int64_t{10});
    CHECK_EQ(taken[1].time, std::int64_t{20});
    CHECK_EQ(taken[2].time, std::int64_t{30});
    CHECK_EQ(buffer.size(), std::size_t{0});
    CHECK_EQ(buffer.chunkCount(), std::size_t{0});
}

TEST(fullBufferDropsAndCounts)
{
    ChunkBuffer buffer(2);
    CHECK(buffer.push(record(0, 0, 0, 1)));
    CHECK(buffer.push(record(0, 0, 0, 2)));
    CHECK(!buffer.push(record(0, 0, 0, 3)));
    CHECK_EQ(buffer.size(), std::size_t{2});
    CHECK_EQ(buffer.dropped(), std::uint64_t{1});
}

TEST(putBackGoesAheadOfNewerRecordsInTheSameChunk)
{
    ChunkBuffer buffer(100);
    buffer.push(record(1, 64, 1, 10));
    buffer.push(record(2, 64, 2, 20));
    auto taken = buffer.takeAll();
    buffer.push(record(3, 64, 3, 30)); // arrives while the flush is running
    buffer.putBack(std::move(taken));  // the flush failed
    const auto again = buffer.takeAll();
    CHECK_EQ(again.size(), std::size_t{3});
    CHECK_EQ(again[0].time, std::int64_t{10});
    CHECK_EQ(again[1].time, std::int64_t{20});
    CHECK_EQ(again[2].time, std::int64_t{30});
}

TEST(putBackIgnoresTheSizeLimit)
{
    ChunkBuffer buffer(1);
    buffer.push(record(1, 64, 1, 10));
    auto taken = buffer.takeAll();
    buffer.push(record(2, 64, 2, 20));
    buffer.putBack(std::move(taken));
    CHECK_EQ(buffer.size(), std::size_t{2});
    CHECK_EQ(buffer.dropped(), std::uint64_t{0});
}

TEST(pendingInReturnsOnlyRecordsInsideTheBoxSortedByTime)
{
    ChunkBuffer buffer(100);
    buffer.push(record(5, 64, 5, 30));
    buffer.push(record(6, 64, 6, 10));
    buffer.push(record(100, 64, 100, 20));                // outside the box
    buffer.push(record(5, 64, 5, 25, Dimension::Nether)); // other dimension
    buffer.push(record(5, 200, 5, 40));                   // above the box
    const BlockBox box = BlockBox::around(BlockPosition{Dimension::Overworld, 5, 64, 5}, 10);
    const auto found = buffer.pendingIn(box);
    CHECK_EQ(found.size(), std::size_t{2});
    CHECK_EQ(found[0].time, std::int64_t{10});
    CHECK_EQ(found[1].time, std::int64_t{30});
}

TEST(pendingInWorksForABoxMuchBiggerThanTheBuffer)
{
    ChunkBuffer buffer(100);
    buffer.push(record(5, 64, 5, 1));
    buffer.push(record(-3000, 64, 3000, 2));
    const BlockBox box = BlockBox::around(BlockPosition{Dimension::Overworld, 0, 64, 0}, 5000);
    CHECK_EQ(buffer.pendingIn(box).size(), std::size_t{2});
}

TEST(pendingInFindsRecordsInNegativeChunks)
{
    ChunkBuffer buffer(100);
    buffer.push(record(-1, 64, -1, 1));
    const BlockBox box = BlockBox::around(BlockPosition{Dimension::Overworld, -1, 64, -1}, 0);
    CHECK_EQ(buffer.pendingIn(box).size(), std::size_t{1});
}
