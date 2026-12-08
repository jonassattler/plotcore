// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

// A time base held for less than a double an element, and given back exactly.
//
// A line's x is a time base when its samples are not evenly spaced, and a time
// base was held whole: one double an element, 2 GB for the 250 million samples
// of metasim's largest test (3.5 of docs/metasim-needs.md), on top of the line
// itself. An index axis (Plot::setLineIndexAxis) costs nothing, and covers a
// time base that is even all the way. A solver with an adaptive step is even in
// pieces: its step holds for a stretch, then changes, then holds again.
//
// So a time base is held as stretches, and **every stretch gives back every
// element of it to the bit**: nothing is approximated, and a picture drawn
// against it is the picture drawn against the values -- the same xs, the same
// columns, the same bisections. A stretch is one of three things:
//
// - **Even**: its first value and its step, element k being `start + k * step`
//   as at() computes it. A solver that adds its step to the time it has is
//   this, exactly, for as long as the time stays within one power of two: a
//   double there is a multiple of one ulp, so adding the same step adds the
//   same whole number of them every time. Its step is the first difference.
// - **Nudged**: the same line and a byte an element, how many ulps the element
//   lies off it. A time base computed as `t0 + k * h` -- numpy's arange and
//   linspace -- is no even stretch, because `h` rounds differently at each k,
//   and is a line to within an ulp or two; its step is fitted over a window,
//   so the nudges stay small for hundreds of thousands of elements. An eighth
//   of what the values hold.
// - **Explicit**: its values, where neither holds.
//
// An even stretch is at least kShortestEven long and a nudged one
// kShortestNudged, so that a time base of noise is not cut into stretches of
// two. A time base is held in stretches when they hold at most half of what the
// values would, and whole otherwise -- which is also the form a source other
// than Plot hands a projection as a pointer (PlotAxis::values).
//
// It answers what Plot and a projection ask of a time base: the value at an
// element, how many elements lie before a value in the order it runs (a
// bisection, over the stretches and then inside one), its extent and its least
// value above zero, and whether it runs one way at all.

#include "plotcore/Camera.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace plotcore {

class TimeBase
{
public:
    /// An even stretch shorter than this is held otherwise...
    static constexpr long long kShortestEven = 16;
    /// ...and a nudged one shorter than this.
    static constexpr long long kShortestNudged = 64;

    TimeBase() = default;
    /// The first `count` of `values`.
    TimeBase(const double* values, long long count);

    /// `piece` after the elements already held: a time base read in pieces,
    /// held as one. A stretch does not reach across the seam.
    void append(const TimeBase& piece);

    [[nodiscard]] long long size() const { return size_; }
    [[nodiscard]] bool empty() const { return size_ == 0; }
    /// Element `i`; NaN past either end.
    [[nodiscard]] double at(long long i) const;
    /// The values, when they are held whole; null when it is held in stretches.
    [[nodiscard]] const double* data() const { return whole_ ? values_.data() : nullptr; }

    /// Whether every element is finite and they run one way, and which way.
    [[nodiscard]] bool sorted() const { return up_ || down_; }
    [[nodiscard]] bool ascending() const { return up_; }

    /// How many of the first `count` elements lie before `x` in the order the
    /// time base runs: below it when it ascends, at or above it when it
    /// descends. What a window of x is turned into a window of elements by.
    [[nodiscard]] long long before(long long count, double x) const;

    /// The finite extent of the first `count` elements; none when no element
    /// is finite.
    [[nodiscard]] std::optional<Span> extent(long long count) const;
    /// The least of the first `count` elements above zero; 0 for none.
    [[nodiscard]] double positiveMinimum(long long count) const;

    /// The doubles it holds: what a budget counts it as.
    [[nodiscard]] long long doubles() const;
    /// How many of its stretches are even, and how many nudged: 0 when it is
    /// held whole.
    [[nodiscard]] int evenStretches() const;
    [[nodiscard]] int nudgedStretches() const;

private:
    enum class Kind : std::uint8_t
    {
        Even,
        Nudged,
        Explicit,
    };

    struct Stretch
    {
        long long first = 0;
        long long count = 0;
        /// An even or nudged stretch's line: its first value and its step.
        double start = 0.0;
        double step = 0.0;
        /// Where a nudged stretch's nudges begin in nudges_, or an explicit
        /// one's values in values_.
        long long offset = 0;
        Kind kind = Kind::Explicit;
    };

    [[nodiscard]] std::size_t stretchOf(long long i) const;
    [[nodiscard]] double inStretch(const Stretch& stretch, long long k) const;

    std::vector<Stretch> stretches_;
    std::vector<double> values_;
    std::vector<std::int8_t> nudges_;
    long long size_ = 0;
    bool whole_ = true;
    /// Every element finite, and none below the one before it; and none above.
    bool up_ = true;
    bool down_ = true;
};

} // namespace plotcore
