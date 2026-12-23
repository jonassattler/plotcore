<!--
SPDX-FileCopyrightText: 2026 Jonas Sattler
SPDX-License-Identifier: BSD-3-Clause
-->

# One plot, three languages

`script.txt` drives a plot. Each binding runs it through its own interface
and writes a digest of every `scene` it asks for. The C test
(`test_capi`), the Python tests and the Rust tests must all write exactly
`expected.txt`. A digest that matches the C one is a binding that hands the
same calls to plotcore and reads the same picture back.

To regenerate `expected.txt` after a change to the plot, run
`test_capi --write`. Then read the diff, because every changed line is a
changed picture.

## The script

One command a line. `#` starts a comment, and blank lines are passed over.
Words are separated by single spaces. A trailing text argument (a name, a
title, a mode) is the rest of the line.

| Command | What it does |
|---|---|
| `size W H R` | `set_size(W, H, R)` |
| `line GEN ARGS... NAME` | add a line made by `GEN` (below), named `NAME` |
| `remove I` / `clear` | `remove_line(I)` / `clear()` |
| `reserve NAME` / `begin_reserved I N` | `reserve_line(NAME)` / `begin_reserved_line(I, N)` |
| `append I FROM TO GEN ARGS...` / `finish I` | append the values made by `GEN` from `FROM` up to `TO` to line `I` / `finish_line(I)` |
| `time GEN ARGS...` / `time none` | the shared time base, or none |
| `line_time I GEN ARGS...` | line `I`'s own time base |
| `line_time_read I GEN ARGS...` | the same, handed over through a reader that copies out of the generated values |
| `budget BYTES` | `set_budget_bytes(BYTES)` |
| `set_bool K V`, `set_number K V`, `set_text K TEXT` | the named setting |
| `set_colour K R G B A` | the named colour |
| `style K V` | the named measurement of the style |
| `line_bool I K V`, `line_number I K V`, `line_text I K TEXT` | line `I`'s setting |
| `line_colour I R G B A` | line `I`'s own colour |
| `line_index I START STEP` | line `I`'s own index axis |
| `line_dashed I COUNT FROM TO` | line `I` dashed from element `FROM` up to `TO`, of `COUNT` flags; a `COUNT` of 0 draws it whole |
| `rule AXIS V LABEL`, `slope X Y S LABEL`, `box X0 X1 Y0 Y1 LABEL`, `text X Y TEXT` | a reference, numbered from 0 in the order added; `AXIS` is 0 for x, 1 for y, and a box's corner may be `-inf` or `inf` |
| `point X Y LABEL` | a reference that is a marker, numbered with them |
| `reference_bool I K V`, `reference_number I K V`, `reference_text I K TEXT`, `reference_colour I K R G B A` | reference `I`'s setting |
| `remove_reference I` / `clear_references` | the same names |
| `ticks AXIS V:LABEL...` | number `AXIS` (0 x, 1 y) with these labels at these values; with none, its own numbers again |
| `wheel X Y DELTA MODS` | `wheel(X, Y, DELTA, MODS)` |
| `press X Y BUTTON MODS`, `move X Y MODS`, `release X Y BUTTON MODS` | the pointer |
| `double X Y BUTTON`, `hover X Y`, `leave`, `reset` | the same names |
| `view X0 X1 Y0 Y1` | `set_view` |
| `press_line I S MODS` | press the left button on sample `S` of line `I`'s first run, as the last scene drew it |
| `move_by DX DY MODS` | move by that much from where the pointer is |
| `release_here BUTTON MODS` | release where the pointer is |
| `wheel_line I S DELTA MODS` | the wheel over sample `S` of line `I` |
| `click_line I S MODS` | press and release the left button on sample `S` of line `I` |
| `points cloud N SEED NAME` | add a scatter of `N` points made by `cloud` (below), named `NAME` |
| `path cloud N SEED NAME` | add a path through `N` points made by `cloud`, in the order made, named `NAME` |
| `bins FROM STEP GEN ARGS... NAME` | add a histogram of the counts made by `GEN`, the `k`th edge `FROM + STEP * k`, named `NAME` |
| `band SPREAD GEN ARGS... NAME` | add a band from the values made by `GEN` to each plus `SPREAD`, named `NAME` |
| `envelope MEAN N I... NAME` | add an envelope of the `N` lines `I...`, with its mean when `MEAN` is 1, named `NAME` |
| `grid X0 DX NX Y0 DY NY NAME` | add a map of `NX` by `NY` nodes, the `i`th along x at `X0 + DX * i` and the `j`th along y at `Y0 + DY * j`, the value at node `(i, j)` NaN where `i * j % 19` is 5 and `(7 * i + 13 * j) % 17` elsewhere, named `NAME` |
| `grid_set LINE X0 DX NX Y0 DY NY` | replace the map `LINE` in place by such a map |
| `grid_mask LINE COUNT STEP R G B A HATCH` | mark every `STEP`th of the `COUNT` values of the map `LINE`, from the first, veiled in the colour, or hatched in it where `HATCH` is not 0 |
| `point_values I GEN ARGS...` | scatter `I`'s values, one a point, made by `GEN` |
| `point_colours I SEED` | scatter `I`'s own colours: the walk's stream a byte at a time for red, green and blue, and 255 for alpha |
| `point_labels I PREFIX` / `point_labels I` | scatter `I`'s labels, `PREFIX` and the element for each point; with no prefix, none |
| `select I E...` / `clear_selection` | `set_selection(I, [E...])` / `clear_selection()` |
| `click_point I K MODS` | press and release the left button on marker `K` of scatter `I`, as the last scene drew it |
| `points_in X0 Y0 X1 Y1` | `points_in`, written as `points_in COUNT SUM`, where `SUM` adds `line * 1000003 + element * (i % 7 + 1)` over the `i`th pair |
| `pick X Y` | `point_at(X, Y, 12)`, written as `pick FOUND LINE ELEMENT X Y` |
| `state` | write the state down, and keep it |
| `view_state` | write the state down without the lines' settings, and keep it |
| `x_view X0 X1` | `set_x_view`: a window of x, y fitted to what lies in it |
| `zoom` | write down the zoom of each axis |
| `data_at PX PY LINE` / `pixel_at X Y LINE` | write down the value under a pixel, or the pixel of a value, through line `LINE`'s window (`-1` for the common axes) |
| `takes_wheel MODS` | write down whether the figure takes a wheel with these keys |
| `restore` | restore the state that was kept |
| `svg` | write a scene in a file's forms (runs, bars, images and areas) as SVG, and write down `svg` and how many of each element it has: `<polyline`, `<path`, `<circle`, `<rect`, `<line `, `<text`, `<image`, `<polygon` and `<linearGradient`, in that order |
| `scene` | digest a scene |

`MODS` is `none` or names joined by `|`: `shift`, `control` and `alt`.
`BUTTON` is `left`, `middle` or `right`.

The generators build their values in exact arithmetic, or in arithmetic
every language does identically. None of them calls a transcendental
function, because libm is allowed to differ by an ulp between platforms:

| Generator | Element `i` |
|---|---|
| `ramp N FROM STEP` | `FROM + i * STEP` |
| `quadratic N SCALE` | `SCALE * (i + 1) * (i + 1)` |
| `square N PERIOD LOW HIGH` | `LOW` in the first half of each period, `HIGH` in the second |
| `holes N EVERY` | `i`, but NaN wherever `i % EVERY < 3` |
| `burst N FROM TO` | `i * 0.0001`, but from `FROM` up to `TO`, -100 where `i` is even and 100 where it is odd |
| `walk N SEED` | a random walk: `state = state * 1103515245 + 12345` modulo 2³², then `at += ((state >> 16) & 0x7fff) / 32767 - 0.5`, plus 500 on every element where `i % 997 == 996` |
| `cloud N SEED` | `2N` values, the `N` x of a scatter and then its `N` y: each the mean of two draws `((state >> 16) & 0x7fff) / 32767` of the walk's stream, taken in turn |

A scatter's scenes keep to linear axes. Its tree places a point by its
position, and on a logarithmic axis a position an ulp apart on another
platform could stand in another cell -- a different point drawn, which no
tolerance on a sum would pass over.

## The digest

A `scene` writes the lines below. The line that opens it is `scene N`, where
`N` counts from zero. Numbers are written in whatever round-trip form the
language writes. A digest is compared token by token: numbers within a
relative 1e-9, everything after a `|` character for character.

    scene N
    size W H
    area X Y W H
    view X0 X1 Y0 Y1
    ground R G B A
    chrome INK_RGBA AXIS_RULE_RGBA CURSOR_INK_RGBA
    message |TEXT
    line INDEX R G B A WIDTH RUNS POINTS TRIANGLE_POINTS MARKERS SUM_X SUM_Y
    window Y_LOW Y_HIGH Y_LOG OWN NUMBERED SUM_VALUE_X SUM_VALUE_Y
    marker SHAPE FILLED RADIUS EDGE
    bars COUNT SUM_X SUM_Y SUM_VALUE_X SUM_VALUE_Y
    area FILL_RGBA TRIANGLE_POINTS RINGS RING_POINTS SUM_X SUM_Y SUM_RING_X SUM_RING_Y SUM_VALUE_X SUM_VALUE_Y
    points COUNT RADIUS SUM_X SUM_Y SUM_ELEMENTS SUM_R SUM_G SUM_B SUM_A SUM_VALUE_X SUM_VALUE_Y
    image W H X Y WIDTH HEIGHT COVERED
    tiles SUM_R SUM_G SUM_B SUM_A
    WHERE segments LAYER COUNT SUM_X SUM_Y SUM_WIDTH
    WHERE box LAYER CLIPPED DASHED X0 Y0 X1 Y1 FILL_RGBA STROKE_RGBA WIDTH RADIUS
    WHERE circle LAYER CLIPPED X Y RADIUS FILL_RGBA STROKE_RGBA WIDTH
    WHERE marker LAYER CLIPPED SHAPE X Y RADIUS FILL_RGBA STROKE_RGBA WIDTH
    WHERE text LAYER ROLE ACROSS DOWN TURN X Y R G B A |TEXT
    legend LINE R G B A X0 Y0 X1 Y1 TEXT_X TEXT_Y |NAME
    legend_marker SHAPE FILLED
    legend_rect X Y W H
    reading VALID LINE X Y PX PY |X_TEXT|Y_TEXT
    reading_element ELEMENT |VALUE_TEXT
    colour_axis LOW HIGH LOG X Y W H
    band PRESENT X Y W H
    selection LINE COUNT SUM_ELEMENTS

A `state` command writes `state |JSON`, and `view_state` writes
`view_state |JSON`. `zoom` writes `zoom X Y`, `data_at` and `pixel_at` write
their name, `FOUND A B`, and `takes_wheel` writes `takes_wheel TAKEN`.

`WHERE` is `under`, for the marks painted under the lines, and then `over`,
for those painted over them. The segments of each layer that has any are one
line -- 0 the grid, 1 the frame, 2 the overlay -- and every other mark is a
line of its own, in the order it is painted.

`SUM_X` and `SUM_Y` add up every run point's coordinates (or both ends of every
segment) in order, and `SUM_VALUE_X` and `SUM_VALUE_Y` the same points in the
data's own units. A `bars` line follows a line's `window` only when any of the
line is drawn as bars, and adds up both corners of each. A legend appears only
when it has entries, and its rect only then. A `marker` line follows a line's
`window`, and a `legend_marker` line its `legend` line, only where its marker is
not a filled circle -- every marker was before there were shapes -- `SHAPE`
counted as `plotcore_marker_shape` counts them. An `area` line follows it only
for a line with an area, a histogram's or a band's: its fill, and the sums of its
triangles' points, its rings' points, and the rings' points in the data's own
units.

A `points` line follows a scatter's `window`, and adds up its markers'
centres, elements, colours (zero where they are all the line's) and places in
the data's own units. An `image` line follows it when the scatter is drawn as
an image: its size in device pixels, where it is painted, and how many of its
pixels are at least half covered -- a count and not a sum of bytes, which one
compiler's rounding could move by one. A map's `window` is followed by an
`image` line too, and that by a `tiles` line: the sums of its premultiplied
bytes. Those are a sum, because a map's pixel is one tile's colour, rounded
once from the ramp's arithmetic, which `points` already writes to the last
digit for a scatter coloured by value; nothing in it is coverage. A box with a ramp in it -- the colour
bar's -- writes its `FILL_TO_RGBA` after its radius.

`reading_element` follows a reading that names its element or has a value;
`colour_axis` appears while the colour bar is drawn; and a `selection` line is
written for every line with something selected, after the band.
