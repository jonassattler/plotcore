// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-License-Identifier: BSD-3-Clause

// A time base held in stretches, against the values it was made from: every
// element given back to the bit, every bisection the bisection of the values,
// and a line drawn against it drawn at its elements' own times.

#include "plotcore/Figure.hpp"
#include "plotcore/Plot.hpp"
#include "plotcore/TimeBase.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <set>
#include <vector>

using namespace plotcore;

namespace {

bool same(double a, double b)
{
    return std::memcmp(&a, &b, sizeof a) == 0;
}

/// A solver's time base: a step added to the time it has, changed now and
/// then, with a few steps between that belong to no stretch.
std::vector<double> adaptive(long long count, double direction = 1.0)
{
    std::vector<double> out;
    out.reserve(static_cast<std::size_t>(count));
    const double steps[] = {1e-3, 2.5e-4, 1e-3 / 3.0, 4e-3};
    double at = 0.3 * direction;
    long long stretch = 0;
    while (static_cast<long long>(out.size()) < count) {
        const double step = direction * steps[stretch % 4];
        const long long length = 20000 + 7919 * (stretch % 5);
        for (long long k = 0; k < length && static_cast<long long>(out.size()) < count; ++k) {
            out.push_back(at);
            at += step;
        }
        // Three steps of their own before the next stretch.
        for (int k = 1; k <= 3 && static_cast<long long>(out.size()) < count; ++k) {
            at += step * (1.0 + 0.1 * k);
            out.push_back(at);
        }
        ++stretch;
    }
    return out;
}

/// A time base computed rather than added up, as numpy's arange makes one:
/// the same step, rounded differently at each element.
std::vector<double> computed(long long count, double from, double step)
{
    std::vector<double> out(static_cast<std::size_t>(count));
    for (long long k = 0; k < count; ++k) {
        out[static_cast<std::size_t>(k)] = from + static_cast<double>(k) * step;
    }
    return out;
}

/// The bisection the values held whole were asked.
long long beforeIn(const std::vector<double>& time, long long count, bool ascending, double x)
{
    long long low = 0;
    long long high = count;
    while (low < high) {
        const long long mid = low + (high - low) / 2;
        const double t = time[static_cast<std::size_t>(mid)];
        if (ascending ? t < x : t >= x) {
            low = mid + 1;
        }
        else {
            high = mid;
        }
    }
    return low;
}

} // namespace

TEST_CASE("a time base even in pieces is held as its stretches and gives back every element")
{
    const std::vector<double> time = adaptive(400000);
    const TimeBase held(time.data(), static_cast<long long>(time.size()));
    REQUIRE(held.size() == static_cast<long long>(time.size()));
    CHECK(held.data() == nullptr);
    CHECK(held.evenStretches() >= 10);
    // A few doubles a stretch and the steps between, for four hundred
    // thousand: under a thousandth.
    CHECK(held.doubles() * 1000 < static_cast<long long>(time.size()));
    long long differ = 0;
    for (std::size_t i = 0; i < time.size(); ++i) {
        differ += same(held.at(static_cast<long long>(i)), time[i]) ? 0 : 1;
    }
    CHECK(differ == 0);
    CHECK(held.sorted());
    CHECK(held.ascending());
    CHECK(std::isnan(held.at(-1)));
    CHECK(std::isnan(held.at(held.size())));
}

TEST_CASE("a time base computed at each element is held as a line and a nudge an element")
{
    // From an element past the first, the step from one element to the next
    // is not the step it was computed with, so no stretch is even; each is
    // within an ulp or two of a line.
    const std::vector<double> time = computed(300000, -12.5, 1e-4);
    const TimeBase held(time.data(), static_cast<long long>(time.size()));
    REQUIRE(held.data() == nullptr);
    CHECK(held.nudgedStretches() >= 1);
    // A byte an element, and a little: an eighth of the values.
    CHECK(held.doubles() * 7 < static_cast<long long>(time.size()));
    long long differ = 0;
    for (std::size_t i = 0; i < time.size(); ++i) {
        differ += same(held.at(static_cast<long long>(i)), time[i]) ? 0 : 1;
    }
    CHECK(differ == 0);
    const auto extent = held.extent(held.size());
    REQUIRE(extent.has_value());
    CHECK(same(extent->low, time.front()));
    CHECK(same(extent->high, time.back()));
}

TEST_CASE("a time base of no even stretch is held whole, as its values")
{
    std::vector<double> time(5000);
    unsigned state = 7;
    double at = 0.0;
    for (double& t : time) {
        state = state * 1103515245u + 12345u;
        at += 0.5 + static_cast<double>((state >> 16) & 0x7fff) / 32767.0;
        t = at;
    }
    const TimeBase held(time.data(), static_cast<long long>(time.size()));
    REQUIRE(held.data() != nullptr);
    CHECK(held.evenStretches() == 0);
    CHECK(held.doubles() == static_cast<long long>(time.size()));
    CHECK(std::equal(time.begin(), time.end(), held.data()));
}

TEST_CASE("a bisection of the stretches is the bisection of the values, either way they run")
{
    for (const double direction : {1.0, -1.0, 2.0}) {
        // Added up either way, and computed.
        const std::vector<double> time =
            direction == 2.0 ? computed(150000, 3.0, 7e-5) : adaptive(150000, direction);
        const TimeBase held(time.data(), static_cast<long long>(time.size()));
        REQUIRE(held.data() == nullptr);
        REQUIRE(held.sorted());
        REQUIRE(held.ascending() == (direction > 0.0));
        const auto n = static_cast<long long>(time.size());
        long long differ = 0;
        long long asked = 0;
        for (const long long count : {n, n / 3, 17LL, 0LL}) {
            for (long long i = 0; i < n; i += 97) {
                const double t = time[static_cast<std::size_t>(i)];
                // At an element, a hair either side of it, and between two.
                for (const double x : {t, std::nextafter(t, -1e300), std::nextafter(t, 1e300),
                                       t + 0.5 * direction * 1e-4}) {
                    ++asked;
                    differ += held.before(count, x) != beforeIn(time, count, held.ascending(), x);
                }
            }
            for (const double x : {-1e9, 1e9, std::numeric_limits<double>::quiet_NaN()}) {
                ++asked;
                differ += held.before(count, x) != beforeIn(time, count, held.ascending(), x);
            }
        }
        CHECK(asked > 10000);
        CHECK(differ == 0);
    }
}

TEST_CASE("a time base's extent and least value above zero are its values'")
{
    for (const double direction : {1.0, -1.0}) {
        const std::vector<double> time = adaptive(150000, direction);
        const TimeBase held(time.data(), static_cast<long long>(time.size()));
        REQUIRE(held.data() == nullptr);
        for (const long long count : {static_cast<long long>(time.size()), 50000LL, 700LL, 1LL}) {
            const auto end = time.begin() + count;
            const auto [low, high] = std::minmax_element(time.begin(), end);
            const auto extent = held.extent(count);
            REQUIRE(extent.has_value());
            CHECK(same(extent->low, *low));
            CHECK(same(extent->high, *high));
            double positive = 0.0;
            for (auto it = time.begin(); it != end; ++it) {
                if (*it > 0.0 && (positive == 0.0 || *it < positive)) {
                    positive = *it;
                }
            }
            CHECK(same(held.positiveMinimum(count), positive));
        }
        CHECK_FALSE(held.extent(0).has_value());
    }
}

TEST_CASE("a line on a time base held in stretches is drawn at its elements' own times")
{
    const std::vector<double> time = adaptive(300000);
    std::vector<double> values(time.size());
    for (std::size_t i = 0; i < values.size(); ++i) {
        values[i] = std::sin(static_cast<double>(i) * 0.001);
    }
    Figure figure;
    figure.setSize(800, 400, 1.0);
    figure.plot().addLine(values.data(), static_cast<long long>(values.size()), "line");
    figure.plot().setTime(time.data(), static_cast<long long>(time.size()));

    // Zoomed in across the end of a stretch, where its steps of their own are:
    // every sample drawn at an x that is one of the times.
    const std::set<double> times(time.begin(), time.end());
    const double from = time[20000 - 30];
    const double to = time[20000 + 30];
    figure.setViewRange(from, to, -1.5, 1.5);
    const Scene scene = figure.scene();
    REQUIRE(scene.lines.size() == 1);
    long long drawn = 0;
    long long elsewhere = 0;
    for (const auto& run : scene.lines[0].values) {
        for (const Point& point : run) {
            ++drawn;
            elsewhere += times.contains(point.x()) ? 0 : 1;
        }
    }
    CHECK(drawn >= 60);
    CHECK(elsewhere == 0);
    // And a sample read where its element is.
    const std::optional<Point> sample = figure.plot().sampleAt(0, 20001);
    REQUIRE(sample.has_value());
    CHECK(same(sample->x(), time[20001]));

    // A line's own time base held in stretches is counted at what it holds.
    Figure own;
    own.plot().addLine(values.data(), static_cast<long long>(values.size()), "line");
    const long long without = own.plot().heldDoubles();
    own.plot().setLineTime(0, time.data(), static_cast<long long>(time.size()));
    CHECK(own.plot().heldDoubles() - without < static_cast<long long>(time.size()) / 1000);
}
