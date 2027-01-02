#include "itch/message_count.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <optional>
#include <system_error>
#include <vector>

// Separate codes let a script tell a bad file from one that was never read.
constexpr int kExitGood = 0;
constexpr int kExitBadFile = 1;
constexpr int kExitNotRead = 2;

// Loads a whole file, or returns nullopt if any of it cannot be read.
std::optional<std::vector<uint8_t>> load_file(const char* path) {
    // Asking for the size first also rejects folders and missing files.
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);

    if (error) {
        return std::nullopt;
    }

    std::FILE* file = std::fopen(path, "rb");

    if (!file) {
        return std::nullopt;
    }

    std::vector<uint8_t> bytes(size);
    const size_t bytes_read = std::fread(bytes.data(), 1, bytes.size(), file);
    std::fclose(file);

    // A short read would otherwise look like a file that ends in zeros.
    if (bytes_read != bytes.size()) {
        return std::nullopt;
    }

    return bytes;
}

// Prints every count, including zeros, so two files can be compared by line.
void print_counts(const MessageCounts& counts) {
    std::cout << "total " << counts.total << '\n';

    for (size_t byte = 0; byte < counts.by_type.size(); ++byte) {
        const char type = static_cast<char>(byte);

        if (expected_size(type)) {
            std::cout << type << ' ' << counts.by_type[byte] << '\n';
        }
    }

    std::cout << "unknown type " << counts.unknown_type << '\n';
    std::cout << "wrong length " << counts.wrong_length << '\n';
    std::cout << "complete " << (counts.is_complete ? "yes" : "no") << '\n';
}

/* Counts the messages in one file and reports whether all of it is good.
Running out of memory may throw; ending the program is the right response. */
// NOLINTNEXTLINE(bugprone-exception-escape)
int main(int argument_count, char** arguments) {
    if (argument_count != 2) {
        std::cerr << "usage: count_messages <itch file>\n";
        return kExitNotRead;
    }

    const auto file = load_file(arguments[1]);

    if (!file) {
        std::cerr << "cannot read " << arguments[1] << '\n';
        return kExitNotRead;
    }

    const MessageCounts counts = count_messages(*file);
    print_counts(counts);

    const bool is_good = counts.unknown_type == 0 && counts.wrong_length == 0 &&
                         counts.is_complete;
    return is_good ? kExitGood : kExitBadFile;
}
