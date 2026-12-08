// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

// A scene written down as an SVG document: the plot as a file.
//
// An application wants to put a plot in a report, and a scene asked for as a
// picture (SceneRequest::picture, paper, transparent) has everything a file
// needs -- but every host would have written its own writer, and no two would
// have written the same file (4.1 of docs/metasim-needs.md). One writer here
// serves the viewer, metasim, Python and Rust alike. A PNG stays the host's,
// from its own painter, which already paints the pixels.
//
// The file is the scene element for element, painted in the order a host
// paints it: the ground, the marks under the lines, every map's image, every
// area, every line -- its bars, its stroke, a scatter's image, its markers --
// and the marks over the lines, what is clipped to the pane clipped to it.
// Every colour, width and place is the scene's, so the file is the picture on
// the screen. Dashes are already cut into runs and segments, and a marker is
// the geometry Markers.hpp writes down, so nothing here is drawn by a rule of
// its own.
//
// Two things a file cannot take from a host: its fonts and its measure. The
// text was laid out by what the host measured, and the reader of the file sets
// it in fonts of its own. So each text is anchored as the scene aligns it -- a
// number right-aligned to its tick is anchored at its end -- and a name that
// measures wider in the reader's font runs a little further past its anchor
// rather than moving off it. A line of type's baseline is placed from its top
// as the host's would be, by SvgOptions::ascent and lineHeight.
//
// A dense scatter and a map are images of the pane, and go into the file as a
// PNG in a data URI, which every SVG reader decodes; the PNG is plotcore's own
// (cpp/src/Png.*), because plotcore has no dependencies.

#include "plotcore/Figure.hpp"

#include <array>
#include <string>

namespace plotcore {

/// How many faces there are: TextRole's values, in order.
inline constexpr int kTextRoles = 6;

/// What a file sets its text in.
struct SvgOptions
{
    /// The size of each face in pane pixels, by TextRole: FigureStyle's own
    /// defaults until `of` says otherwise.
    std::array<double, kTextRoles> pixels{10.0, 8.0, 14.0, 13.0, 12.0, 10.0};
    /// The family every face is set in, as CSS names one: "sans-serif", or
    /// "'DejaVu Sans', sans-serif".
    std::string family = "sans-serif";
    /// How far a line of type's baseline lies below its top, and how tall a
    /// line of type is, in ems: what a text aligned to its top, middle or
    /// bottom is placed by. The line is FigureStyle::approximateMeasure's;
    /// the ascent is a common sans-serif's.
    double ascent = 0.93;
    double lineHeight = 1.2;

    /// The sizes `style` sets each face at.
    [[nodiscard]] static SvgOptions of(const FigureStyle& style);
};

/// `scene` as an SVG document, UTF-8, `scene.width` by `scene.height` pixels.
///
/// It draws the forms the scene carries: its runs, bars, areas, images and
/// markers, so a scene asked for without runs has no strokes. A scene that
/// left its lines out (Scene::linesLeftOut) is written without them.
[[nodiscard]] std::string svgOf(const Scene& scene, const SvgOptions& options = {});

} // namespace plotcore
