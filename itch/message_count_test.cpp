// Release builds define NDEBUG, which would silently turn every assert off.
#undef NDEBUG
#include <cassert>

#include "message_count.hpp"

#include <cstdint>
#include <iostream>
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
void test_counts_each_type() {
    Bytes file;
    append_message(file, 'A', 36);
    append_message(file, 'D', 19);
    append_message(file, 'A', 36);
    append_message(file, 'A', 36);
    append_message(file, 'D', 19);
    append_message(file, 'H', 25);
    append_end_marker(file);

    const MessageCounts counts = count_messages(file);
    assert(counts.total == 6);
    assert(counts.by_type['A'] == 3);
    assert(counts.by_type['D'] == 2);
    assert(counts.by_type['H'] == 1);
    assert(counts.by_type['h'] == 0);
    assert(counts.unknown_type == 0);
    assert(counts.wrong_length == 0);
    assert(counts.is_complete);
}

/* 0xFF checks that a high byte is handled, and 'a' that case matters. The D at
the end proves that counting carries on after a bad message. */
void test_unknown_types() {
    Bytes file;
    append_message(file, 'a', 36);
    append_message(file, '\xFF', 1);
    append_message(file, 'D', 19);
    append_end_marker(file);

    const MessageCounts counts = count_messages(file);
    assert(counts.total == 3);
    assert(counts.unknown_type == 2);
    assert(counts.wrong_length == 0);
    assert(counts.by_type['a'] == 0);
    assert(counts.by_type[0xFF] == 0);
    assert(counts.by_type['D'] == 1);
    assert(counts.is_complete);
}

// Too short, too long and type byte only, with one good A among them.
void test_wrong_lengths() {
    Bytes file;
    append_message(file, 'A', 35);
    append_message(file, 'A', 36);
    append_message(file, 'A', 37);
    append_message(file, 'P', 1);
    append_end_marker(file);

    const MessageCounts counts = count_messages(file);
    assert(counts.total == 4);
    assert(counts.wrong_length == 3);
    assert(counts.unknown_type == 0);
    assert(counts.by_type['A'] == 1);
    assert(counts.by_type['P'] == 0);
    assert(counts.is_complete);
}

// The marker is enough by itself, with no final event before it.
void test_complete_at_end_marker() {
    Bytes file;
    append_message(file, 'D', 19);
    append_end_marker(file);
    assert(count_messages(file).is_complete);
}

// Some files have no marker, so the final event has to be enough.
void test_complete_after_final_event() {
    Bytes file;
    append_message(file, 'D', 19);
    append_event(file, 'C');
    assert(count_messages(file).is_complete);
}

// Each file ends neatly between messages, but not right after a final event.
void test_incomplete_without_final_event() {
    assert(!count_messages(Bytes{}).is_complete);

    Bytes no_event;
    append_message(no_event, 'D', 19);
    assert(!count_messages(no_event).is_complete);

    Bytes other_event;
    append_event(other_event, 'E');
    assert(!count_messages(other_event).is_complete);

    Bytes event_not_last;
    append_event(event_not_last, 'C');
    append_message(event_not_last, 'D', 19);
    assert(!count_messages(event_not_last).is_complete);

    // 'C' is at the right offset, but the extra byte makes the event invalid.
    Bytes event_too_long;
    append_message(event_too_long, 'S', 13);
    event_too_long[event_too_long.size() - 2] = 'C';
    assert(!count_messages(event_too_long).is_complete);
}

// A cut-off message means lost data, even straight after the final event.
void test_incomplete_when_truncated() {
    Bytes cut_message;
    append_message(cut_message, 'D', 19);
    cut_message.pop_back();
    const MessageCounts counts = count_messages(cut_message);
    assert(!counts.is_complete);
    assert(counts.total == 0);

    Bytes cut_after_event;
    append_event(cut_after_event, 'C');
    cut_after_event.push_back(0);
    assert(!count_messages(cut_after_event).is_complete);
}

// Runs every case; the first failed assert aborts the program.
int main() {
    test_counts_each_type();
    test_unknown_types();
    test_wrong_lengths();
    test_complete_at_end_marker();
    test_complete_after_final_event();
    test_incomplete_without_final_event();
    test_incomplete_when_truncated();
    std::cout << "message_count passed\n";
}
