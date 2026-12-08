// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

// An image as a PNG file, for an SVG to carry inside it.
//
// A scene is written as SVG (Svg.hpp), and a dense scatter or a map is an image
// of the pane in it. The image has to go into the file as something a reader
// decodes, and a PNG is what every SVG reader decodes. plotcore has no
// dependencies, so it writes the PNG itself: the format is a signature, three
// chunks and a zlib stream, and a zlib stream may be any deflate a decoder can
// read.
//
// The deflate is of plotcore's own, LZ77 over fixed Huffman codes, and not
// stored blocks, which would be shorter to write. A scatter's image is mostly
// clear and a map's is tiles of one colour, and stored they are every byte of
// the pane: an 800 by 500 pane is 1.6 MB of pixels and 2.1 MB as base64, for a
// picture of a few hundred dots. Each row is written with the Sub filter, so a
// run of one colour is a run of zeros, and a row like the one above it is a
// match a row back.

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace plotcore::detail {

/// An image `width` by `height`, red, green, blue and alpha a byte each and
/// not premultiplied, the top row first, as the bytes of a PNG file.
[[nodiscard]] std::string pngOf(int width, int height, std::span<const std::uint8_t> rgba);

/// `bytes` as zlib writes them: a header, a deflate stream and its Adler-32.
[[nodiscard]] std::string zlibOf(std::span<const std::uint8_t> bytes);

/// The CRC-32 PNG and zlib define (ISO 3309), of `bytes`.
[[nodiscard]] std::uint32_t crc32Of(std::string_view bytes);

/// `bytes` in base64, as a data URI carries them.
[[nodiscard]] std::string base64Of(std::string_view bytes);

} // namespace plotcore::detail
