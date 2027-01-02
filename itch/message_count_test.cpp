#include "message_count.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

// Files are vectors because ASan catches reads past the end of a heap block.
using Bytes = std::vector<uint8_t>;

// Adds a length and a message that is all zeros apart from its type.
void append_message(Bytes& file, char type, uint8_t size) {
    file.push_back(0);
    file.push_back(size);
    file.push_back(static_cast<uint8_t>(type));
    file.insert(file.end(), size - 1, 0);
}

// Adds a system event, whose code is its last byte.
void append_event(Bytes& file, char code) {
    append_message(file, 'S', 12);
    file.back() = static_cast<uint8_t>(code);
}

// Adds the zero length that marks the end of a file.
void append_end_marker(Bytes& file) {
    file.insert(file.end(), 2, 0);
}

// Different counts per type, so a count under the wrong type would show.
TEST(MessageCount, CountsEachType) {
    Bytes file;
    append_message(file, 'A', 36);
    append_message(file, 'D', 19);
    append_message(file, 'A', 36);
    append_message(file, 'A', 36);
    append_message(file, 'D', 19);
    append_message(file, 'H', 25);
    append_end_marker(file);

    const MessageCounts counts = count_messages(file);
    EXPECT_EQ(counts.total, 6);
    EXPECT_EQ(counts.by_type['A'], 3);
    EXPECT_EQ(counts.by_type['D'], 2);
    EXPECT_EQ(counts.by_type['H'], 1);
    EXPECT_EQ(counts.by_type['h'], 0);
    EXPECT_EQ(counts.unknown_type, 0);
    EXPECT_EQ(counts.wrong_length, 0);
    EXPECT_TRUE(counts.is_complete);
}

/* 0xFF checks that a high byte is handled, and 'a' that case matters. The D at
the end proves that counting carries on after a bad message. */
TEST(MessageCount, UnknownTypes) {
    Bytes file;
    append_message(file, 'a', 36);
    append_message(file, '\xFF', 1);
    append_message(file, 'D', 19);
    append_end_marker(file);

    const MessageCounts counts = count_messages(file);
    EXPECT_EQ(counts.total, 3);
    EXPECT_EQ(counts.unknown_type, 2);
    EXPECT_EQ(counts.wrong_length, 0);
    EXPECT_EQ(counts.by_type['a'], 0);
    EXPECT_EQ(counts.by_type[0xFF], 0);
    EXPECT_EQ(counts.by_type['D'], 1);
    EXPECT_TRUE(counts.is_complete);
}

// Too short, too long and type byte only, with one good A among them.
TEST(MessageCount, WrongLengths) {
    Bytes file;
    append_message(file, 'A', 35);
    append_message(file, 'A', 36);
    append_message(file, 'A', 37);
    append_message(file, 'P', 1);
    append_end_marker(file);

    const MessageCounts counts = count_messages(file);
    EXPECT_EQ(counts.total, 4);
    EXPECT_EQ(counts.wrong_length, 3);
    EXPECT_EQ(counts.unknown_type, 0);
    EXPECT_EQ(counts.by_type['A'], 1);
    EXPECT_EQ(counts.by_type['P'], 0);
    EXPECT_TRUE(counts.is_complete);
}

// The marker is enough by itself, with no final event before it.
TEST(MessageCount, CompleteAtEndMarker) {
    Bytes file;
    append_message(file, 'D', 19);
    append_end_marker(file);
    EXPECT_TRUE(count_messages(file).is_complete);
}

// Some files have no marker, so the final event has to be enough.
TEST(MessageCount, CompleteAfterFinalEvent) {
    Bytes file;
    append_message(file, 'D', 19);
    append_event(file, 'C');
    EXPECT_TRUE(count_messages(file).is_complete);
}

// Each file ends neatly between messages, but not right after a final event.
TEST(MessageCount, IncompleteWithoutFinalEvent) {
    EXPECT_FALSE(count_messages(Bytes{}).is_complete);

    Bytes no_event;
    append_message(no_event, 'D', 19);
    EXPECT_FALSE(count_messages(no_event).is_complete);

    Bytes other_event;
    append_event(other_event, 'E');
    EXPECT_FALSE(count_messages(other_event).is_complete);

    Bytes event_not_last;
    append_event(event_not_last, 'C');
    append_message(event_not_last, 'D', 19);
    EXPECT_FALSE(count_messages(event_not_last).is_complete);

    // 'C' is at the right offset, but the extra byte makes the event invalid.
    Bytes event_too_long;
    append_message(event_too_long, 'S', 13);
    event_too_long[event_too_long.size() - 2] = 'C';
    EXPECT_FALSE(count_messages(event_too_long).is_complete);
}

// A cut-off message means lost data, even straight after the final event.
TEST(MessageCount, IncompleteWhenTruncated) {
    Bytes cut_message;
    append_message(cut_message, 'D', 19);
    cut_message.pop_back();
    const MessageCounts counts = count_messages(cut_message);
    EXPECT_FALSE(counts.is_complete);
    EXPECT_EQ(counts.total, 0);

    Bytes cut_after_event;
    append_event(cut_after_event, 'C');
    cut_after_event.push_back(0);
    EXPECT_FALSE(count_messages(cut_after_event).is_complete);
}
