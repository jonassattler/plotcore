// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-License-Identifier: BSD-3-Clause

#include "plotcore/TimeBase.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace plotcore {
namespace {

/// The `k`th value of a stretch's line. The one place it is computed, so that
/// what a stretch was checked against and what it gives back are the same
/// arithmetic.
double onLine(double start, double step, long long k)
{
    return start + static_cast<double>(k) * step;
}

/// The same double: equal, and of the same sign, so that -0 is not given back
/// as 0.
bool same(double a, double b)
{
    return a == b && std::signbit(a) == std::signbit(b);
}

/// A double as an integer that counts ulps: neighbouring doubles are
/// neighbouring integers, across zero too, where -0 and 0 are the one 0.
std::int64_t ordered(double value)
{
    std::uint64_t bits = 0;
    std::memcpy(&bits, &value, sizeof bits);
    constexpr std::uint64_t kSign = std::uint64_t{1} << 63;
    // Negative: minus its magnitude, in two's complement by unsigned wrap.
    const std::uint64_t counted = (bits & kSign) != 0 ? ~(bits & ~kSign) + 1 : bits;
    std::int64_t out = 0;
    std::memcpy(&out, &counted, sizeof out);
    return out;
}

double fromOrdered(std::int64_t value)
{
    std::uint64_t counted = 0;
    std::memcpy(&counted, &value, sizeof counted);
    constexpr std::uint64_t kSign = std::uint64_t{1} << 63;
    const std::uint64_t bits = value < 0 ? (~counted + 1) | kSign : counted;
    double out = 0.0;
    std::memcpy(&out, &bits, sizeof out);
    return out;
}

/// How many ulps `a` lies above `b`, by a subtraction that wraps rather than
/// overflows: two doubles far apart answer something far from zero either
/// way, since no two finite doubles are within 127 of 2^64 ulps apart.
std::int64_t ulpsAbove(double a, double b)
{
    const std::int64_t x = ordered(a);
    const std::int64_t y = ordered(b);
    std::uint64_t ux = 0;
    std::uint64_t uy = 0;
    std::memcpy(&ux, &x, sizeof ux);
    std::memcpy(&uy, &y, sizeof uy);
    const std::uint64_t difference = ux - uy;
    std::int64_t out = 0;
    std::memcpy(&out, &difference, sizeof out);
    return out;
}

/// The size a Stretch is held at, in doubles.
constexpr long long kStretchDoubles = 5;
/// How far a nudged stretch's step is fitted over, in elements.
constexpr long long kFitWindow = 4096;

} // namespace

TimeBase::TimeBase(const double* values, long long count)
{
    const long long n = values == nullptr ? 0 : std::max<long long>(count, 0);
    size_ = n;

    bool up = true;
    bool down = true;
    for (long long i = 0; i < n && (up || down); ++i) {
        if (!std::isfinite(values[i])) {
            up = down = false;
            break;
        }
        if (i > 0) {
            up = up && values[i - 1] <= values[i];
            down = down && values[i - 1] >= values[i];
        }
    }
    up_ = up;
    down_ = down;

    // The stretches, greedily. From each element: as far as its first step
    // holds exactly; failing that, as far as a step fitted over a window holds
    // to within a nudge. Long enough, that is a stretch; otherwise the element
    // waits among the values for the next attempt. An attempt too short to
    // keep is known by one look at where its shortest stretch would end, so
    // this is linear, and about 3 ns an element of noise.
    // An explicit stretch's offset is where its values are in `values` until
    // the end, when they are copied only if the stretches are kept: a time base
    // of noise is copied once, as a whole one was.
    std::vector<Stretch> stretches;
    long long explicitCount = 0;
    std::vector<std::int8_t> nudges;
    std::vector<std::int8_t> trial;
    std::vector<std::int8_t> best;
    long long pending = 0;
    const auto explicitUpTo = [&](long long end) {
        if (pending < end) {
            Stretch stretch;
            stretch.first = pending;
            stretch.count = end - pending;
            stretch.offset = pending;
            explicitCount += end - pending;
            stretches.push_back(stretch);
        }
    };
    // How far from `i` the line of `step` holds to within a nudge, each kept
    // in `out`.
    const auto nudgedFrom = [&](long long i, double step, std::vector<std::int8_t>& out) {
        out.clear();
        const double start = values[i];
        long long j = i;
        for (; j < n; ++j) {
            const double line = onLine(start, step, j - i);
            if (!std::isfinite(line) || !std::isfinite(values[j])) {
                break;
            }
            const std::int64_t off = ulpsAbove(values[j], line);
            if (off < -127 || off > 127 || !same(fromOrdered(ordered(line) + off), values[j])) {
                break;
            }
            out.push_back(static_cast<std::int8_t>(off));
        }
        return j;
    };

    // Attempts that failed in a row: past kGivingUp, the time base is noise
    // here, and an attempt is made at every kStride-th element, which loses a
    // stretch at most kStride - 1 elements to the values.
    constexpr long long kGivingUp = 256;
    constexpr long long kStride = 8;
    long long failed = 0;
    const auto onward = [&]() {
        ++failed;
        return failed > kGivingUp ? kStride : 1;
    };
    long long i = 0;
    while (i + 1 < n) {
        const double start = values[i];
        if (!std::isfinite(start)) {
            i += onward();
            continue;
        }
        const double step = values[i + 1] - values[i];
        // A stretch too short to keep is known by its last element, without
        // walking up to it: noise is passed over at the cost of one look.
        const long long shortEnd = i + kShortestEven - 1;
        long long j = i;
        if (std::isfinite(step) &&
            (shortEnd >= n || same(values[shortEnd], onLine(start, step, shortEnd - i)))) {
            while (j < n && same(values[j], onLine(start, step, j - i))) {
                ++j;
            }
        }
        if (j - i >= kShortestEven) {
            explicitUpTo(i);
            Stretch stretch;
            stretch.first = i;
            stretch.count = j - i;
            stretch.start = start;
            stretch.step = step;
            stretch.kind = Kind::Even;
            stretches.push_back(stretch);
            i = j;
            pending = j;
            failed = 0;
            continue;
        }

        // Nearly even: the line through this element and one a window on. A
        // window across a change of step fits neither side, and the stretch
        // it gives ends short; fitted again up to where it ended, it is the
        // side this element is on.
        const long long window = std::min(kFitWindow, n - 1 - i);
        long long reach = i;
        double fitted = 0.0;
        const auto nearLine = [&](long long at, double along) {
            const std::int64_t off = ulpsAbove(values[at], onLine(start, along, at - i));
            return off >= -127 && off <= 127;
        };
        if (window >= kShortestNudged - 1) {
            fitted = (values[i + window] - start) / static_cast<double>(window);
            const bool worth = std::isfinite(fitted) && std::isfinite(values[i + window]) &&
                               nearLine(i + kShortestNudged - 1, fitted);
            reach = worth ? nudgedFrom(i, fitted, best) : i;
            if (reach - i < window / 2 && reach - i > 2) {
                const double again =
                    (values[reach - 1] - start) / static_cast<double>(reach - 1 - i);
                const long long further = std::isfinite(again) ? nudgedFrom(i, again, trial) : i;
                if (further > reach) {
                    reach = further;
                    fitted = again;
                    best.swap(trial);
                }
            }
        }
        if (reach - i >= kShortestNudged) {
            explicitUpTo(i);
            Stretch stretch;
            stretch.first = i;
            stretch.count = reach - i;
            stretch.start = start;
            stretch.step = fitted;
            stretch.offset = static_cast<long long>(nudges.size());
            stretch.kind = Kind::Nudged;
            nudges.insert(nudges.end(), best.begin(), best.begin() + (reach - i));
            stretches.push_back(stretch);
            i = reach;
            pending = reach;
            failed = 0;
            continue;
        }
        i += onward();
    }
    explicitUpTo(n);

    // Whole unless the stretches hold at most half: a nudge is an eighth of a
    // double.
    const auto inStretches = static_cast<long long>(stretches.size()) * kStretchDoubles +
                             explicitCount + (static_cast<long long>(nudges.size()) + 7) / 8;
    whole_ = n == 0 || 2 * inStretches > n;
    if (whole_) {
        values_.assign(values, values + n);
        Stretch stretch;
        stretch.count = n;
        stretches_ = {stretch};
    }
    else {
        values_.reserve(static_cast<std::size_t>(explicitCount));
        for (Stretch& stretch : stretches) {
            if (stretch.kind == Kind::Explicit) {
                const long long from = stretch.offset;
                stretch.offset = static_cast<long long>(values_.size());
                values_.insert(values_.end(), values + from, values + from + stretch.count);
            }
        }
        stretches_ = std::move(stretches);
        nudges_ = std::move(nudges);
    }
}

void TimeBase::append(const TimeBase& piece)
{
    if (piece.empty()) {
        return;
    }
    if (empty()) {
        *this = piece;
        return;
    }
    const double last = at(size_ - 1);
    const double first = piece.at(0);
    up_ = up_ && piece.up_ && last <= first;
    down_ = down_ && piece.down_ && last >= first;
    // A whole one is one explicit stretch, which it goes on being.
    whole_ = false;
    for (Stretch stretch : piece.stretches_) {
        stretch.first += size_;
        if (stretch.kind == Kind::Explicit) {
            stretch.offset += static_cast<long long>(values_.size());
        }
        else if (stretch.kind == Kind::Nudged) {
            stretch.offset += static_cast<long long>(nudges_.size());
        }
        stretches_.push_back(stretch);
    }
    // Offsets above were shifted by the sizes before these grow.
    values_.insert(values_.end(), piece.values_.begin(), piece.values_.end());
    nudges_.insert(nudges_.end(), piece.nudges_.begin(), piece.nudges_.end());
    size_ += piece.size_;
}

std::size_t TimeBase::stretchOf(long long i) const
{
    const auto after =
        std::upper_bound(stretches_.begin(), stretches_.end(), i,
                         [](long long at, const Stretch& stretch) { return at < stretch.first; });
    return static_cast<std::size_t>(std::max<std::ptrdiff_t>(after - stretches_.begin() - 1, 0));
}

double TimeBase::inStretch(const Stretch& stretch, long long k) const
{
    switch (stretch.kind) {
    case Kind::Even:
        return onLine(stretch.start, stretch.step, k);
    case Kind::Nudged:
        return fromOrdered(ordered(onLine(stretch.start, stretch.step, k)) +
                           nudges_[static_cast<std::size_t>(stretch.offset + k)]);
    case Kind::Explicit:
        break;
    }
    return values_[static_cast<std::size_t>(stretch.offset + k)];
}

double TimeBase::at(long long i) const
{
    if (i < 0 || i >= size_) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    if (whole_) {
        return values_[static_cast<std::size_t>(i)];
    }
    const Stretch& stretch = stretches_[stretchOf(i)];
    return inStretch(stretch, i - stretch.first);
}

long long TimeBase::before(long long count, double x) const
{
    count = std::clamp<long long>(count, 0, size_);
    const auto isBefore = [&](double t) { return up_ ? t < x : t >= x; };
    // The stretch the answer is in: the last whose first element is before x,
    // since every element of every stretch ahead of it is. Then inside it.
    std::size_t low = 0;
    std::size_t high = stretches_.size();
    while (low < high) {
        const std::size_t mid = low + (high - low) / 2;
        const Stretch& stretch = stretches_[mid];
        if (stretch.first < count && isBefore(inStretch(stretch, 0))) {
            low = mid + 1;
        }
        else {
            high = mid;
        }
    }
    if (low == 0) {
        return 0;
    }
    const Stretch& stretch = stretches_[low - 1];
    long long from = 1;
    long long to = std::min(stretch.count, count - stretch.first);
    while (from < to) {
        const long long mid = from + (to - from) / 2;
        if (isBefore(inStretch(stretch, mid))) {
            from = mid + 1;
        }
        else {
            to = mid;
        }
    }
    return stretch.first + from;
}

std::optional<Span> TimeBase::extent(long long count) const
{
    count = std::clamp<long long>(count, 0, size_);
    double low = std::numeric_limits<double>::infinity();
    double high = -low;
    const auto take = [&](double t) {
        if (std::isfinite(t)) {
            low = std::min(low, t);
            high = std::max(high, t);
        }
    };
    for (const Stretch& stretch : stretches_) {
        const long long length = std::min(stretch.count, count - stretch.first);
        if (length <= 0) {
            break;
        }
        const double first = inStretch(stretch, 0);
        const double last = inStretch(stretch, length - 1);
        if (stretch.kind == Kind::Even && std::isfinite(first) && std::isfinite(last)) {
            // On its line, so its ends are its extent.
            take(first);
            take(last);
            continue;
        }
        for (long long k = 0; k < length; ++k) {
            take(inStretch(stretch, k));
        }
    }
    if (!(low <= high)) {
        return std::nullopt;
    }
    return Span{low, high};
}

double TimeBase::positiveMinimum(long long count) const
{
    count = std::clamp<long long>(count, 0, size_);
    double best = 0.0;
    const auto take = [&](double t) {
        if (t > 0.0 && std::isfinite(t) && (best == 0.0 || t < best)) {
            best = t;
        }
    };
    for (const Stretch& stretch : stretches_) {
        const long long length = std::min(stretch.count, count - stretch.first);
        if (length <= 0) {
            break;
        }
        const double first = inStretch(stretch, 0);
        const double last = inStretch(stretch, length - 1);
        if (stretch.kind == Kind::Even && std::isfinite(first) && std::isfinite(last)) {
            // On its line, so it runs one way: its least value above zero is
            // the first above zero rising, and the last above zero falling.
            const bool rising = stretch.step >= 0.0;
            long long from = 0;
            long long to = length;
            while (from < to) {
                const long long mid = from + (to - from) / 2;
                if ((inStretch(stretch, mid) > 0.0) != rising) {
                    from = mid + 1;
                }
                else {
                    to = mid;
                }
            }
            // Rising, `from` is the first above zero; falling, the first not.
            const long long k = rising ? from : from - 1;
            if (k >= 0 && k < length) {
                take(inStretch(stretch, k));
            }
            continue;
        }
        for (long long k = 0; k < length; ++k) {
            take(inStretch(stretch, k));
        }
    }
    return best;
}

long long TimeBase::doubles() const
{
    if (whole_) {
        return static_cast<long long>(values_.size());
    }
    return static_cast<long long>(stretches_.size()) * kStretchDoubles +
           static_cast<long long>(values_.size()) +
           (static_cast<long long>(nudges_.size()) + 7) / 8;
}

int TimeBase::evenStretches() const
{
    return static_cast<int>(
        std::count_if(stretches_.begin(), stretches_.end(),
                      [](const Stretch& stretch) { return stretch.kind == Kind::Even; }));
}

int TimeBase::nudgedStretches() const
{
    return static_cast<int>(
        std::count_if(stretches_.begin(), stretches_.end(),
                      [](const Stretch& stretch) { return stretch.kind == Kind::Nudged; }));
}

} // namespace plotcore
