// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-License-Identifier: BSD-3-Clause

#include "References.hpp"

#include "plotcore/Projection.hpp"
#include "plotcore/Ticks.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace plotcore {

namespace {

constexpr double kInfinity = std::numeric_limits<double>::infinity();
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// How far past the pane's edges a rule is drawn, as a share of the pane: far
// enough that a wide stroke's end lies outside the border it is clipped to,
// and no further, so a rule is a few segments and not a line to infinity a
// host has to clip in coordinates it cannot hold.
constexpr double kOver = 0.02;
constexpr double kLow = -kOver;
constexpr double kHigh = 1.0 + kOver;

// A point in the pane's upright square: u along x, v up y.
struct Upright
{
    double u = 0.0;
    double v = 0.0;
};

// Where a value lies along an axis: 0 at its low end, 1 at its high end. An
// infinity lies beyond either end, and so does what a logarithmic axis has no
// place for: below everything it shows.
double along(double value, const ReferenceAxis& axis)
{
    if (std::isnan(value)) {
        return kNaN;
    }
    if (std::isinf(value)) {
        return value;
    }
    if (axis.logarithmic && !(value > 0.0)) {
        return -kInfinity;
    }
    return fractionOn(value, axis.low, axis.high, axis.logarithmic, axis.base);
}

// The value at a place along an axis; the inverse of along().
double valueAt(double fraction, const ReferenceAxis& axis)
{
    if (axis.logarithmic) {
        const double low = std::log(axis.low);
        const double high = std::log(axis.high);
        return std::exp(low + fraction * (high - low));
    }
    return axis.low + fraction * (axis.high - axis.low);
}

Point placed(const ReferenceFrame& frame, Upright at)
{
    const PaneRect& a = frame.area;
    if (frame.flipped) {
        return {a.x + at.v * a.width, a.y + (1.0 - at.u) * a.height};
    }
    return {a.x + at.u * a.width, a.y + (1.0 - at.v) * a.height};
}

// The part of the segment from `from` to `to` inside the square from `low` to
// `high` (Liang and Barsky), and whether each end had to be cut to it.
struct Clipped
{
    Upright from;
    Upright to;
    bool cutFrom = false;
    bool cutTo = false;
};

std::optional<Clipped> clip(Upright from, Upright to, double low = kLow, double high = kHigh)
{
    double t0 = 0.0;
    double t1 = 1.0;
    const double du = to.u - from.u;
    const double dv = to.v - from.v;
    // p t <= q, for every edge.
    const auto edge = [&](double p, double q) {
        if (p == 0.0) {
            return q >= 0.0;
        }
        const double r = q / p;
        if (p < 0.0) {
            if (r > t1) {
                return false;
            }
            t0 = std::max(t0, r);
        }
        else {
            if (r < t0) {
                return false;
            }
            t1 = std::min(t1, r);
        }
        return true;
    };
    if (!edge(-du, from.u - low) || !edge(du, high - from.u) || !edge(-dv, from.v - low) ||
        !edge(dv, high - from.v)) {
        return std::nullopt;
    }
    Clipped out;
    out.from = {from.u + t0 * du, from.v + t0 * dv};
    out.to = {from.u + t1 * du, from.v + t1 * dv};
    out.cutFrom = t0 > 0.0;
    out.cutTo = t1 < 1.0;
    return out;
}

// A polyline in the upright square, broken where a point is not finite and
// cut to the square: what is left, run by run.
std::vector<std::vector<Upright>> clipped(std::span<const Upright> points)
{
    std::vector<std::vector<Upright>> runs;
    bool open = false;
    for (std::size_t i = 0; i + 1 < points.size(); ++i) {
        const Upright a = points[i];
        const Upright b = points[i + 1];
        if (!std::isfinite(a.u) || !std::isfinite(a.v) || !std::isfinite(b.u) ||
            !std::isfinite(b.v)) {
            open = false;
            continue;
        }
        const std::optional<Clipped> part = clip(a, b);
        if (!part) {
            open = false;
            continue;
        }
        if (open && !part->cutFrom) {
            runs.back().push_back(part->to);
        }
        else {
            runs.push_back({part->from, part->to});
        }
        open = !part->cutTo;
    }
    return runs;
}

Rgba inkOf(const Reference& reference, const ReferenceFrame& frame)
{
    return reference.colour.value_or(frame.ink);
}

double widthOf(const Reference& reference, const ReferenceFrame& frame)
{
    return reference.width > 0.0 ? reference.width : frame.ruleWidth;
}

// Stroke runs in the upright square as segments on the pane, cut into dashes
// as a line's are.
void stroke(const std::vector<std::vector<Upright>>& runs, const Reference& reference,
            const ReferenceFrame& frame, std::vector<Mark>& out)
{
    std::vector<Point> points;
    std::vector<PlotRun> pieces;
    for (const auto& run : runs) {
        if (run.size() < 2) {
            continue;
        }
        const int first = static_cast<int>(points.size());
        for (const Upright& at : run) {
            points.push_back(placed(frame, at));
        }
        pieces.push_back({first, static_cast<int>(run.size())});
    }
    if (points.empty()) {
        return;
    }
    const double width = widthOf(reference, frame);
    if (reference.dash != Dash::Solid) {
        // Every segment of a reference is dashed; the ones that join two runs
        // are not segments and are never read.
        const std::vector<unsigned char> dashed(points.size() - 1, 1);
        const bool dotted = reference.dash == Dash::Dotted;
        dashRuns(points, pieces, dashed, dotted ? std::max(width, 1.0) : frame.dashLength,
                 dotted ? frame.dotGap : frame.dashGap);
    }
    const Rgba ink = inkOf(reference, frame);
    for (const PlotRun& piece : pieces) {
        for (int i = piece.first; i + 1 < piece.first + piece.count; ++i) {
            Mark mark;
            mark.kind = Mark::Kind::Segment;
            mark.layer = Mark::Layer::Data;
            mark.clipped = true;
            mark.from = points[static_cast<std::size_t>(i)];
            mark.to = points[static_cast<std::size_t>(i) + 1];
            mark.stroke = ink;
            mark.width = width;
            out.push_back(mark);
        }
    }
}

void write(const std::string& text, Point at, TextItem::Align across, TextItem::Align down,
           Rgba colour, std::vector<Mark>& out)
{
    if (text.empty()) {
        return;
    }
    Mark mark;
    mark.kind = Mark::Kind::Text;
    mark.layer = Mark::Layer::Data;
    mark.clipped = true;
    mark.from = at;
    mark.text.text = mark.text.base = text;
    mark.text.at = at;
    mark.text.across = across;
    mark.text.down = down;
    mark.text.role = TextRole::Note;
    mark.text.colour = colour;
    out.push_back(std::move(mark));
}

bool inside(double fraction)
{
    return fraction >= 0.0 && fraction <= 1.0;
}

// A rule across the pane, at `at` along one axis. Its label stands at the
// end of it -- the top of a rule that runs up the pane, the right of one that
// runs across -- beside it and inside the pane.
void rule(const Reference& reference, const ReferenceFrame& frame, bool alongX, double at,
          std::vector<Mark>& out)
{
    if (!inside(at)) {
        return;
    }
    const Upright from = alongX ? Upright{at, kLow} : Upright{kLow, at};
    const Upright to = alongX ? Upright{at, kHigh} : Upright{kHigh, at};
    stroke({{from, to}}, reference, frame, out);
    const Point end = placed(frame, alongX ? Upright{at, 1.0} : Upright{1.0, at});
    const PaneRect& a = frame.area;
    // Up the pane: an x rule upright, a y rule flipped.
    const bool upward = alongX != frame.flipped;
    if (upward) {
        write(reference.label, {end.x() + frame.gap, a.y + frame.gap}, TextItem::Align::Start,
              TextItem::Align::Start, inkOf(reference, frame), out);
    }
    else {
        write(reference.label, {a.x + a.width - frame.gap, end.y() - frame.gap},
              TextItem::Align::End, TextItem::Align::End, inkOf(reference, frame), out);
    }
}

void slope(const Reference& reference, const ReferenceFrame& frame, std::vector<Mark>& out)
{
    if (!std::isfinite(reference.x0) || !std::isfinite(reference.y0) ||
        !std::isfinite(reference.slope)) {
        return;
    }
    const double intercept = reference.y0 - reference.slope * reference.x0;
    // Straight on the pane when both axes are linear, and when both are
    // logarithmic and the rule runs through the origin: log y = log s + log x,
    // whatever the two bases. Anything else is a curve, sampled every other
    // pixel across the pane.
    const bool straight = (!frame.x.logarithmic && !frame.y.logarithmic) ||
                          (frame.x.logarithmic && frame.y.logarithmic && reference.slope > 0.0 &&
                           std::abs(intercept) <= 1e-12 * std::max(std::abs(reference.y0), 1e-300));
    const double across = frame.flipped ? frame.area.height : frame.area.width;
    const int count = straight ? 2 : std::clamp(static_cast<int>(across / 2.0), 16, 4096);
    std::vector<Upright> samples;
    samples.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        const double u = kLow + (kHigh - kLow) * i / (count - 1);
        const double x = valueAt(u, frame.x);
        const double y = reference.y0 + reference.slope * (x - reference.x0);
        const double v = along(y, frame.y);
        samples.push_back({u, std::isfinite(v) ? v : kNaN});
    }
    const std::vector<std::vector<Upright>> runs = clipped(samples);
    stroke(runs, reference, frame, out);
    // The label where the rule leaves the pane furthest along x, standing
    // back from that end into the pane: above it in the pane's lower half,
    // below it in the upper.
    std::optional<Upright> last;
    for (const auto& run : runs) {
        for (std::size_t i = 0; i + 1 < run.size(); ++i) {
            if (const std::optional<Clipped> seen = clip(run[i], run[i + 1], 0.0, 1.0)) {
                for (const Upright& at : {seen->from, seen->to}) {
                    if (!last || at.u > last->u) {
                        last = at;
                    }
                }
            }
        }
    }
    if (last) {
        const Point end = placed(frame, *last);
        const bool low = end.y() > frame.area.y + frame.area.height / 2.0;
        write(reference.label,
              {end.x() - frame.gap, low ? end.y() - frame.gap : end.y() + frame.gap},
              TextItem::Align::End, low ? TextItem::Align::End : TextItem::Align::Start,
              inkOf(reference, frame), out);
    }
}

void box(const Reference& reference, const ReferenceFrame& frame, std::vector<Mark>& out)
{
    double u0 = along(reference.x0, frame.x);
    double u1 = along(reference.x1, frame.x);
    double v0 = along(reference.y0, frame.y);
    double v1 = along(reference.y1, frame.y);
    if (std::isnan(u0) || std::isnan(u1) || std::isnan(v0) || std::isnan(v1)) {
        return;
    }
    if (u1 < u0) {
        std::swap(u0, u1);
    }
    if (v1 < v0) {
        std::swap(v0, v1);
    }
    const double left = std::max(u0, kLow);
    const double right = std::min(u1, kHigh);
    const double bottom = std::max(v0, kLow);
    const double top = std::min(v1, kHigh);
    if (!(left < right) || !(bottom < top)) {
        return;
    }
    if (reference.fill.alpha > 0.0) {
        const Point p = placed(frame, {left, bottom});
        const Point q = placed(frame, {right, top});
        Mark mark;
        mark.kind = Mark::Kind::Box;
        mark.layer = Mark::Layer::Data;
        mark.clipped = true;
        mark.from = {std::min(p.x(), q.x()), std::min(p.y(), q.y())};
        mark.to = {std::max(p.x(), q.x()), std::max(p.y(), q.y())};
        mark.fill = reference.fill;
        out.push_back(mark);
    }
    // Each edge the box has, and only where it lies across the pane: a bound
    // at an infinity is no edge.
    std::vector<std::vector<Upright>> edges;
    if (std::isfinite(u0)) {
        edges.push_back({{u0, bottom}, {u0, top}});
    }
    if (std::isfinite(u1)) {
        edges.push_back({{u1, bottom}, {u1, top}});
    }
    if (std::isfinite(v0)) {
        edges.push_back({{left, v0}, {right, v0}});
    }
    if (std::isfinite(v1)) {
        edges.push_back({{left, v1}, {right, v1}});
    }
    std::vector<std::vector<Upright>> runs;
    for (const auto& edge : edges) {
        for (auto& run : clipped(edge)) {
            runs.push_back(std::move(run));
        }
    }
    stroke(runs, reference, frame, out);
    // The label inside the corner of what shows of the box that is top left
    // on the pane.
    const Point p = placed(frame, {std::max(u0, 0.0), std::max(v0, 0.0)});
    const Point q = placed(frame, {std::min(u1, 1.0), std::min(v1, 1.0)});
    if (std::max(u0, 0.0) < std::min(u1, 1.0) && std::max(v0, 0.0) < std::min(v1, 1.0)) {
        write(reference.label,
              {std::min(p.x(), q.x()) + frame.gap, std::min(p.y(), q.y()) + frame.gap},
              TextItem::Align::Start, TextItem::Align::Start, inkOf(reference, frame), out);
    }
}

void text(const Reference& reference, const ReferenceFrame& frame, std::vector<Mark>& out)
{
    const double u = along(reference.x0, frame.x);
    const double v = along(reference.y0, frame.y);
    if (!inside(u) || !inside(v)) {
        return;
    }
    write(reference.label, placed(frame, {u, v}), reference.across, reference.down,
          inkOf(reference, frame), out);
}

} // namespace

void composeReferences(std::span<const std::pair<int, Reference>> references,
                       const ReferenceFrame& frame, std::vector<Mark>& under,
                       std::vector<Mark>& over)
{
    if (!(frame.area.width > 0.0) || !(frame.area.height > 0.0)) {
        return;
    }
    for (const auto& [id, reference] : references) {
        std::vector<Mark>& out = reference.over ? over : under;
        switch (reference.kind) {
        case Reference::Kind::XRule:
            rule(reference, frame, true, along(reference.x0, frame.x), out);
            break;
        case Reference::Kind::YRule:
            rule(reference, frame, false, along(reference.y0, frame.y), out);
            break;
        case Reference::Kind::Slope:
            slope(reference, frame, out);
            break;
        case Reference::Kind::Box:
            box(reference, frame, out);
            break;
        case Reference::Kind::Text:
            text(reference, frame, out);
            break;
        }
    }
}

void referenceExtent(const Reference& reference, std::vector<double>& xs, std::vector<double>& ys)
{
    switch (reference.kind) {
    case Reference::Kind::XRule:
        xs.push_back(reference.x0);
        break;
    case Reference::Kind::YRule:
        ys.push_back(reference.y0);
        break;
    case Reference::Kind::Box:
        xs.push_back(reference.x1);
        ys.push_back(reference.y1);
        [[fallthrough]];
    case Reference::Kind::Slope:
    case Reference::Kind::Text:
        xs.push_back(reference.x0);
        ys.push_back(reference.y0);
        break;
    }
}

} // namespace plotcore
