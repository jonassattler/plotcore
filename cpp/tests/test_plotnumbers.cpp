// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-License-Identifier: BSD-3-Clause

// The reading of a double that stands in for std::from_chars where a standard
// library has none (Numbers.hpp), held to from_chars' own answers wherever the
// library this test is built with has it.

#include "Numbers.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <bit>
#include <charconv>
#include <clocale>
#include <cmath>
#include <cstdint>
#include <limits>
#include <random>
#include <string>
#include <string_view>
#include <version>

using plotcore::numbers::numberLength;
using plotcore::numbers::parseDouble;
using plotcore::numbers::parseDoubleByStrtod;
using plotcore::numbers::Read;

namespace {

constexpr std::array kCorpus{
    "0",
    "-0",
    "1",
    "-1",
    "0.5",
    ".5",
    "5.",
    "-.5e-3",
    "1e10",
    "1E+10",
    "1e",
    "1e+",
    "1e-x",
    "12.5e3xyz",
    "0x1p3",
    "00012",
    "1.7976931348623157e308",
    "2.2250738585072014e-308",
    "4.9406564584124654e-324",
    "2.4703282292062328e-324",
    "1e400",
    "-1e400",
    "1e-400",
    "0e-400",
    "0.1",
    "0.30000000000000004",
    "123456789012345678901234567890",
    "inf",
    "-Infinity",
    "INFINITE",
    "nan",
    "-NaN",
    "nan(123)",
    "nan(",
    "",
    "-",
    ".",
    "+1",
    " 1",
    "e5",
    "1,5",
};

struct Answer
{
    Read read = Read::Nothing;
    double value = 0.0;
    std::size_t used = 0;
};

Answer byStrtod(std::string_view text)
{
    Answer a;
    a.value = -7.0;
    a.read = parseDoubleByStrtod(text, a.value, a.used);
    return a;
}

void same(const Answer& a, const Answer& b)
{
    REQUIRE(a.read == b.read);
    if (a.read == Read::Nothing) {
        return;
    }
    REQUIRE(a.used == b.used);
    if (a.read == Read::Number) {
        if (std::isnan(a.value)) {
            REQUIRE(std::isnan(b.value));
        }
        else {
            REQUIRE(std::bit_cast<std::uint64_t>(a.value) == std::bit_cast<std::uint64_t>(b.value));
        }
    }
    else {
        REQUIRE(a.value == b.value); // left as it was
    }
}

} // namespace

TEST_CASE("a number is measured by from_chars' grammar and no further", "[numbers]")
{
    CHECK(numberLength("12.5e3xyz") == 6);
    CHECK(numberLength("1e+") == 1);
    CHECK(numberLength("0x1p3") == 1);
    CHECK(numberLength("-.5e-3") == 6);
    CHECK(numberLength("INFINITE") == 3);
    CHECK(numberLength("nan(") == 3);
    CHECK(numberLength("nan(a_1)") == 8);
    CHECK(numberLength("+1") == 0);
    CHECK(numberLength(" 1") == 0);
    CHECK(numberLength(".") == 0);
}

TEST_CASE("strtod in the C locale reads what parseDouble reads", "[numbers]")
{
    for (const char* text : kCorpus) {
        INFO(text);
        Answer a;
        a.value = -7.0;
        a.read = parseDouble(text, a.value, a.used);
        same(a, byStrtod(text));
    }
}

#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L
TEST_CASE("parseDouble answers as from_chars does, out of range included", "[numbers]")
{
    for (const char* text : kCorpus) {
        INFO(text);
        const std::string_view view(text);
        Answer expected;
        expected.value = -7.0;
        const auto parsed = std::from_chars(view.data(), view.data() + view.size(), expected.value);
        expected.used = static_cast<std::size_t>(parsed.ptr - view.data());
        expected.read = parsed.ec == std::errc{}                      ? Read::Number
                        : parsed.ec == std::errc::result_out_of_range ? Read::OutOfRange
                                                                      : Read::Nothing;
        // Out of range leaves the value as it was, as the standard says.
        // Microsoft's library writes the infinity or the nought there instead,
        // which parseDouble never passes on; so the answer to hold the fallback
        // to is the standard's, not the library's.
        if (expected.read == Read::OutOfRange) {
            expected.value = -7.0;
        }
        same(byStrtod(view), expected);
    }
}
#endif

TEST_CASE("every double written as its shortest digits reads back as itself", "[numbers]")
{
    std::mt19937_64 random(20261207);
    for (int i = 0; i < 20000; ++i) {
        double value = std::bit_cast<double>(random());
        if (!std::isfinite(value)) {
            continue;
        }
        std::array<char, 64> buffer{};
        const auto written = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
        const std::string_view text(buffer.data(),
                                    static_cast<std::size_t>(written.ptr - buffer.data()));
        INFO(text);
        const Answer a = byStrtod(text);
        REQUIRE(a.read == Read::Number);
        REQUIRE(a.used == text.size());
        REQUIRE(std::bit_cast<std::uint64_t>(a.value) == std::bit_cast<std::uint64_t>(value));
    }
}

TEST_CASE("a locale with a decimal comma does not change what is read", "[numbers]")
{
    const char* before = std::setlocale(LC_NUMERIC, nullptr);
    const std::string kept = before != nullptr ? before : "C";
    bool comma = false;
    for (const char* name : {"de_DE.UTF-8", "de_DE.utf8", "de_DE", "German_Germany.1252"}) {
        if (std::setlocale(LC_NUMERIC, name) != nullptr) {
            comma = true;
            break;
        }
    }
    const Answer a = byStrtod("1.5");
    const Answer b = byStrtod("1,5");
    std::setlocale(LC_NUMERIC, kept.c_str());
    if (!comma) {
        SKIP("no locale with a decimal comma is installed");
    }
    CHECK(a.read == Read::Number);
    CHECK(a.value == 1.5);
    CHECK(b.used == 1);
    CHECK(b.value == 1.0);
}
