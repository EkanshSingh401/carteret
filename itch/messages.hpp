#pragma once
#include "wire.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>

// Widths of the text fields, which are padded on the right with spaces.
inline constexpr size_t kStockWidth = 8;
inline constexpr size_t kFirmWidth = 4;

// Offsets count from the type byte. These are the same in every message here.
inline constexpr size_t kTypeOffset = 0;
inline constexpr size_t kLocateOffset = 1;
inline constexpr size_t kTimestampOffset = 5;

// System event (S) offset.
inline constexpr size_t kEventCodeOffset = 11;

// Stock directory (R) offsets.
inline constexpr size_t kDirectoryStockOffset = 11;

// Add order (A and F) offsets. Only F is long enough to have a firm.
inline constexpr size_t kAddReferenceOffset = 11;
inline constexpr size_t kAddSideOffset = 19;
inline constexpr size_t kAddSharesOffset = 20;
inline constexpr size_t kAddStockOffset = 24;
inline constexpr size_t kAddPriceOffset = 32;
inline constexpr size_t kAddFirmOffset = 36;

// Order executed (E and C) offsets. Only C has printable and price.
inline constexpr size_t kExecuteReferenceOffset = 11;
inline constexpr size_t kExecuteSharesOffset = 19;
inline constexpr size_t kExecutePrintableOffset = 31;
inline constexpr size_t kExecutePriceOffset = 32;

// Order cancel (X) offsets.
inline constexpr size_t kCancelReferenceOffset = 11;
inline constexpr size_t kCancelSharesOffset = 19;

// Order delete (D) offset.
inline constexpr size_t kDeleteReferenceOffset = 11;

// Order replace (U) offsets.
inline constexpr size_t kReplaceOldReferenceOffset = 11;
inline constexpr size_t kReplaceNewReferenceOffset = 19;
inline constexpr size_t kReplaceSharesOffset = 27;
inline constexpr size_t kReplacePriceOffset = 31;

/* The only table of message sizes, counting the type byte but not the length
prefix. Returns nullopt for an unknown type. Case matters: H and h differ. */
constexpr std::optional<size_t> expected_size(char type) {
    switch (type) {
        case 'S': return 12;    // system event
        case 'R': return 39;    // stock directory
        case 'H': return 25;    // trading action
        case 'Y': return 20;    // short sale restriction
        case 'L': return 26;    // market participant position
        case 'V': return 35;    // market-wide circuit breaker levels
        case 'W': return 12;    // market-wide circuit breaker breach
        case 'K': return 28;    // IPO quoting period
        case 'J': return 35;    // limit up, limit down auction collar
        case 'h': return 21;    // operational halt
        case 'A': return 36;    // add order
        case 'F': return 40;    // add order with firm
        case 'E': return 31;    // order executed
        case 'C': return 36;    // order executed with price
        case 'X': return 23;    // order cancel
        case 'D': return 19;    // order delete
        case 'U': return 35;    // order replace
        case 'P': return 44;    // trade
        case 'Q': return 40;    // cross trade
        case 'B': return 19;    // broken trade
        case 'I': return 50;    // net order imbalance
        case 'N': return 20;    // retail price improvement
        case 'O': return 48;    // direct listing price discovery
        default: return std::nullopt;
    }
}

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

// Part or all of an order traded, at the order's own price.
struct OrderExecuted {
    uint16_t locate = 0;
    uint64_t timestamp = 0;    // nanoseconds since midnight
    uint64_t reference = 0;
    uint32_t shares = 0;       // traded now, not the total so far
};

// Part or all of an order traded, at a price that can differ from the order's.
struct OrderExecutedWithPrice {
    uint16_t locate = 0;
    uint64_t timestamp = 0;    // nanoseconds since midnight
    uint64_t reference = 0;
    uint32_t shares = 0;       // traded now, not the total so far
    char printable = 0;        // 'N' means leave it out of volume totals
    uint32_t price = 0;        // 4 implied decimals
};

// Part of an order was cancelled; the rest stays in the book.
struct OrderCancel {
    uint16_t locate = 0;
    uint64_t timestamp = 0;    // nanoseconds since midnight
    uint64_t reference = 0;
    uint32_t cancelled_shares = 0;    // removed now, not what is left
};

// An order left the book completely.
struct OrderDelete {
    uint16_t locate = 0;
    uint64_t timestamp = 0;    // nanoseconds since midnight
    uint64_t reference = 0;
};

/* One order was swapped for another. Side and stock are not sent because they
carry over from the old order. */
struct OrderReplace {
    uint16_t locate = 0;
    uint64_t timestamp = 0;    // nanoseconds since midnight
    uint64_t old_reference = 0;    // no longer valid after this
    uint64_t new_reference = 0;    // later messages use this one
    uint32_t shares = 0;
    uint32_t price = 0;        // 4 implied decimals
};

/* True if the message is this type and exactly the right size. Size goes first
because an empty message has no type byte to read. */
inline bool has_type_and_size(std::span<const uint8_t> message, char type) {
    return message.size() == expected_size(type) &&
           message[kTypeOffset] == static_cast<uint8_t>(type);
}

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
    if (!has_type_and_size(message, 'R')) {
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
    const bool is_with_firm = has_type_and_size(message, 'F');

    if (!is_with_firm && !has_type_and_size(message, 'A')) {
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

// Decodes an E message, or returns nullopt if the size or type is wrong.
inline std::optional<OrderExecuted> decode_order_executed(
    std::span<const uint8_t> message) {
    if (!has_type_and_size(message, 'E')) {
        return std::nullopt;
    }

    const uint8_t* bytes = message.data();

    OrderExecuted execution;
    execution.locate = read_u16(bytes + kLocateOffset);
    execution.timestamp = read_u48(bytes + kTimestampOffset);
    execution.reference = read_u64(bytes + kExecuteReferenceOffset);
    execution.shares = read_u32(bytes + kExecuteSharesOffset);

    return execution;
}

// Decodes a C message, or returns nullopt if the size or type is wrong.
inline std::optional<OrderExecutedWithPrice> decode_order_executed_with_price(
    std::span<const uint8_t> message) {
    if (!has_type_and_size(message, 'C')) {
        return std::nullopt;
    }

    const uint8_t* bytes = message.data();

    OrderExecutedWithPrice execution;
    execution.locate = read_u16(bytes + kLocateOffset);
    execution.timestamp = read_u48(bytes + kTimestampOffset);
    execution.reference = read_u64(bytes + kExecuteReferenceOffset);
    execution.shares = read_u32(bytes + kExecuteSharesOffset);
    execution.printable = static_cast<char>(bytes[kExecutePrintableOffset]);
    execution.price = read_u32(bytes + kExecutePriceOffset);

    return execution;
}

// Decodes an X message, or returns nullopt if the size or type is wrong.
inline std::optional<OrderCancel> decode_order_cancel(
    std::span<const uint8_t> message) {
    if (!has_type_and_size(message, 'X')) {
        return std::nullopt;
    }

    const uint8_t* bytes = message.data();

    OrderCancel cancel;
    cancel.locate = read_u16(bytes + kLocateOffset);
    cancel.timestamp = read_u48(bytes + kTimestampOffset);
    cancel.reference = read_u64(bytes + kCancelReferenceOffset);
    cancel.cancelled_shares = read_u32(bytes + kCancelSharesOffset);

    return cancel;
}

// Decodes a D message, or returns nullopt if the size or type is wrong.
inline std::optional<OrderDelete> decode_order_delete(
    std::span<const uint8_t> message) {
    if (!has_type_and_size(message, 'D')) {
        return std::nullopt;
    }

    const uint8_t* bytes = message.data();

    OrderDelete deletion;
    deletion.locate = read_u16(bytes + kLocateOffset);
    deletion.timestamp = read_u48(bytes + kTimestampOffset);
    deletion.reference = read_u64(bytes + kDeleteReferenceOffset);

    return deletion;
}

// Decodes a U message, or returns nullopt if the size or type is wrong.
inline std::optional<OrderReplace> decode_order_replace(
    std::span<const uint8_t> message) {
    if (!has_type_and_size(message, 'U')) {
        return std::nullopt;
    }

    const uint8_t* bytes = message.data();

    OrderReplace replacement;
    replacement.locate = read_u16(bytes + kLocateOffset);
    replacement.timestamp = read_u48(bytes + kTimestampOffset);
    replacement.old_reference = read_u64(bytes + kReplaceOldReferenceOffset);
    replacement.new_reference = read_u64(bytes + kReplaceNewReferenceOffset);
    replacement.shares = read_u32(bytes + kReplaceSharesOffset);
    replacement.price = read_u32(bytes + kReplacePriceOffset);

    return replacement;
}
