// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-License-Identifier: BSD-3-Clause

#include "Png.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace plotcore::detail {
namespace {

// --- deflate, RFC 1951 -----------------------------------------------------------

/// Bits written from the least significant up, as deflate packs them.
class Bits
{
public:
    void put(std::uint32_t value, int count)
    {
        held_ |= static_cast<std::uint64_t>(value) << filled_;
        filled_ += count;
        while (filled_ >= 8) {
            out_.push_back(static_cast<char>(held_ & 0xFFu));
            held_ >>= 8;
            filled_ -= 8;
        }
    }

    /// A Huffman code, which deflate writes from its most significant bit.
    void code(std::uint32_t code, int length)
    {
        std::uint32_t reversed = 0;
        for (int k = 0; k < length; ++k) {
            reversed = (reversed << 1) | ((code >> k) & 1u);
        }
        put(reversed, length);
    }

    [[nodiscard]] std::string finish()
    {
        if (filled_ > 0) {
            out_.push_back(static_cast<char>(held_ & 0xFFu));
        }
        held_ = 0;
        filled_ = 0;
        return std::move(out_);
    }

private:
    std::string out_;
    std::uint64_t held_ = 0;
    int filled_ = 0;
};

/// A literal or length symbol in deflate's fixed code (RFC 1951, 3.2.6).
void symbol(Bits& bits, int value)
{
    if (value < 144) {
        bits.code(0x30u + static_cast<std::uint32_t>(value), 8);
    }
    else if (value < 256) {
        bits.code(0x190u + static_cast<std::uint32_t>(value - 144), 9);
    }
    else if (value < 280) {
        bits.code(static_cast<std::uint32_t>(value - 256), 7);
    }
    else {
        bits.code(0xC0u + static_cast<std::uint32_t>(value - 280), 8);
    }
}

constexpr std::array<int, 29> kLengthBase{3,  4,  5,  6,   7,   8,   9,   10,  11, 13,
                                          15, 17, 19, 23,  27,  31,  35,  43,  51, 59,
                                          67, 83, 99, 115, 131, 163, 195, 227, 258};
constexpr std::array<int, 29> kLengthExtra{0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                           2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
constexpr std::array<int, 30> kDistanceBase{
    1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
    193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
constexpr std::array<int, 30> kDistanceExtra{0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                             6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

void match(Bits& bits, int length, int distance)
{
    const auto lengthCode = static_cast<std::size_t>(
        std::upper_bound(kLengthBase.begin(), kLengthBase.end(), length) - kLengthBase.begin() - 1);
    symbol(bits, 257 + static_cast<int>(lengthCode));
    bits.put(static_cast<std::uint32_t>(length - kLengthBase[lengthCode]),
             kLengthExtra[lengthCode]);
    const auto distanceCode = static_cast<std::size_t>(
        std::upper_bound(kDistanceBase.begin(), kDistanceBase.end(), distance) -
        kDistanceBase.begin() - 1);
    bits.code(static_cast<std::uint32_t>(distanceCode), 5);
    bits.put(static_cast<std::uint32_t>(distance - kDistanceBase[distanceCode]),
             kDistanceExtra[distanceCode]);
}

/// One fixed-code block of the whole of `data`: each position takes the
/// longest match among the last few that began with its three bytes, or is a
/// literal. Greedy, and a short chain: a pane's image is either runs, which
/// the first candidate matches 258 bytes at a time, or noise, which no chain
/// would find much in.
std::string deflate(std::span<const std::uint8_t> data)
{
    constexpr int kWindow = 32768;
    constexpr int kMinimum = 3;
    constexpr int kMaximum = 258;
    constexpr int kChain = 32;
    constexpr int kHashBits = 15;
    const auto n = static_cast<std::ptrdiff_t>(data.size());
    std::vector<std::ptrdiff_t> head(std::size_t{1} << kHashBits, -1);
    std::vector<std::ptrdiff_t> previous(kWindow, -1);
    const auto hashAt = [&](std::ptrdiff_t i) {
        const auto at = static_cast<std::size_t>(i);
        return ((std::size_t{data[at]} << 10) ^ (std::size_t{data[at + 1]} << 5) ^
                std::size_t{data[at + 2]}) &
               ((std::size_t{1} << kHashBits) - 1);
    };
    const auto remember = [&](std::ptrdiff_t i) {
        if (i + 2 < n) {
            const std::size_t hash = hashAt(i);
            previous[static_cast<std::size_t>(i % kWindow)] = head[hash];
            head[hash] = i;
        }
    };

    Bits bits;
    bits.put(1, 1); // the last block
    bits.put(1, 2); // in the fixed code
    std::ptrdiff_t i = 0;
    while (i < n) {
        std::ptrdiff_t best = 0;
        std::ptrdiff_t distance = 0;
        if (i + kMinimum <= n) {
            const std::ptrdiff_t limit = std::min<std::ptrdiff_t>(kMaximum, n - i);
            std::ptrdiff_t candidate = head[hashAt(i)];
            for (int chain = 0; chain < kChain && candidate >= 0 && i - candidate <= kWindow;
                 ++chain) {
                std::ptrdiff_t length = 0;
                while (length < limit && data[static_cast<std::size_t>(candidate + length)] ==
                                             data[static_cast<std::size_t>(i + length)]) {
                    ++length;
                }
                if (length > best) {
                    best = length;
                    distance = i - candidate;
                    if (length == limit) {
                        break;
                    }
                }
                candidate = previous[static_cast<std::size_t>(candidate % kWindow)];
            }
        }
        if (best >= kMinimum) {
            match(bits, static_cast<int>(best), static_cast<int>(distance));
            for (std::ptrdiff_t k = 0; k < best; ++k) {
                remember(i + k);
            }
            i += best;
        }
        else {
            symbol(bits, data[static_cast<std::size_t>(i)]);
            remember(i);
            ++i;
        }
    }
    symbol(bits, 256);
    return bits.finish();
}

std::uint32_t adler32Of(std::span<const std::uint8_t> bytes)
{
    constexpr std::uint32_t kModulus = 65521;
    // The most bytes after which `b` is still below 2^32 before it is reduced.
    constexpr std::size_t kStretch = 5552;
    std::uint32_t a = 1;
    std::uint32_t b = 0;
    for (std::size_t from = 0; from < bytes.size(); from += kStretch) {
        const std::size_t to = std::min(bytes.size(), from + kStretch);
        for (std::size_t i = from; i < to; ++i) {
            a += bytes[i];
            b += a;
        }
        a %= kModulus;
        b %= kModulus;
    }
    return (b << 16) | a;
}

void bigEndian(std::string& out, std::uint32_t value)
{
    for (int shift = 24; shift >= 0; shift -= 8) {
        out.push_back(static_cast<char>((value >> shift) & 0xFFu));
    }
}

void chunk(std::string& out, std::string_view type, std::string_view data)
{
    bigEndian(out, static_cast<std::uint32_t>(data.size()));
    const std::size_t from = out.size();
    out.append(type);
    out.append(data);
    bigEndian(out, crc32Of(std::string_view(out).substr(from)));
}

} // namespace

std::uint32_t crc32Of(std::string_view bytes)
{
    static const std::array<std::uint32_t, 256> table = [] {
        std::array<std::uint32_t, 256> made{};
        for (std::uint32_t n = 0; n < 256; ++n) {
            std::uint32_t c = n;
            for (int k = 0; k < 8; ++k) {
                c = (c & 1u) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            }
            made[n] = c;
        }
        return made;
    }();
    std::uint32_t crc = 0xFFFFFFFFu;
    for (const char byte : bytes) {
        crc = table[(crc ^ static_cast<unsigned char>(byte)) & 0xFFu] ^ (crc >> 8);
    }
    return ~crc;
}

std::string zlibOf(std::span<const std::uint8_t> bytes)
{
    // Deflate with a 32 KiB window, and a check that makes the pair a multiple
    // of 31.
    std::string out{"\x78\x01", 2};
    out += deflate(bytes);
    bigEndian(out, adler32Of(bytes));
    return out;
}

std::string pngOf(int width, int height, std::span<const std::uint8_t> rgba)
{
    const auto w = static_cast<std::size_t>(std::max(0, width));
    const auto h = static_cast<std::size_t>(std::max(0, height));
    const std::size_t stride = 4 * w;
    std::vector<std::uint8_t> filtered;
    filtered.reserve(h * (stride + 1));
    for (std::size_t y = 0; y < h && (y + 1) * stride <= rgba.size(); ++y) {
        const std::uint8_t* row = rgba.data() + y * stride;
        filtered.push_back(1); // Sub: each byte less the one a pixel to its left
        for (std::size_t k = 0; k < stride; ++k) {
            filtered.push_back(static_cast<std::uint8_t>(row[k] - (k >= 4 ? row[k - 4] : 0)));
        }
    }

    std::string out{"\x89PNG\r\n\x1A\n", 8};
    std::string header;
    bigEndian(header, static_cast<std::uint32_t>(w));
    bigEndian(header, static_cast<std::uint32_t>(h));
    // Eight bits a channel, RGBA, deflate, adaptive filters, not interlaced.
    header.append({'\x08', '\x06', '\x00', '\x00', '\x00'});
    chunk(out, "IHDR", header);
    chunk(out, "IDAT", zlibOf(filtered));
    chunk(out, "IEND", {});
    return out;
}

std::string base64Of(std::string_view bytes)
{
    static constexpr std::string_view kDigits =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((bytes.size() + 2) / 3 * 4);
    std::size_t i = 0;
    for (; i + 3 <= bytes.size(); i += 3) {
        const std::uint32_t triple =
            (std::uint32_t{static_cast<unsigned char>(bytes[i])} << 16) |
            (std::uint32_t{static_cast<unsigned char>(bytes[i + 1])} << 8) |
            std::uint32_t{static_cast<unsigned char>(bytes[i + 2])};
        for (int shift = 18; shift >= 0; shift -= 6) {
            out.push_back(kDigits[(triple >> shift) & 0x3Fu]);
        }
    }
    const std::size_t left = bytes.size() - i;
    if (left > 0) {
        std::uint32_t triple = std::uint32_t{static_cast<unsigned char>(bytes[i])} << 16;
        if (left == 2) {
            triple |= std::uint32_t{static_cast<unsigned char>(bytes[i + 1])} << 8;
        }
        out.push_back(kDigits[(triple >> 18) & 0x3Fu]);
        out.push_back(kDigits[(triple >> 12) & 0x3Fu]);
        out.push_back(left == 2 ? kDigits[(triple >> 6) & 0x3Fu] : '=');
        out.push_back('=');
    }
    return out;
}

} // namespace plotcore::detail
