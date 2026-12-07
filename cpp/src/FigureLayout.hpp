// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-FileCopyrightText: 2026 Andreas Martin
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

// The figure's own working, which Figure.hpp names and does not lay out: what
// Figure.cpp and FigureKinds.cpp both draw from, and nothing a host sees.

#include "plotcore/Figure.hpp"

#include <string>
#include <vector>

namespace plotcore {

// --- one line's own y ---------------------------------------------------------

/// The window a line is drawn in, when it is not the common one: in the
/// values, and on which scale.
struct Figure::LineWindow
{
    bool own = false;
    /// Whether it is numbered beside the pane: a line asked onto an axis of
    /// its own, or stacked. A moved or scaled line is not -- see Figure.hpp.
    bool axis = false;
    double low = 0.0;
    double high = 1.0;
    bool logarithmic = false;
    bool fixed = false;
    /// The window the line's scale and shift are measured against, in the
    /// axis's positions: the common axis's whole, the line's own padded
    /// extent, or its band.
    double baseLow = 0.0;
    double baseHigh = 1.0;
};

/// Everything the frame is laid out from.
struct Figure::Layout
{
    PaneRect area;
    TickSet leftTicks;
    TickSet footTicks;
    TickSet xTicks;
    TickSet yTicks;
    bool common = true;
    double tickHeight = 0.0;
    double minorHeight = 0.0;
    double nameHeight = 0.0;
    double titleHeight = 0.0;
    double sideWidth = 0.0;
    double commonWidth = 0.0;
    double footHeight = 0.0;
    /// Whether the side left of the pane and the foot are numbered, and what
    /// each is named: by what is common, what is flipped, and which axes
    /// the frame draws.
    bool leftNumbered = false;
    bool footNumbered = false;
    std::string leftName;
    std::string footName;

    /// The colour axis, while its bar is drawn: what it runs between, its
    /// numbers, and how wide the column right of the pane is that holds it.
    bool colourBar = false;
    double colourLow = 0.0;
    double colourHigh = 1.0;
    TickSet colourTicks;
    double colourWidest = 0.0;

    struct Side
    {
        int line = -1;
        LineWindow window;
        Rgba colour;
        std::string label;
        TickSet ticks;
        double at = 0.0;
        double extent = 0.0;
        double widest = 0.0;
    };
    std::vector<Side> sides;
};

} // namespace plotcore
