// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

// References as marks: rules, slopes, boxes and text in the data's units,
// turned into the segments, boxes and text a host paints.
//
// Its own unit rather than more of Figure.cpp because nothing in it is about
// the figure: given where the pane is and what its axes span, a reference is
// drawn the same way whatever else is on it. Everything is worked out in the
// pane's *upright* square first -- u along x, v up y, each from 0 to 1 -- and
// placed on the pane last, so a flipped view is one mapping and not a second
// copy of every case.

#include "Tags.hpp"
#include "plotcore/Figure.hpp"

#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace plotcore {

/// One of the pane's two axes, as a reference reads it.
struct ReferenceAxis
{
    double low = 0.0;
    double high = 1.0;
    bool logarithmic = false;
    double base = 10.0;
};

/// What a reference is drawn on.
struct ReferenceFrame
{
    PaneRect area;
    ReferenceAxis x;
    ReferenceAxis y;
    bool flipped = false;
    /// What a reference with no colour of its own is drawn in.
    Rgba ink;
    double ruleWidth = 1.0;
    double dashLength = 6.0;
    double dashGap = 4.0;
    double dotGap = 3.0;
    /// How far a label stands off its rule or corner.
    double gap = 2.0;
    /// How wide a marker and a tag are that do not say.
    double markerSize = 9.0;
    double tagWidth = 200.0;
};

/// Append the marks of one reference to `under` or to `over`, as it asks, and
/// its label to `tags` where it is one.
void composeReference(int id, const Reference& reference, const ReferenceFrame& frame,
                      std::vector<Mark>& under, std::vector<Mark>& over, std::vector<Tag>& tags);

/// What of a reference is within `reach` of `at`, its tag left out, and how
/// far from it that is.
struct ReferenceNear
{
    ReferenceHit::Part part = ReferenceHit::Part::Mark;
    double distance = 0.0;
};
[[nodiscard]] std::optional<ReferenceNear>
referenceNear(const Reference& reference, const ReferenceFrame& frame, Point at, double reach);

/// The values a reference that is `inFit` asks a fit to take in: x's, then
/// y's. What a logarithmic axis has no place for is left to the caller.
void referenceExtent(const Reference& reference, std::vector<double>& xs, std::vector<double>& ys);

} // namespace plotcore
