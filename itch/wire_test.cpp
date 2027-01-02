#include "wire.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

// clang-tidy cannot see that ASSERT_TRUE stops the test on an empty optional.
// NOLINTBEGIN(bugprone-unchecked-optional-access)

// Files are vectors because ASan catches reads past the end of a heap block.
using Bytes = std::vector<uint8_t>;

// Checks that the reader has stopped for the expected reason.
void expect_stop(FrameReader& reader, StopReason expected) {
    EXPECT_FALSE(reader.next_message());
    EXPECT_EQ(reader.stop_reason(), expected);
}

// Every byte differs, so a wrong byte order cannot pass by luck.
TEST(Wire, ReadU16) {
    const Bytes bytes = {0x81, 0x02};
    EXPECT_EQ(read_u16(bytes.data()), 0x8102);
}

// The high bit is set to catch accidental sign extension.
TEST(Wire, ReadU32) {
    const Bytes bytes = {0x81, 0x02, 0x03, 0x04};
    EXPECT_EQ(read_u32(bytes.data()), 0x81020304);
}

// The buffer is exactly 6 bytes, so ASan catches a read of 8.
TEST(Wire, ReadU48) {
    const Bytes bytes = {0x81, 0x02, 0x03, 0x04, 0x05, 0x06};
    EXPECT_EQ(read_u48(bytes.data()), 0x810203040506);
}

// Same checks as above, at full width.
TEST(Wire, ReadU64) {
    const Bytes bytes = {0x81, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    EXPECT_EQ(read_u64(bytes.data()), 0x8102030405060708);
}

// The buffer is aligned to 8, so one byte in is unaligned for every width.
TEST(Wire, ReadUnaligned) {
    alignas(8) const uint8_t bytes[] = {0xFF, 0x01, 0x02, 0x03, 0x04,
                                        0x05, 0x06, 0x07, 0x08};
    EXPECT_EQ(read_u16(bytes + 1), 0x0102);
    EXPECT_EQ(read_u32(bytes + 1), 0x01020304);
    EXPECT_EQ(read_u48(bytes + 1), 0x010203040506);
    EXPECT_EQ(read_u64(bytes + 1), 0x0102030405060708);
}

// Different sizes prove that each length drives its own step.
TEST(Wire, TwoMessagesThenEndMarker) {
    const Bytes file = {0x00, 0x03, 'A', 'B', 'C', 0x00, 0x01, 'D', 0x00, 0x00};
    FrameReader reader(file);

    const auto first = reader.next_message();
    ASSERT_TRUE(first);
    EXPECT_EQ(Bytes(first->begin(), first->end()), (Bytes{'A', 'B', 'C'}));
    EXPECT_EQ(reader.stop_reason(), StopReason::None);

    const auto second = reader.next_message();
    ASSERT_TRUE(second);
    EXPECT_EQ(Bytes(second->begin(), second->end()), Bytes{'D'});
    EXPECT_EQ(reader.stop_reason(), StopReason::None);

    expect_stop(reader, StopReason::EndMarker);
}

// The bytes after the marker form a valid message, so reading on would show.
TEST(Wire, BytesAfterEndMarkerIgnored) {
    const Bytes file = {0x00, 0x00, 0x00, 0x01, 'A'};
    FrameReader reader(file);
    expect_stop(reader, StopReason::EndMarker);
    expect_stop(reader, StopReason::EndMarker);
}

// A missing end marker is not damage if the last message is whole.
TEST(Wire, FileEndsAfterMessage) {
    const Bytes file = {0x00, 0x02, 'A', 'B'};
    FrameReader reader(file);
    EXPECT_TRUE(reader.next_message());
    expect_stop(reader, StopReason::EndOfBytes);
}

// An empty file ends between messages, so it is not truncated.
TEST(Wire, EmptyFile) {
    FrameReader reader(std::span<const uint8_t>{});
    expect_stop(reader, StopReason::EndOfBytes);
}

// One byte is not enough to know the length.
TEST(Wire, CutInsideLength) {
    const Bytes file = {0x00, 0x01, 'A', 0x00};
    FrameReader reader(file);
    EXPECT_TRUE(reader.next_message());
    expect_stop(reader, StopReason::Truncated);
}

// Covers both one byte short and no message bytes at all.
TEST(Wire, CutInsideMessage) {
    const Bytes one_byte_short = {0x00, 0x03, 'A', 'B'};
    FrameReader short_reader(one_byte_short);
    expect_stop(short_reader, StopReason::Truncated);

    const Bytes length_only = {0x00, 0x03};
    FrameReader length_only_reader(length_only);
    expect_stop(length_only_reader, StopReason::Truncated);
}

// Every reason must stick, however often the caller asks again.
TEST(Wire, StaysStopped) {
    const Bytes end_marker = {0x00, 0x00};
    const Bytes no_bytes = {};
    const Bytes truncated = {0x00};

    FrameReader marker_reader(end_marker);
    FrameReader empty_reader(no_bytes);
    FrameReader truncated_reader(truncated);

    for (int attempt = 0; attempt < 3; ++attempt) {
        expect_stop(marker_reader, StopReason::EndMarker);
        expect_stop(empty_reader, StopReason::EndOfBytes);
        expect_stop(truncated_reader, StopReason::Truncated);
    }
}

// Comparing addresses, not contents, is what proves nothing was copied.
TEST(Wire, ViewPointsIntoFile) {
    const Bytes file = {0x00, 0x02, 'A', 'B'};
    FrameReader reader(file);
    const auto message = reader.next_message();
    ASSERT_TRUE(message);
    EXPECT_EQ(message->data(), file.data() + 2);
    EXPECT_EQ(message->size(), 2);
}

// NOLINTEND(bugprone-unchecked-optional-access)
