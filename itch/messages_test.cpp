// Release builds define NDEBUG, which would silently turn every assert off.
#undef NDEBUG
#include <cassert>

#include "messages.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <vector>

// Messages are vectors because ASan catches reads past the end of a heap block.
using Bytes = std::vector<uint8_t>;

// Views a text field as a string, so a check covers its padding and width too.
template <size_t Width>
std::string_view as_text(const std::array<char, Width>& field) {
    return {field.data(), field.size()};
}

// Builds a message that is all zeros apart from its type.
Bytes blank_message(char type, size_t size) {
    Bytes message(size, 0);
    message[0] = static_cast<uint8_t>(type);
    return message;
}

/* Number bytes count upwards and never repeat, so reading a field from the
wrong offset or with the wrong width always gives a different value. */
void test_decode_file() {
    const Bytes file = {
        0x00, 0x27,                                        // length 39
        'R',
        0x01, 0x02,                                        // locate
        0x03, 0x04,                                        // tracking, not decoded
        0x05, 0x06, 0x07, 0x08, 0x09, 0x0A,                // timestamp
        'A', 'A', 'P', 'L', ' ', ' ', ' ', ' ',            // stock
        'Q', 'N', 0x00, 0x00, 0x00, 0x64, 'N', 'C', 'Z', ' ',    // not decoded
        'P', 'N', 'N', '1', 'N', 0x00, 0x00, 0x00, 0x00, 'N',    // not decoded

        0x00, 0x24,                                        // length 36
        'A',
        0x11, 0x12,                                        // locate
        0x13, 0x14,                                        // tracking, not decoded
        0x15, 0x16, 0x17, 0x18, 0x19, 0x1A,                // timestamp
        0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x21, 0x22,    // reference
        'B',                                               // side
        0x23, 0x24, 0x25, 0x26,                            // shares
        'M', 'S', 'F', 'T', ' ', ' ', ' ', ' ',            // stock
        0x27, 0x28, 0x29, 0x2A,                            // price

        0x00, 0x28,                                        // length 40
        'F',
        0xB1, 0xB2,                                        // locate
        0xB3, 0xB4,                                        // tracking, not decoded
        0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA,                // timestamp
        0xBB, 0xBC, 0xBD, 0xBE, 0xBF, 0xC0, 0xC1, 0xC2,    // reference
        'S',                                               // side
        0xC3, 0xC4, 0xC5, 0xC6,                            // shares
        'G', 'O', 'O', 'G', 'L', ' ', ' ', ' ',            // stock
        0xC7, 0xC8, 0xC9, 0xCA,                            // price
        'G', 'S', 'C', 'O',                                // firm

        0x00, 0x00,                                        // end marker
    };
    FrameReader reader(file);

    const auto directory_message = reader.next_message();
    assert(directory_message);
    const auto directory = decode_stock_directory(*directory_message);
    assert(directory);
    assert(directory->locate == 0x0102);
    assert(directory->timestamp == 0x05060708090A);
    assert(as_text(directory->stock) == "AAPL    ");

    const auto add_message = reader.next_message();
    assert(add_message);
    const auto order = decode_add_order(*add_message);
    assert(order);
    assert(order->locate == 0x1112);
    assert(order->timestamp == 0x15161718191A);
    assert(order->reference == 0x1B1C1D1E1F202122);
    assert(order->side == 'B');
    assert(order->shares == 0x23242526);
    assert(as_text(order->stock) == "MSFT    ");
    assert(order->price == 0x2728292A);
    assert(as_text(order->firm) == "    ");

    const auto firm_message = reader.next_message();
    assert(firm_message);
    const auto firm_order = decode_add_order(*firm_message);
    assert(firm_order);
    assert(firm_order->locate == 0xB1B2);
    assert(firm_order->timestamp == 0xB5B6B7B8B9BA);
    assert(firm_order->reference == 0xBBBCBDBEBFC0C1C2);
    assert(firm_order->side == 'S');
    assert(firm_order->shares == 0xC3C4C5C6);
    assert(as_text(firm_order->stock) == "GOOGL   ");
    assert(firm_order->price == 0xC7C8C9CA);
    assert(as_text(firm_order->firm) == "GSCO");

    assert(!reader.next_message());
    assert(reader.stop_reason() == StopReason::EndMarker);
}

// E is C without the last two fields, so its bytes stop after the match number.
void test_decode_order_executed() {
    const Bytes message = {
        'E',
        0x01, 0x02,                                        // locate
        0x03, 0x04,                                        // tracking, not decoded
        0x05, 0x06, 0x07, 0x08, 0x09, 0x0A,                // timestamp
        0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12,    // reference
        0x13, 0x14, 0x15, 0x16,                            // shares
        0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E,    // match, not decoded
    };
    const auto execution = decode_order_executed(message);
    assert(execution);
    assert(execution->locate == 0x0102);
    assert(execution->timestamp == 0x05060708090A);
    assert(execution->reference == 0x0B0C0D0E0F101112);
    assert(execution->shares == 0x13141516);
}

// Printable and price sit after the match number, so skipping it must be exact.
void test_decode_order_executed_with_price() {
    const Bytes message = {
        'C',
        0x21, 0x22,                                        // locate
        0x23, 0x24,                                        // tracking, not decoded
        0x25, 0x26, 0x27, 0x28, 0x29, 0x2A,                // timestamp
        0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32,    // reference
        0x33, 0x34, 0x35, 0x36,                            // shares
        0x37, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E,    // match, not decoded
        'Y',                                               // printable
        0x3F, 0x40, 0x41, 0x42,                            // price
    };
    const auto execution = decode_order_executed_with_price(message);
    assert(execution);
    assert(execution->locate == 0x2122);
    assert(execution->timestamp == 0x25262728292A);
    assert(execution->reference == 0x2B2C2D2E2F303132);
    assert(execution->shares == 0x33343536);
    assert(execution->printable == 'Y');
    assert(execution->price == 0x3F404142);
}

// Shares are the last field, so reading too far would leave the message.
void test_decode_order_cancel() {
    const Bytes message = {
        'X',
        0x61, 0x62,                                        // locate
        0x63, 0x64,                                        // tracking, not decoded
        0x65, 0x66, 0x67, 0x68, 0x69, 0x6A,                // timestamp
        0x6B, 0x6C, 0x6D, 0x6E, 0x6F, 0x70, 0x71, 0x72,    // reference
        0x73, 0x74, 0x75, 0x76,                            // cancelled shares
    };
    const auto cancel = decode_order_cancel(message);
    assert(cancel);
    assert(cancel->locate == 0x6162);
    assert(cancel->timestamp == 0x65666768696A);
    assert(cancel->reference == 0x6B6C6D6E6F707172);
    assert(cancel->cancelled_shares == 0x73747576);
}

// The shortest order message: nothing follows the reference.
void test_decode_order_delete() {
    const Bytes message = {
        'D',
        0x81, 0x82,                                        // locate
        0x83, 0x84,                                        // tracking, not decoded
        0x85, 0x86, 0x87, 0x88, 0x89, 0x8A,                // timestamp
        0x8B, 0x8C, 0x8D, 0x8E, 0x8F, 0x90, 0x91, 0x92,    // reference
    };
    const auto deletion = decode_order_delete(message);
    assert(deletion);
    assert(deletion->locate == 0x8182);
    assert(deletion->timestamp == 0x85868788898A);
    assert(deletion->reference == 0x8B8C8D8E8F909192);
}

// Mixing up the two references would corrupt the book without any error.
void test_decode_order_replace() {
    const Bytes message = {
        'U',
        0xA1, 0xA2,                                        // locate
        0xA3, 0xA4,                                        // tracking, not decoded
        0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA,                // timestamp
        0xAB, 0xAC, 0xAD, 0xAE, 0xAF, 0xB0, 0xB1, 0xB2,    // old reference
        0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA,    // new reference
        0xBB, 0xBC, 0xBD, 0xBE,                            // shares
        0xBF, 0xC0, 0xC1, 0xC2,                            // price
    };
    const auto replacement = decode_order_replace(message);
    assert(replacement);
    assert(replacement->locate == 0xA1A2);
    assert(replacement->timestamp == 0xA5A6A7A8A9AA);
    assert(replacement->old_reference == 0xABACADAEAFB0B1B2);
    assert(replacement->new_reference == 0xB3B4B5B6B7B8B9BA);
    assert(replacement->shares == 0xBBBCBDBE);
    assert(replacement->price == 0xBFC0C1C2);
}

/* Lists every size again so a typo in the table shows up here. The final count
proves that no other byte is accepted, including the wrong case. */
void test_expected_size() {
    struct KnownType {
        char type;
        size_t size;
    };
    const std::vector<KnownType> known_types = {
        {'R', 39}, {'A', 36}, {'F', 40}, {'E', 31}, {'C', 36}, {'X', 23},
        {'D', 19}, {'U', 35}, {'S', 12}, {'H', 25}, {'Y', 20}, {'L', 26},
        {'V', 35}, {'W', 12}, {'K', 28}, {'J', 35}, {'h', 21}, {'P', 44},
        {'Q', 40}, {'B', 19}, {'I', 50}, {'N', 20}, {'O', 48},
    };
    for (const KnownType& known : known_types) {
        assert(expected_size(known.type) == known.size);
    }

    size_t accepted = 0;
    for (int byte = 0; byte < 256; ++byte) {
        if (expected_size(static_cast<char>(byte))) {
            ++accepted;
        }
    }
    assert(accepted == known_types.size());

    // Fails to compile if the table cannot be used at compile time.
    static_assert(expected_size('h') == 21 && !expected_size('a'));
}

/* Zero side, shares and price are bad values, but judging them is the book's
job. This also proves the rejections below are not caused by blank fields. */
void test_bad_values_still_decode() {
    assert(decode_stock_directory(blank_message('R', 39)));
    assert(decode_add_order(blank_message('A', 36)));
    assert(decode_add_order(blank_message('F', 40)));
    assert(decode_order_executed(blank_message('E', 31)));
    assert(decode_order_executed_with_price(blank_message('C', 36)));
    assert(decode_order_cancel(blank_message('X', 23)));
    assert(decode_order_delete(blank_message('D', 19)));
    assert(decode_order_replace(blank_message('U', 35)));
}

/* One byte either side of the right size. Pairs that look alike (A and F, E and
C) are also tried at each other's size. */
void test_wrong_size() {
    assert(!decode_stock_directory(blank_message('R', 38)));
    assert(!decode_stock_directory(blank_message('R', 40)));

    assert(!decode_add_order(blank_message('A', 35)));
    assert(!decode_add_order(blank_message('A', 37)));
    assert(!decode_add_order(blank_message('A', 40)));

    assert(!decode_add_order(blank_message('F', 39)));
    assert(!decode_add_order(blank_message('F', 41)));
    assert(!decode_add_order(blank_message('F', 36)));

    assert(!decode_order_executed(blank_message('E', 30)));
    assert(!decode_order_executed(blank_message('E', 32)));
    assert(!decode_order_executed(blank_message('E', 36)));

    assert(!decode_order_executed_with_price(blank_message('C', 35)));
    assert(!decode_order_executed_with_price(blank_message('C', 37)));
    assert(!decode_order_executed_with_price(blank_message('C', 31)));

    assert(!decode_order_cancel(blank_message('X', 22)));
    assert(!decode_order_cancel(blank_message('X', 24)));

    assert(!decode_order_delete(blank_message('D', 18)));
    assert(!decode_order_delete(blank_message('D', 20)));

    assert(!decode_order_replace(blank_message('U', 34)));
    assert(!decode_order_replace(blank_message('U', 36)));
}

/* The sizes are right, so only the type check can reject these. Where a real
type has the same size (A and C, B and D, J and U), that type is used. */
void test_wrong_type() {
    assert(!decode_stock_directory(blank_message('A', 39)));
    assert(!decode_add_order(blank_message('R', 36)));
    assert(!decode_add_order(blank_message('R', 40)));
    assert(!decode_add_order(blank_message('C', 36)));
    assert(!decode_order_executed(blank_message('C', 31)));
    assert(!decode_order_executed_with_price(blank_message('A', 36)));
    assert(!decode_order_cancel(blank_message('D', 23)));
    assert(!decode_order_delete(blank_message('B', 19)));
    assert(!decode_order_replace(blank_message('J', 35)));
}

// There is no type byte here, so even looking at the type would be a bad read.
void test_empty_message() {
    const std::span<const uint8_t> empty;
    assert(!decode_stock_directory(empty));
    assert(!decode_add_order(empty));
    assert(!decode_order_executed(empty));
    assert(!decode_order_executed_with_price(empty));
    assert(!decode_order_cancel(empty));
    assert(!decode_order_delete(empty));
    assert(!decode_order_replace(empty));
}

// Runs every case; the first failed assert aborts the program.
int main() {
    test_decode_file();
    test_decode_order_executed();
    test_decode_order_executed_with_price();
    test_decode_order_cancel();
    test_decode_order_delete();
    test_decode_order_replace();
    test_expected_size();
    test_bad_values_still_decode();
    test_wrong_size();
    test_wrong_type();
    test_empty_message();
    std::cout << "messages passed\n";
}
