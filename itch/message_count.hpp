#pragma once
#include "messages.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>

/* What a file contains. Every message lands in exactly one of by_type,
unknown_type or wrong_length, so those always add up to total. */
struct MessageCounts {
    uint64_t total = 0;
    std::array<uint64_t, 256> by_type = {};    // indexed by the type byte
    uint64_t unknown_type = 0;
    uint64_t wrong_length = 0;    // known type, but not its exact size
    bool is_complete = false;     // false if the end of the file is missing
};

// True for the system event that NASDAQ sends after all other messages.
inline bool is_end_of_messages(std::span<const uint8_t> message) {
    return has_type_and_size(message, 'S') && message[kEventCodeOffset] == 'C';
}

// Counts every message in a file. Bad ones are counted, then skipped.
inline MessageCounts count_messages(std::span<const uint8_t> file) {
    MessageCounts counts;
    FrameReader reader(file);
    bool last_was_end_of_messages = false;

    while (const auto message = reader.next_message()) {
        ++counts.total;

        // Safe to read: FrameReader never returns an empty message.
        const uint8_t type = (*message)[kTypeOffset];
        const auto size = expected_size(static_cast<char>(type));

        if (!size) {
            ++counts.unknown_type;
        } else if (message->size() != *size) {
            ++counts.wrong_length;
        } else {
            ++counts.by_type[type];
        }

        // Overwritten every time, so only the very last message matters.
        last_was_end_of_messages = is_end_of_messages(*message);
    }

    // Without an end marker, only the final event proves nothing is missing.
    counts.is_complete = reader.stop_reason() == StopReason::EndMarker ||
                         (reader.stop_reason() == StopReason::EndOfBytes &&
                          last_was_end_of_messages);

    return counts;
}
