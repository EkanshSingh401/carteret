#pragma once
#include "wire.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>

// Exact message sizes, counting the type byte but not the length prefix.
inline constexpr size_t kStockDirectorySize = 39;
inline constexpr size_t kAddOrderSize = 36;
inline constexpr size_t kAddOrderWithFirmSize = 40;

// Widths of the text fields, which are padded on the right with spaces.
inline constexpr size_t kStockWidth = 8;
inline constexpr size_t kFirmWidth = 4;

// Offsets count from the type byte. These are the same in every message here.
inline constexpr size_t kTypeOffset = 0;
inline constexpr size_t kLocateOffset = 1;
inline constexpr size_t kTimestampOffset = 5;

// Stock directory (R) offsets.
inline constexpr size_t kDirectoryStockOffset = 11;

// Add order (A and F) offsets. Only F is long enough to have a firm.
inline constexpr size_t kAddReferenceOffset = 11;
inline constexpr size_t kAddSideOffset = 19;
inline constexpr size_t kAddSharesOffset = 20;
inline constexpr size_t kAddStockOffset = 24;
inline constexpr size_t kAddPriceOffset = 32;
inline constexpr size_t kAddFirmOffset = 36;

// Links a locate code to its stock symbol for the day.
struct StockDirectory {
    uint16_t locate = 0;
    uint64_t timestamp = 0;    // nanoseconds since midnight
    std::array<char, kStockWidth> stock = {};
};

// A new order. Values are exactly as sent; the book decides if they are valid.
struct AddOrder {
    uint16_t locate = 0;
    uint64_t timestamp = 0;    // nanoseconds since midnight
    uint64_t reference = 0;    // later messages name the order by this
    char side = 0;             // 'B' or 'S' when valid
    uint32_t shares = 0;
    std::array<char, kStockWidth> stock = {};
    uint32_t price = 0;        // 4 implied decimals: 1234500 is 123.4500
    std::array<char, kFirmWidth> firm = {' ', ' ', ' ', ' '};    // blank for A
};

// Copies a fixed-width text field, keeping its padding.
template <size_t Width>
std::array<char, Width> read_text(const uint8_t* bytes) {
    std::array<char, Width> text;
    std::memcpy(text.data(), bytes, Width);
    return text;
}

// Decodes an R message, or returns nullopt if the size or type is wrong.
inline std::optional<StockDirectory> decode_stock_directory(
    std::span<const uint8_t> message) {
    // Size goes first because an empty message has no type byte to read.
    if (message.size() != kStockDirectorySize || message[kTypeOffset] != 'R') {
        return std::nullopt;
    }

    const uint8_t* bytes = message.data();

    StockDirectory directory;
    directory.locate = read_u16(bytes + kLocateOffset);
    directory.timestamp = read_u48(bytes + kTimestampOffset);
    directory.stock = read_text<kStockWidth>(bytes + kDirectoryStockOffset);

    return directory;
}

// Decodes an A or F message, or returns nullopt if the size or type is wrong.
inline std::optional<AddOrder> decode_add_order(std::span<const uint8_t> message) {
    // Each type is tied to its own size, so an F cut to 36 bytes is rejected.
    const bool is_without_firm =
        message.size() == kAddOrderSize && message[kTypeOffset] == 'A';
    const bool is_with_firm =
        message.size() == kAddOrderWithFirmSize && message[kTypeOffset] == 'F';

    if (!is_without_firm && !is_with_firm) {
        return std::nullopt;
    }

    const uint8_t* bytes = message.data();

    AddOrder order;
    order.locate = read_u16(bytes + kLocateOffset);
    order.timestamp = read_u48(bytes + kTimestampOffset);
    order.reference = read_u64(bytes + kAddReferenceOffset);
    order.side = static_cast<char>(bytes[kAddSideOffset]);
    order.shares = read_u32(bytes + kAddSharesOffset);
    order.stock = read_text<kStockWidth>(bytes + kAddStockOffset);
    order.price = read_u32(bytes + kAddPriceOffset);

    if (is_with_firm) {
        order.firm = read_text<kFirmWidth>(bytes + kAddFirmOffset);
    }

    return order;
}
