// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-License-Identifier: BSD-3-Clause

#include "Numbers.hpp"

#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <string>
#include <version>

#if defined(_WIN32)
#include <locale.h>
#elif defined(__APPLE__) || defined(__FreeBSD__)
#include <xlocale.h>
#else
#include <locale.h>
#endif

// libc++ says it has from_chars for every type only once it has, and
// libstdc++ and Microsoft's library from the versions that read a double.
#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L
#define PLOTCORE_FROM_CHARS_DOUBLE 1
#else
#define PLOTCORE_FROM_CHARS_DOUBLE 0
#endif

namespace plotcore::numbers {
namespace {

bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}

char lower(char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

/// Whether `text` starts, from `at`, with `word` in any case.
bool startsWith(std::string_view text, std::size_t at, std::string_view word)
{
    if (text.size() - at < word.size()) {
        return false;
    }
    for (std::size_t i = 0; i < word.size(); ++i) {
        if (lower(text[at + i]) != word[i]) {
            return false;
        }
    }
    return true;
}

double strtodInC(const char* text, char** end)
{
#if defined(_WIN32)
    static const _locale_t c = _create_locale(LC_NUMERIC, "C");
    return _strtod_l(text, end, c);
#else
    static const locale_t c = newlocale(LC_NUMERIC_MASK, "C", static_cast<locale_t>(nullptr));
    return strtod_l(text, end, c);
#endif
}

} // namespace

std::size_t numberLength(std::string_view text)
{
    std::size_t at = 0;
    if (at < text.size() && text[at] == '-') {
        ++at;
    }
    if (startsWith(text, at, "inf")) {
        return at + (startsWith(text, at, "infinity") ? 8 : 3);
    }
    if (startsWith(text, at, "nan")) {
        at += 3;
        // nan(n-char-sequence): taken only when the bracket closes.
        if (at < text.size() && text[at] == '(') {
            std::size_t inside = at + 1;
            while (inside < text.size() &&
                   (isDigit(text[inside]) || text[inside] == '_' ||
                    (lower(text[inside]) >= 'a' && lower(text[inside]) <= 'z'))) {
                ++inside;
            }
            if (inside < text.size() && text[inside] == ')') {
                at = inside + 1;
            }
        }
        return at;
    }
    std::size_t digits = 0;
    while (at < text.size() && isDigit(text[at])) {
        ++at;
        ++digits;
    }
    if (at < text.size() && text[at] == '.') {
        ++at;
        while (at < text.size() && isDigit(text[at])) {
            ++at;
            ++digits;
        }
    }
    if (digits == 0) {
        return 0;
    }
    // An exponent is part of the number only with a digit in it.
    if (at < text.size() && lower(text[at]) == 'e') {
        std::size_t exponent = at + 1;
        if (exponent < text.size() && (text[exponent] == '+' || text[exponent] == '-')) {
            ++exponent;
        }
        if (exponent < text.size() && isDigit(text[exponent])) {
            while (exponent < text.size() && isDigit(text[exponent])) {
                ++exponent;
            }
            at = exponent;
        }
    }
    return at;
}

Read parseDoubleByStrtod(std::string_view text, double& out, std::size_t& used)
{
    used = numberLength(text);
    if (used == 0) {
        return Read::Nothing;
    }
    // strtod reads to a NUL; the token is copied so that it reads the token
    // and nothing after it -- a `x` after a `0` is not hexadecimal here.
    const std::string token(text.substr(0, used));
    errno = 0;
    char* end = nullptr;
    const double value = strtodInC(token.c_str(), &end);
    if (end != token.c_str() + token.size()) {
        used = 0;
        return Read::Nothing;
    }
    if (errno == ERANGE) {
        // Past the largest double, or a number other than nought that comes
        // out as nought: out of range, as from_chars says. A result between
        // nought and the smallest normal double is a number, which strtod
        // flags too.
        bool nonzero = false;
        for (const char c : token) {
            if (lower(c) == 'e') {
                break;
            }
            nonzero = nonzero || (c >= '1' && c <= '9');
        }
        if (std::isinf(value) || (value == 0.0 && nonzero)) {
            return Read::OutOfRange;
        }
    }
    out = value;
    return Read::Number;
}

Read parseDouble(std::string_view text, double& out, std::size_t& used)
{
#if PLOTCORE_FROM_CHARS_DOUBLE
    double value = 0.0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    used = static_cast<std::size_t>(parsed.ptr - text.data());
    if (parsed.ec == std::errc::result_out_of_range) {
        return Read::OutOfRange;
    }
    if (parsed.ec != std::errc{}) {
        used = 0;
        return Read::Nothing;
    }
    out = value;
    return Read::Number;
#else
    return parseDoubleByStrtod(text, out, used);
#endif
}

} // namespace plotcore::numbers
