// Release builds define NDEBUG, which would silently turn every assert off.
#undef NDEBUG
#include <cassert>

#include "wire.hpp"

#include <cstdint>
#include <iostream>
#include <vector>

// Files are vectors because ASan catches reads past the end of a heap block.
using Bytes = std::vector<uint8_t>;

// Asserts that the reader has stopped for the expected reason.
void expect_stop(FrameReader& reader, StopReason expected) {
    assert(!reader.next_message());
    assert(reader.stop_reason() == expected);
}

// Every byte differs, so a wrong byte order cannot pass by luck.
void test_read_u16() {
    const Bytes bytes = {0x81, 0x02};
    assert(read_u16(bytes.data()) == 0x8102);
}

// The high bit is set to catch accidental sign extension.
void test_read_u32() {
    const Bytes bytes = {0x81, 0x02, 0x03, 0x04};
    assert(read_u32(bytes.data()) == 0x81020304);
}

// The buffer is exactly 6 bytes, so ASan catches a read of 8.
void test_read_u48() {
    const Bytes bytes = {0x81, 0x02, 0x03, 0x04, 0x05, 0x06};
    assert(read_u48(bytes.data()) == 0x810203040506);
}

// Same checks as above, at full width.
void test_read_u64() {
    const Bytes bytes = {0x81, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    assert(read_u64(bytes.data()) == 0x8102030405060708);
}

// The buffer is aligned to 8, so one byte in is unaligned for every width.
void test_read_unaligned() {
    alignas(8) const uint8_t bytes[] = {0xFF, 0x01, 0x02, 0x03, 0x04,
                                        0x05, 0x06, 0x07, 0x08};
    assert(read_u16(bytes + 1) == 0x0102);
    assert(read_u32(bytes + 1) == 0x01020304);
    assert(read_u48(bytes + 1) == 0x010203040506);
    assert(read_u64(bytes + 1) == 0x0102030405060708);
}

// Different sizes prove that each length drives its own step.
void test_two_messages_then_end_marker() {
    const Bytes file = {0x00, 0x03, 'A', 'B', 'C', 0x00, 0x01, 'D', 0x00, 0x00};
    FrameReader reader(file);

    const auto first = reader.next_message();
    assert(first);
    assert(Bytes(first->begin(), first->end()) == (Bytes{'A', 'B', 'C'}));
    assert(reader.stop_reason() == StopReason::None);

    const auto second = reader.next_message();
    assert(second);
    assert(Bytes(second->begin(), second->end()) == Bytes{'D'});
    assert(reader.stop_reason() == StopReason::None);

    expect_stop(reader, StopReason::EndMarker);
}

// The bytes after the marker form a valid message, so reading on would show.
void test_bytes_after_end_marker_ignored() {
    const Bytes file = {0x00, 0x00, 0x00, 0x01, 'A'};
    FrameReader reader(file);
    expect_stop(reader, StopReason::EndMarker);
    expect_stop(reader, StopReason::EndMarker);
}

// A missing end marker is not damage if the last message is whole.
void test_file_ends_after_message() {
    const Bytes file = {0x00, 0x02, 'A', 'B'};
    FrameReader reader(file);
    assert(reader.next_message());
    expect_stop(reader, StopReason::EndOfBytes);
}

// An empty file ends between messages, so it is not truncated.
void test_empty_file() {
    FrameReader reader(std::span<const uint8_t>{});
    expect_stop(reader, StopReason::EndOfBytes);
}

// One byte is not enough to know the length.
void test_cut_inside_length() {
    const Bytes file = {0x00, 0x01, 'A', 0x00};
    FrameReader reader(file);
    assert(reader.next_message());
    expect_stop(reader, StopReason::Truncated);
}

// Covers both one byte short and no message bytes at all.
void test_cut_inside_message() {
    const Bytes one_byte_short = {0x00, 0x03, 'A', 'B'};
    FrameReader short_reader(one_byte_short);
    expect_stop(short_reader, StopReason::Truncated);

    const Bytes length_only = {0x00, 0x03};
    FrameReader length_only_reader(length_only);
    expect_stop(length_only_reader, StopReason::Truncated);
}

// Every reason must stick, however often the caller asks again.
void test_stays_stopped() {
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
void test_view_points_into_file() {
    const Bytes file = {0x00, 0x02, 'A', 'B'};
    FrameReader reader(file);
    const auto message = reader.next_message();
    assert(message);
    assert(message->data() == file.data() + 2);
    assert(message->size() == 2);
}

// Runs every case; the first failed assert aborts the program.
int main() {
    test_read_u16();
    test_read_u32();
    test_read_u48();
    test_read_u64();
    test_read_unaligned();
    test_two_messages_then_end_marker();
    test_bytes_after_end_marker_ignored();
    test_file_ends_after_message();
    test_empty_file();
    test_cut_inside_length();
    test_cut_inside_message();
    test_stays_stopped();
    test_view_points_into_file();
    std::cout << "wire passed\n";
}
