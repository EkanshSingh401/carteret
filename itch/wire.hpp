#pragma once
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>

// The readers below always swap, which is only right on a little-endian machine.
static_assert(std::endian::native == std::endian::little);

// Reads a 2-byte big-endian number. memcpy because fields can be unaligned.
inline uint16_t read_u16(const uint8_t* bytes) {
    uint16_t value;
    std::memcpy(&value, bytes, sizeof(value));
    return __builtin_bswap16(value);
}

// Reads a 4-byte big-endian number.
inline uint32_t read_u32(const uint8_t* bytes) {
    uint32_t value;
    std::memcpy(&value, bytes, sizeof(value));
    return __builtin_bswap32(value);
}

/* Reads a 6-byte big-endian number. Copying exactly 6 bytes keeps the read
inside the field; the swap leaves the 2 unused bytes at the bottom, so shift. */
inline uint64_t read_u48(const uint8_t* bytes) {
    uint64_t value = 0;
    std::memcpy(&value, bytes, 6);
    return __builtin_bswap64(value) >> 16U;
}

// Reads an 8-byte big-endian number.
inline uint64_t read_u64(const uint8_t* bytes) {
    uint64_t value;
    std::memcpy(&value, bytes, sizeof(value));
    return __builtin_bswap64(value);
}

// Why a FrameReader stopped. None means it has not stopped yet.
enum class StopReason : uint8_t { None, EndMarker, EndOfBytes, Truncated };

/* Splits an ITCH file into messages. It only views the bytes, so the buffer
must outlive both the reader and every message it returns. */
class FrameReader {
public:
    // Starts at the first byte of the file.
    explicit FrameReader(std::span<const uint8_t> file) : file_(file) {}

    // Returns the next message without its length, or nullopt once stopped.
    std::optional<std::span<const uint8_t>> next_message() {
        if (stop_reason_ != StopReason::None) {
            return std::nullopt;
        }

        const size_t bytes_left = file_.size() - position_;

        if (bytes_left == 0) {
            return stop(StopReason::EndOfBytes);
        }

        if (bytes_left < kLengthSize) {
            return stop(StopReason::Truncated);
        }

        const size_t message_size = read_u16(file_.data() + position_);

        if (message_size == 0) {
            return stop(StopReason::EndMarker);
        }

        // Subtracting is safe: the check above left at least kLengthSize bytes.
        if (message_size > bytes_left - kLengthSize) {
            return stop(StopReason::Truncated);
        }

        const auto message = file_.subspan(position_ + kLengthSize, message_size);

        // Trust only the length, so unknown message types are skipped correctly.
        position_ += kLengthSize + message_size;

        return message;
    }

    // Tells a clean end of file apart from a damaged one.
    StopReason stop_reason() const { return stop_reason_; }

private:
    static constexpr size_t kLengthSize = sizeof(uint16_t);

    // Records the reason once; next_message() checks it first, so it is final.
    std::nullopt_t stop(StopReason reason) {
        stop_reason_ = reason;
        return std::nullopt;
    }

    std::span<const uint8_t> file_;
    size_t position_ = 0;    // always at the start of a length
    StopReason stop_reason_ = StopReason::None;
};
