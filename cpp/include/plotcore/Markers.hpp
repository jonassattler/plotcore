// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

// What a point is drawn as, and the one place its geometry is written down.
//
// A point's shape can say what its colour says -- a run that failed is a cross,
// one not checked a diamond -- so that what it says never rests on the colour
// alone, which a reader may not see and a page in grey does not show. Every
// host paints these shapes from the numbers below and decides nothing of its
// own: Qt, egui and matplotlib each have a circle, and no two have the same
// square. plotcore paints them itself where a scatter is an image of the pane
// (paintMarkers), and a dense scatter must not turn its crosses into discs at
// the moment it crosses kMaxMarkers -- so the image's shapes are these too.
//
// The shapes are sized so that they weigh about the same: a square has the
// circle's area, a diamond is that square turned, and a cross and a plus fill
// the circle's box, as matplotlib's do.

#include "plotcore/Types.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace plotcore {

/// What a point, or a line's sample, is drawn as.
enum class MarkerShape
{
    Circle,
    Square,
    Diamond,
    Cross,
    Plus,
};

[[nodiscard]] const char* markerShapeName(MarkerShape shape);
[[nodiscard]] bool markerShapeOf(const std::string& name, MarkerShape& out);

/// Half a square's side for a circle of radius one: the square of the circle's
/// area, sqrt(pi) / 2.
inline constexpr double kMarkerSquare = 0.88622692545275801;

/// One marker's geometry, in whatever pixels `radius` is in, centred on its
/// point:
///
///  - **Circle**: a disc of `radius`.
///  - **Square**: a square, its sides along the axes, of half side
///    `radius * kMarkerSquare`.
///  - **Diamond**: the same square turned a quarter of a right angle, so its
///    corners are `radius * kMarkerSquare * sqrt(2)` from the centre along the
///    axes.
///  - **Plus**: two bars `edge` wide crossing at the centre along the axes,
///    each reaching `radius` from it.
///  - **Cross**: the plus turned the same way, its bars reaching the corners
///    of the circle's box, (+-radius, +-radius).
///
/// A circle, a square and a diamond are filled, or hollow: a band `edge` wide
/// inside the outline, so a hollow marker is as large as a filled one. A cross
/// and a plus are their bars whatever `filled` says. Every marker is in one
/// colour.
struct Marker
{
    MarkerShape shape = MarkerShape::Circle;
    bool filled = true;
    double radius = 2.0;
    double edge = 1.0;

    /// Whether it is drawn as bars or a band rather than an area: a hollow
    /// shape, a cross or a plus.
    [[nodiscard]] bool stroked() const;
    /// How far it reaches from its centre: the radius of the circle that
    /// holds it, which is what a dot of it covers and what it can reach onto
    /// the pane from off it.
    [[nodiscard]] double reach() const;
    /// The signed distance from (`dx`, `dy`), measured from the centre, to
    /// the marker's edge: negative inside it. A pixel is covered by
    /// `1/2 - distance`, clamped to 0..1, as a host's antialiased shape is.
    [[nodiscard]] double distance(double dx, double dy) const;
};

/// The width of a hollow marker's band, and of a cross's or a plus's bars, for
/// a marker of `radius`: half of it, and never under one pixel nor over
/// `widest` -- the accent's width, which is what a bar of a line is drawn at
/// when it is to be seen.
[[nodiscard]] double markerEdgeFor(double radius, double widest);

/// Markers, `marker` in device pixels, at `centres` in device pixels from the
/// image's top left, each in its colour -- `colours` holds one a marker, or one
/// for them all -- composited in the order given into an image `width` by
/// `height`, premultiplied RGBA, eight bits a channel, the top row first. A
/// pixel is covered by a marker as Marker::distance says: the antialiased edge
/// a host's own shape has, so a scatter drawn as an image is the scatter drawn
/// as markers. The centre is taken to the nearest sixteenth of a pixel, from
/// which the coverage is stamped rather than worked out again. Spread over the
/// pool in bands of rows, each band taking its markers in the order given, so
/// the image is the same whatever the number of threads.
void paintMarkers(std::span<const Point> centres, std::span<const Rgba> colours,
                  const Marker& marker, int width, int height, std::vector<std::uint8_t>& out);

} // namespace plotcore
