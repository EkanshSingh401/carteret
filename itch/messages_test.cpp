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

/* Zero side, shares and price are bad values, but judging them is the book's
job. This also proves the rejections below are not caused by blank fields. */
void test_bad_values_still_decode() {
    assert(decode_stock_directory(blank_message('R', 39)));
    assert(decode_add_order(blank_message('A', 36)));
    assert(decode_add_order(blank_message('F', 40)));
}

// One byte either side of the right size, plus A and F at each other's size.
void test_wrong_size() {
    assert(!decode_stock_directory(blank_message('R', 38)));
    assert(!decode_stock_directory(blank_message('R', 40)));

    assert(!decode_add_order(blank_message('A', 35)));
    assert(!decode_add_order(blank_message('A', 37)));
    assert(!decode_add_order(blank_message('A', 40)));

    assert(!decode_add_order(blank_message('F', 39)));
    assert(!decode_add_order(blank_message('F', 41)));
    assert(!decode_add_order(blank_message('F', 36)));
}

// The sizes are right, so only the type check can reject these.
void test_wrong_type() {
    assert(!decode_stock_directory(blank_message('A', 39)));
    assert(!decode_add_order(blank_message('R', 36)));
    assert(!decode_add_order(blank_message('R', 40)));
}

// There is no type byte here, so even looking at the type would be a bad read.
void test_empty_message() {
    const std::span<const uint8_t> empty;
    assert(!decode_stock_directory(empty));
    assert(!decode_add_order(empty));
}

// Runs every case; the first failed assert aborts the program.
int main() {
    test_decode_file();
    test_bad_values_still_decode();
    test_wrong_size();
    test_wrong_type();
    test_empty_message();
    std::cout << "messages passed\n";
}
