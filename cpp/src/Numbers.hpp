// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

// Reading a double out of text, as std::from_chars reads one, on every
// standard library plotcore is built with.
//
// Apple's libc++ had no std::from_chars for a double, and plotcore read two
// kinds of number with it: a saved view's (Json.cpp) and the digits its own
// ticks were written in (Ticks.cpp). That one call was what kept plotcore,
// and every application drawing with it, off macOS. strtod reads the same
// numbers, but in the C library's locale, where a German reader's comma is the
// decimal point; and it reads more than from_chars does (leading blanks, a
// `+`, hexadecimal), which a saved view must not start to accept on one
// platform. So where from_chars is missing, the token is measured here by
// from_chars' own grammar and only that much is handed to strtod, under the
// "C" locale. Both are correctly rounded, so either way a number reads back as
// the double that was written.

#include <string_view>

namespace plotcore::numbers {

/// What a read found.
enum class Read
{
    /// A number, in `out`.
    Number,
    /// Text that is a number by the grammar, too large or too small for a
    /// double: `out` is left as it was, as from_chars leaves it.
    OutOfRange,
    /// Nothing that is a number.
    Nothing,
};

/// The number `text` starts with, as std::from_chars in its general format
/// reads it: an optional `-`, then digits with at most one point and an
/// optional exponent, or `inf`, `infinity` or `nan` in any case. `used` is how
/// many characters it took, nought when it read nothing.
Read parseDouble(std::string_view text, double& out, std::size_t& used);

/// The same, always through strtod in the "C" locale: what parseDouble does
/// where the standard library has no from_chars for a double, compiled
/// everywhere so that the tests hold the two to the same answers.
Read parseDoubleByStrtod(std::string_view text, double& out, std::size_t& used);

/// How long the number `text` starts with is, by from_chars' grammar; nought
/// for none.
std::size_t numberLength(std::string_view text);

} // namespace plotcore::numbers
