<!--
SPDX-FileCopyrightText: 2026 Jonas Sattler
SPDX-License-Identifier: BSD-3-Clause
-->

# What metasim's viewer and DoE designer need from plotcore

Two applications draw with plotcore besides H5Scope: **metasim-gui**, the
read-only viewer of metasim files (`crates/metasim-gui` in the metasim
repository, designed in its `docs/GUI.md`), and **metasim-doe**, the DoE
designer (its own repository, designed in its `docs/DESIGN.md`). Both draw
through **metasim-egui** (`crates/metasim-egui`), the widgets they share. This
document lists what plotcore would need for them to draw every plot with it,
and to stop working around it where they already do. It was written on
2026-12-07 from both applications' code and design documents. Each need names
where the applications ask for it or work around it. Section 6 adds what
metasim-predict needs besides.

"GUI §n" is metasim's `docs/GUI.md`, "DoE §n" is metasim-doe's
`docs/DESIGN.md`, and paths under `crates/` are in the metasim repository.

## In plotcore 0.4.0

Every item below is answered in 0.4.0, in C++, C, Python and Rust, and walked
by each demo's `--self-test`. Every answer is off until a host asks for it, so
H5Scope's picture is unchanged. The rest of this document is the record of
what was asked, as it was written; this table is where each item went. Names
are the Rust ones: a setting is set by name (`set_bool`, `set_line_text`,
`set_style`, …), and a saved view writes it under the same name.

| # | In 0.4.0 |
|---|---|
| 0 | metasim's change: move the pin to the `v0.4.0` tag once it is cut. |
| 1.1 | Line settings `marker` (`circle`, `square`, `diamond`, `cross`, `plus`), `markerFilled`, `markerSize`. The legend swatch is the marker; the image of a dense scatter paints the same shapes. |
| 1.2 | `points_in`; `doubleClick` = `empty` (a double click on a point is the host's); `bandButton` = `left`; `pointClicks` = false. |
| 1.3 | `selectionStyle` = `mark` (a square round each selected point, nothing dimmed); `focusLine` and `focusElement` (a ring over everything); line setting `emphasised`. |
| 1.4 | Line setting `pickable` = false. |
| 1.5 | `add_rule`, `add_box`, `add_text` and `set_reference_*` (`dash`, `width`, `label`, `inFit`, `over`), `remove_reference`, `clear_references`: drawn across the pane at any zoom and on a log axis, dashes cut by plotcore, no legend row, not in a saved view. |
| 1.6 | `fitXLow`, `fitXHigh`, `fitYLow`, `fitYHigh` (NaN for none); a reference with `inFit`. |
| 1.7 | `set_point_labels`; `pointLabels` = false turns them off. |
| 2.1 | `frame` = `bare`; `xAxis`, `yAxis`; `viewGestures` = false. `plotcore-bench-scatter --grid` draws the pairs grid's 36 figures. |
| 2.2 | `add_bins(edges, counts, name)`. |
| 3.1 | Styles `legendWidth`, `legendHeight`, `legendRows`, `legendReach`, and `legendUnits`, which ports `fit_name`. |
| 3.2 | Line setting `markers` (`on`, `off`, or empty to follow the figure). |
| 3.3 | Line settings `colourByValue` and `colourValue`; `colourMissing`; `ramp_colour`. |
| 3.4 | `set_line_index_axis(line, start, step)`, which holds nothing. |
| 3.5 | A time base is held as even, nudged and explicit stretches without asking, and gives every element back to the bit. `set_line_time_reader` reads one through a reader, holds it at the stride the budget affords, and reads the run drawn again when a view is narrow. |
| 3.6 | `reserve_line`, `begin_reserved_line`; `drawArriving` draws a line as it is appended. |
| 3.7 | `state_without_lines`, `zoom`, `set_x_view`. |
| 4.1 | `svg`: a scene as an SVG document, its images as PNG. |
| 4.2 | `add_envelope(lines, name, mean)`, `envelope_of`: the fold of the lines' folds, exact at any zoom and across x axes, drawn and read as a band; with `mean`, a stroke through the mean of each line's mean in each column, while every line is held whole. |
| 5 | macOS 13.3 and newer, built and tested by CI; a double is read through `cpp/src/Numbers.*` where the C++ library has no `from_chars` for it. |
| 6.1 | `add_band(low, high, name)`, on any line's x. Stacked areas are bands of running sums. |
| 6.2 | Line settings `width` and `dash` (`solid`, `dashed`, `dotted`); styles `dashLength`, `dashGap`, `dotGap`; `set_line_dashed` for stretches. |
| 6.3 | Line settings `legend` = false and `legendGroup`. |
| 6.4 | `add_grid`, `set_grid` (new values, same view), `set_grid_mask` (a veil or hatching). |
| 6.5 | `add_path`, drawn in the order given. |
| 6.6 | `add_slope`, on linear and logarithmic axes. |
| 6.7 | `set_ticks`; with `xAxis` or `yAxis` off, and `add_text`, parallel coordinates. |
| 6.8 | `data_at`, `pixel_at`; `wheelZoom` = `control` or `never`, and `takes_wheel`. |
| 6.9 | `generation`, `lines_generation`; a scene leaves out lines a host still holds (`SceneRequest::linesHeld`), and plotcore-egui paints the last frame again while nothing has changed. |
| 6.10 | `PlotView::with_label`. |

## Where they stand

Both pin plotcore at `732b81c` ("Keep what a line spans…"), a commit of
`main` from before bars and scatters. The pin was chosen as a BSD-3-Clause
commit until there was a release after v0.2.1 (GUI §2.1). **v0.3.0 is that
release.** Moving the pin to it is the first step, and it already meets several
of the needs below.

| Plot | Drawn with | Where |
|---|---|---|
| Per run: one figure per x axis, own axes, stacked | plotcore | `metasim-gui/src/views/per_run.rs` |
| Per quantity: an overlay of one line per run, streamed in | plotcore | `views/per_quantity.rs`, `widgets/streamed.rs` |
| A scalar against the row | plotcore | `views/per_quantity.rs` |
| A parameter's value at each DoE point, and its distribution | plotcore | `metasim-egui/src/parameter.rs` |
| The DoE scatter, a scalar against a parameter, the designer's preview | **egui_plot** | `metasim-egui/src/widgets/scatter.rs` |
| The pairs grid: small scatters, and histograms on the diagonal | **egui_plot** | `metasim-egui/src/design.rs` |
| The legend over every plotcore figure | **egui, by hand** | `metasim-egui/src/widgets/figures.rs` (`paint_legend`, `fit_name`) |
| The colour bar beside a plot coloured by a parameter | **egui, by hand** | `widgets/scatter.rs` (`colour_bar`, `ramp`) |

GUI §2.3 says of the scatter widget: "If plotcore gains a mode for points, that
widget can move over; nothing else depends on which library draws it." 0.3.0
has that mode. It already gives the applications:

- **Points** as a line of another kind (`add_points`). The designer's
  factorial of 10 000 points is no load for it. The applications' egui_plot
  scatter draws every point each frame and finds the point under the pointer
  by trying each one.
- **Colour by a value**, through the colour axis and its bar (`colourMap`,
  `colourLog`, `colourLow`/`colourHigh`, `colourLabel`, `colourBar`), or a
  colour per point (`set_point_colours`).
- **Logarithmic axes.** egui_plot has none, so the scatter plots the logarithm
  and writes the ticks as values (GUI §7).
- **Picking and selection**: `point_at`, `selection`, `set_selection`,
  `selection_version`, and `PlotView::selection_changed`.

What 0.3.0 does not have is below, most needed first.

## 1. To move the scatter off egui_plot

Each of these is something `widgets/scatter.rs` does that plotcore's scatter
cannot do yet. Until all of them exist, the applications keep egui_plot and
its second plotting stack.

### 1.1 Marker shapes, filled or hollow

A point's **shape is its status**, so that the status never depends on colour
alone (GUI §4.4): success is a filled circle, failed a cross, not_checked a
diamond, pending a hollow circle, and a status not read yet a hollow square
(`scatter::marker`). The nominal value is a `+`, and the designer's preview is
small hollow circles (DoE §8). plotcore's scatter draws only filled discs.

- **Proposed:** line settings `marker` (`circle`, `square`, `diamond`,
  `cross`, `plus`), `markerFilled`, and `markerSize`. A host that colours by
  status puts each status in a scatter of its own, which also gives each status
  its legend row.
- **The image path** has to stamp the same shapes. A dense scatter must not
  turn crosses into discs at the moment it crosses `kMaxMarkers`.
- **The legend swatch** is the marker. When a scatter's points are coloured by
  value, the swatch shows its shape in the ink colour, and the colour bar says
  what the colours mean. The status legend then still reads when points are
  coloured by a parameter.
- **Shapes per point** (`set_point_shapes`) are worth having only if one
  scatter per shape proves too costly. Start with one shape per scatter.

### 1.2 Gestures the host decides

The applications give points other gestures than plotcore does:

| | metasim (GUI §4.3) | plotcore 0.3.0 |
|---|---|---|
| click | focus the run | select the point |
| Ctrl+click | add to the selection or take out | — |
| Shift+click | select a range (tables) | add or take out |
| a box | Shift + **left** drag | Shift + right drag |
| double click | open the run | fit the view |

`pointGestures = false` hands clicks to the host, which then has `point_at`.
It cannot get a box's points, which plotcore already works out for its own
band.

- **Proposed:** `points_in(x0, y0, x1, y1)`, which returns (line, element)
  pairs for a box in pane pixels, walked on the point tree.
- **A double click on a point** should not fit the view when the host has the
  point gestures. It means "open this" there. That needs either the figure
  telling the host it took the double click, or a setting that leaves a double
  click on a point to the host.
- **A band started with Shift and the left button**, as a setting. It is the
  applications' habit and egui_plot's.

### 1.3 How the focus and the selection look

The scatter marks **the focus with a ring** and **the selection with a
square**, and leaves every other point as it was. plotcore shows a selection by
dimming the points that are not selected. That reads well for one scatter, but
here the selection is a set of runs that every view shares. It changes in
tables too, and dimming the whole cloud each time is too loud.

- **Proposed:** `selectionStyle`, which is `dim` (today) or `ring`.
- **Proposed:** a focus, `focusLine` and `focusElement`, drawn as a larger
  ring over everything, which neither dims nor selects anything.
- **The same for lines.** The value-per-point figure marks the focus with a
  vertical line, because "highlighting a line would dim the values"
  (`parameter.rs`, GUI §6). A line can be emphasised (drawn on top, at
  `accentWidth`) without the others losing strength.

### 1.4 Lines that take no clicks

The designer's **preview** is drawn over the points and "takes no clicks"
(`Scatter::preview`). It is not selectable or picked, and it is not part of
what a box selects.

- **Proposed:** a line setting `pickable = false`. Such a line is left out of
  `point_at`, `line_at`, `points_in`, the selection and the crosshair's
  reading, and is drawn after the lines that are pickable.

### 1.5 Reference geometry in data coordinates

Bounds and nominal values are drawn on almost every plot:

- in the scatter, a **dashed box**, dashed lines where an axis has only some
  bounds, a `+` at the nominal point, or a dotted line where only one axis has
  a nominal;
- in the value-per-point figure, **lines** for lower, nominal and upper;
- in the scatter of a scalar against a parameter, dashed lines.

Today the plotcore figures make each of them a **line of two samples** from the
first point to the last (`figures::reference`), and the focus a two-sample
vertical line from the lowest value to the highest. That has five costs:

- they end where the data ends, so a pan shows their ends;
- they are listed in the legend;
- `line_at` picks them, and the crosshair reads them;
- they take `markers` along with the data (see 3.2);
- the host has to know the data's extent to draw a vertical line across the
  pane.

**Proposed:** `add_rule(axis, value)` and `add_box(x0, x1, y0, y1)`. Both are
marks rather than lines, so they have no legend row, no picking and no
reading. They take a colour, a dash pattern (`solid`, `dashed`, `dotted`) and
an optional label at the pane's edge ("upper", "nominal", "lower", as the
mockup of GUI §6 has them). A rule runs across the whole pane at any zoom, on a
log axis as on a linear one. Lines need dash patterns for this too
(`dash` per line), which plotcore has only on a box mark's edge (`Mark::dashed`).

### 1.6 What a fit includes

"The axes span the bounds, or the values without bounds" (GUI §7). egui_plot
does it with `include_x` and `include_y`. plotcore fits a view to its data and
nothing else. A rule or a box from 1.5 that is marked `inFit`, or a figure
setting `fitInclude` with an x and a y range, would make the fit take it in.
That covers the first view, a double click and `reset_view` alike.

### 1.7 Labels at points

"Points can be labelled with their ids" (GUI §7). Each label is text beside its
point, moving with it. A scatter's labels would be text marks placed by
plotcore, which already places text for the axes.

- **Proposed:** `set_point_labels(line, labels)`.
- **When there are many**, labels that overlap one drawn before them are left
  out, and the point drawn on top wins, as it does for the point itself.

## 2. The pairs grid

For three to six parameters the DoE view shows a grid of small scatters with a
histogram of each parameter on the diagonal (GUI §7, DoE §8). That is up to 30
scatters and 6 histograms on screen at once (`design::pairs`).

### 2.1 A bare figure

A cell has **no axes, no title, no legend, and no pan or zoom**. egui_plot
does this with `show_axes(false)` and `allow_zoom`, `allow_drag`,
`allow_scroll`, `allow_boxed_zoom` and `allow_double_click_reset` all false. A
click on a cell is the host's: it makes that pair the scatter. plotcore has
`lineGestures` and `pointGestures`, and nothing that turns off moving the view,
and no frame without axes.

- **Proposed:** `frame`, which is `full` (today) or `bare` (the pane, its
  ground and its border, and nothing outside it).
- **Proposed:** `viewGestures`, which turns off the pan, the zoom, the band and
  the fit by double click.
- **What it costs:** 36 such figures a frame should cost about their points.
  `plotcore-bench-scatter` could measure a grid of them.

### 2.2 Histograms

The pairs grid's diagonal uses egui_plot's `BarChart`. The parameter view's
distribution draws a histogram as **a step outline**: a line whose time base
repeats every bin edge, which plotcore accepts since the time base never
decreases (GUI §6, `histogram::outline`). That works, but it is drawn as a
stroke and not filled, and its crosshair reads the edges of a step and not a
bin.

- **Proposed:** a line kind `Bins`, `add_bins(edges, counts, name)`, drawn as
  filled bars from zero with an outline, and read as "from–to: count".
- **On a logarithmic x axis** the bars span their edges as the axis places
  them. The applications bin in the logarithm for a parameter over decades.
- Unlike `drawing = bars`, which draws a line one device column at a time, this
  is data shaped as bars.

## 3. Lines: what the views on plotcore work around

### 3.1 A legend that uses the room it has

The viewer **paints its own legend** over every figure. It turns plotcore's off
while the figure is laid out and back on after (`figures::show`), because
plotcore's legend stops at half the plot area and twelve rows, and "cuts a
name in the middle, units and all" (GUI §2.3). The viewer's legend:

- takes up to three quarters of the figure across, reaching left over the y
  axes of lines that have their own when the area is narrow;
- takes up to 85 % of the area down, with as many rows as fit and "+N more";
- cuts a name too long in the middle of its label, and keeps `[units]` whole
  unless they alone take half the room.

These are the viewer's names: `run_0001 [m]` against `run_0002 [m]`, two
hundred of them in an overlay. H5Scope's legend is the design, so these would
be settings whose defaults are today's picture:

- **Proposed:** styles `legendWidth` and `legendHeight` (fractions), and
  `legendRows = 0` for as many rows as fit.
- **Proposed:** the cut keeps a trailing `[…]` whole. That needs no setting, if
  H5Scope's names agree.

### 3.2 Markers per line

`markers` is figure-wide. The value-per-point figure and the scalar against
the row want markers on the values. The bounds, the nominal and the focus then
get a marker at each end: "plotcore's markers are on for every line or none, so
they have one at each end" (GUI §6). Reference geometry (1.5) removes most of
the cases. A line setting `markers` that overrides the figure's removes the
rest.

### 3.3 Lines coloured by a value

An overlay coloured by a parameter colours each run's line on a ramp across the
parameter's bounds, in its logarithm over decades (GUI §8.2, `design::paints`).
The viewer works that out itself:

- `scatter::ramp` is a five-stop copy of viridis, quantised to 24 steps;
- the colour bar beside the overlay is painted with egui (`scatter::colour_bar`);
- a run with no value is grey.

plotcore's colour axis does all of this, but only for a scatter's points.

- **Proposed:** a line setting `colourValue`, which puts a line on the colour
  axis as a point is: the same map, log, window, label and bar.
- **Proposed:** `colourMissing`, the colour of a line or point whose value is
  NaN.
- **Proposed:** a function `ramp_colour(name, t)`, so that the applications'
  other widgets (table cells, the range bar) colour as the plot does. Today
  `scatter::categories` reaches into `palette()` for the line cycle, and the
  ramp has nothing like it.

### 3.4 An index axis per line

In an overlay, the first run's axis becomes the figure's index axis if it is
evenly spaced. A run with the same axis draws against it. **Any other run gets
a time base of its own**, even when its axis is evenly spaced too, with another
step or start (`per_quantity.rs`, `same_axis`). A time base is held whole, at
eight bytes a sample, and GUI §12.2 calls that "the main memory risk of the
design". The runs of a study may differ in length by design.

- **Proposed:** `set_line_index_axis(line, start, step)`, which costs nothing,
  as the figure's does.

### 3.5 A time base held for less

This is the general form of 3.4. A time base that is not evenly spaced is held
whole: 2 GB for the 250 million samples of metasim's large test (GUI §12.2). An
axis that is even in pieces, as a solver's adaptive step often is, could be
held as runs of (start, step, count). A time base could also be read as a line
is, through a reader, below what is held. This is the larger change, and 3.4
first covers the common case.

### 3.6 Lines in their order before their length is known

`begin_line` needs the line's length. The viewer learns it only from the first
block the worker reads, and wants the lines in the order the runs are, for the
legend. `Lines::feed` therefore holds back the blocks of a line that cannot
begin yet, until every line added before it has begun (`streamed.rs`). It also
keeps its own map from the order a line was added to plotcore's line number.

- **Proposed:** a line reserved before its data, `reserve_line(name)`, which
  holds its place, its number and its settings (colour, time, `ownAxis`). Its
  length comes with its first block.
- **Proposed:** a line drawn as it arrives. "plotcore draws a line once it has
  all of it, and the view says how many of its lines are in meanwhile" (GUI
  §12.2). Drawing what has been appended so far would show a 50-million-sample
  series filling in, rather than a count.

### 3.7 The view, asked for directly

The viewer reaches into the view's JSON three times:

- **To remember a view per quantity**, it takes `state()` and drops its
  `lines` (`remember::plot_state`), since the lines are the data's to make.
- **To know whether the user zoomed in along x**, it parses `view.zoomX` out of
  `state()` (`figures::zoomed_in_x`).
- **To keep a zoomed x range when the focus moves to another run**, with the y
  range fitted to the new data, it lays the new figure out at the old one's
  size, asks for a scene it throws away to learn the fitted y range, and only
  then sets the view (`Figures::settle_x`).

Each of these is a function plotcore could have:

- **Proposed:** `state` with a flag that leaves out the lines.
- **Proposed:** `zoomed() -> (bool, bool)`, or the zoom of each axis.
- **Proposed:** `set_x_view(x0, x1)`, which fits y to what lies in that x
  range, as a fit does.

## 4. Later

The applications have put these off, and plotcore is where each would go.

### 4.1 A picture to a file

"Export: … plots as pictures (plotcore's `scene_for` draws one) later" (GUI
§14). A scene asked for as a picture (`SceneRequest::picture`, `paper`,
`transparent`) has everything a file needs, but every host would write its own
writer. An SVG writer in the core, over the C interface, would serve the
viewer, the designer, H5Scope and the Python package alike. A PNG is the
host's, from its own painter.

### 4.2 An envelope across lines

"Statistics of a series across runs: Later. An envelope or a mean needs the
runs on a common axis, and so resampling" (GUI §14). plotcore already folds
every line into one `ColumnGrid` fixed in x. **The envelope of a set of lines
is the fold of their folds** — the smallest and largest of each column across
the lines — and is exact at any zoom without resampling anything. A mean per
column would be the mean of what each line has in that column. That is a
picture of the mean, not the mean of resampled series, and should be offered as
such.

- **Proposed:** an aggregate line over a set of lines, drawn as a filled band
  from the smallest to the largest, optionally with its mean.

## 5. Platform: macOS

Neither application is released for macOS, "until plotcore builds with Apple's
libc++, which has no `std::from_chars` for `double` (plotcore's `Json.cpp`)"
(GUI §14; DoE §14.6 says the same). There are two such calls:

- `cpp/src/Json.cpp:281`, reading a number of a saved view;
- `cpp/src/Ticks.cpp:32`, `numberOf`.

The fix is a parser of plotcore's own for the JSON and tick grammar, or
`strtod` under the C locale where the standard library has no `from_chars`.
That keeps the rule of no dependencies, and would open macOS to both
applications, and to plotcore's own demos. It is the cheapest item here.
Whether the current Xcode's libc++ has caught up should be checked first.

## 6. metasim-predict

A third application draws with plotcore: **metasim-predict**
(`../metasim-predict`), reduced-order models, uncertainty, sensitivity and
optimization over metasim studies. "Predict §n" is its `docs/DESIGN.md`, and
paths under `mp-gui/` are in its `crates/mp-gui/src`. It is built on egui and
plotcore itself, not on metasim-egui, but copied metasim-egui's scatter, pairs
grid, histogram, figure cache and legend (Predict §15, 33). **Sections 1, 2,
3.1–3.3 and 3.7 are its needs too**, word for word. It pins v0.3.0 already, so
item 0 is done for it.

### Where it stands

Only one of its plots is plotcore's: the Data tab's overlay of runs, resampled
onto a common grid (`views/data.rs`). The rest are egui_plot's: the scatter
and the pairs grid of sections 1 and 2, and seventeen plots of its own, which
are not small data on the side but the program's results:

| Plot | What it asks of the plot | Where |
|---|---|---|
| A model's slice through the operating point | a band; dashed where it extrapolates; a rule at the point; runs fainter with distance; a click moves the point | `views/rom.rs` (`scalar_response`) |
| A model's map over two inputs | tiles on the ramp; a veil where it extrapolates; contour lines named on hover; a colour bar; a click moves the point | `rom.rs` (`map_response`) |
| A series model at the point | a band; the nearest run; dashed where it extrapolates | `rom.rs` (`series_response`) |
| Cross-validation: parity or residuals | a diagonal; hollow diamonds for the holdout; a click picks a run | `rom.rs` (`diagnostic`) |
| A scalar's density or distribution function | steps; P5, P50, P95 as dashed rules; the threshold | `views/uq.rs` (`scalar_plot`) |
| A series' bands, and its exceedance below | 5–95 % and 25–75 % filled; the folds' spread; the mean; a threshold | `uq.rs` (`series_plot`) |
| Levels: the membership function | each α's two intervals as thick bars; a dashed outline; filled and hollow diamonds | `uq.rs` (`membership`) |
| Levels: a series' nested bands | a filled band per α, darker inward; the ROM's envelope as lines | `uq.rs` (`nested_bands`) |
| Sobol' indices converging | thick and thin lines over log₂ N | `views/sa.rs` (`sobol`) |
| Indices over time | stacked areas | `sa.rs` (`stacked`) |
| Morris' μ* against σ | points labelled with their keys | `sa.rs` (`morris`) |
| Influence over α | solid lines from the models, dashed from the runs; filled and hollow markers | `sa.rs` (`influence`) |
| The Pareto front | crosses for the runs; the front; the selected point; a click picks | `views/opt.rs` (`front`) |
| Parallel coordinates of the front and of the design | an axis per name, no y axis, values at each axis' ends | `opt.rs` (`front`), `data.rs` (`parallel`) |
| The runs' envelope | their range, 5–95 % band, median, and the run in focus | `data.rs` (`envelope`) |

The indices' bars and the tornado are rows of tables painted with egui, and
stay so. Three things it can do with 0.3.0 as it is:

- The overlay hands every line the grid's values (`set_line_time`), though the
  grid is even: `set_index_axis(start, step)` holds nothing per line.
- The convergence plot takes `log2` itself: `xLog` with `xLogBase = 2` does it.
- Predict §3.4 says plotcore draws raw runs, streamed, with line readers. The
  code draws the resampled grid, so 3.4–3.6 do not bite it today. They will
  if it shows raw runs, as the design says.

What it needs beyond sections 1–3 is below, most needed first.

### 6.1 Bands between two curves

Six of its plots fill between two curves (egui_plot's `FilledArea`): a model's
band, the 5–95 % and 25–75 % bands, the folds' spread of the mean, the nested
bands of each α, the stacked indices, the runs' range and 5–95 %. plotcore
fills nothing between curves.

- **Proposed:** a line kind `Band`, `add_band(low, high, name)` on a time base
  as a line has, drawn under the lines in a colour with alpha, folded into
  columns as a line is (the least low and greatest high of each column), and
  read as "low–high". A sample where either is NaN breaks it: an index over
  time has none where the output does not vary.
- **Stacked areas** are bands from the running sums; nothing more is needed.
- **4.2 does not serve here.** The envelope that Predict §15, 31 draws in
  place of more than 50 runs is their 5–95 % band and median on the grid,
  which a fold of each line's columns cannot give; only the range is a fold.
  The application works the quantiles out; plotcore has to draw them.

### 6.2 Width and dash per line

Width says something: S1 thick and ST thin, the runs' interval thicker than
the model's, the point in focus wider than the rest of the parallel
coordinates. plotcore has one `lineWidth`, and `accentWidth` for one line.
Dash says more: **dashed is extrapolated** (Predict §12.9's vocabulary), and
dashed are the percentiles, a second source's quantiles and the influence from
the runs. Predict §12.9 records the loss: "plotcore has no dash style".

- **Proposed:** line settings `width` (0 for the style's) and `dash`
  (`solid`, `dashed`, `dotted`). 1.5 asks for `dash` on reference lines; here
  it is on the data.
- **A line dashed in stretches:** the slice is dashed where it extrapolates.
  Today it is cut into lines of one name. A mask of samples,
  `set_line_dashed(line, flags)`, would keep it one line, with one reading.

### 6.3 Not every line a legend row

egui_plot gives lines of one name one legend row, and none to a line without
a name. Predict leans on that: a model's pieces are all "model", the contour
lines of one level share it, the runs are five lines of fading colour, each α
draws its intervals as lines of their own, and the axes of the parallel
coordinates have no name. In plotcore each line is a row.

- **Proposed:** a line setting `legend = false`, and `legendGroup`: lines of
  one group share a row, its swatch the first's. Rules and boxes from 1.5 have
  no row already.

### 6.4 A map of values

The map is a model's value on 40² nodes, then 160², over two inputs, on the
colour ramp with a bar, veiled where the model extrapolates (`rom.rs`). It is
egui_plot's `Heatmap` with a mapping of its own, a second heatmap for the
veil, and a bar painted beside it. Predict §12.3 chose a veil over hatching
because "egui_plot's heatmap has one colour a tile".

- **Proposed:** a line kind `Grid`, `add_grid(xs, ys, values, name)`: nodes
  along each axis as given (so a log axis spaces them as the parameter's scale
  does), drawn as tiles through the colour axis (map, log, window, label,
  bar), NaN in `colourMissing` (3.3) or not drawn. Its reading is the value
  under the pointer, which egui_plot cannot give: the map's hover today names
  only the coordinates.
- **Proposed:** `set_grid_mask(line, mask, colour)`, a veil or a hatch over
  the tiles the mask marks.
- **The finer map replaces the coarser** in place: new values, the same view.
- A map is 25 600 tiles: the image path, not a mark per tile.

### 6.5 Paths that turn back

plotcore's lines have a time base that never decreases. A contour line goes
any way and may close on itself (`mp_numerics::contour`, marching squares).
The application works the lines out; plotcore has to draw and pick them.

- **Proposed:** a line kind `Path`, `add_path(x, y, name)`, drawn in the order
  given, picked by its segments, and read by its name: the map names a contour
  by its level on hover. 1.5's boxes are paths as marks.

### 6.6 A rule at a slope

The parity plot draws y = x across the pane, the residuals y = 0. The second
is 1.5's rule. The first, today two samples from the least value to the
greatest, has 1.5's five costs.

- **Proposed:** `add_rule` with a slope through a point, or a rule
  `diagonal`. On log axes on both sides y = x is still straight.

### 6.7 Axes the host names

Parallel coordinates put an axis per parameter or goal at x = 0, 1, 2 …, its
name beneath, no y axis and no grid, and the least and largest value at each
axis' ends (egui_plot's `x_axis_formatter`, `show_axes([true, false])`,
`show_grid(false)`, `Text`).

- **Proposed:** `set_x_ticks(values, labels)`, which numbers an axis with the
  host's words; `xAxis` and `yAxis` to leave one out, finer than 2.1's
  `frame = bare`.
- **Proposed:** `add_text(x, y, text, align)`, a text mark in data units. 1.7
  covers a scatter's labels; this is text that belongs to no point.
- A **figure mode** for parallel coordinates, each axis on its own scale with
  a brush, is the larger form. Only worth it if a brush is wanted.

### 6.8 Clicks in data units, and the wheel

- **A click moves the operating point** in the slice and the map: the host
  wants the click's x and y in data units (egui_plot's `pointer_coordinate`).
  With 0.3.0 it has `Scene::area` and the spans, and has to undo a log axis
  itself. **Proposed:** `data_at(px, py)` and `pixel_at(x, y)`, through the
  axes' mappings.
- **The wheel.** Every tab of Predict is a vertical scroll area, and every
  egui_plot in it is built with `allow_scroll(false)`, so that the wheel
  scrolls the page. plotcore-egui takes every wheel event over a figure as a
  zoom, so a page whose plots fill it cannot be scrolled with the pointer over
  them. **Proposed:** `wheelZoom`, `always`, `control` or `never`, and
  plotcore-egui leaving a wheel it does not zoom with to egui. 2.1's
  `viewGestures` is all or nothing.
- **Hover text** naming a run, a level or a parameter is the host's, from
  `readout = false` and `Scene::reading`'s line and element. That needs no
  change, as long as a band (6.1), a grid (6.4) and a path (6.5) are read too.

### 6.9 A scene not made again

plotcore-egui asks for a scene in every frame a figure is shown: 8.4 ms for
200 lines of 500 points at 0.3.0, past an 8 ms frame. That is why Predict
draws more than 50 runs as their envelope (Predict §15, 31), and why its
`CLAUDE.md` warns that a figure "costs its scene in every frame it is shown,
however it is cached". Each plot that moves off egui_plot adds its scene to
every frame: the uncertainty tab shows two or three at once, the pairs grid
36 (2.1).

- **Proposed:** a generation of the figure that changes with its data, view,
  settings, size and reading, and a plotcore-egui that paints its last shapes
  again while it has not changed. The crosshair and the reading painted as a
  layer of their own, so that a moving pointer does not lay the lines out
  again.

### 6.10 Smaller

- **An accessible name.** `PlotView::show`'s response has none, and Predict's
  tests find widgets by AccessKit role and name. plotcore-egui could take one.
- **Fixed ranges.** Indices and probabilities on 0–1, the membership on
  −0.05 to 1.05: 1.6 covers them.
- **Marker shapes.** Hollow diamonds for the holdout and for the model's guess
  beyond the runs, a filled one for an extreme found, crosses for the runs
  beside the front, filled and hollow circles for the models and the runs:
  1.1 covers them.

## Summary

As it was written; "In plotcore 0.4.0" above says where each row went.

| # | Need | Unblocks | Size |
|---|---|---|---|
| 0 | Move the applications' pin to v0.3.0 | scatters, colour axis, log axes for points | metasim's change |
| 1.1 | Marker shapes, filled or hollow | status shown without colour; the scatter | medium |
| 1.2 | `points_in`, host double click, left-button band | the applications' gestures | small |
| 1.3 | Selection as rings; a focus that does not dim | shared selection and focus | small |
| 1.4 | `pickable = false` | the designer's preview | small |
| 1.5 | Rules and boxes in data units; dashed lines | bounds, nominal, focus in every plot | medium |
| 1.6 | What a fit includes | axes that span the bounds | small |
| 1.7 | Labels at points | ids in the DoE plot | medium |
| 2.1 | A bare figure; no view gestures | the pairs grid | small |
| 2.2 | Histograms as bins | the pairs diagonal; the distribution | medium |
| 3.1 | Legend size settings; units kept whole | the viewer's own legend gone | small |
| 3.2 | Markers per line | reference lines without markers | small |
| 3.3 | Lines on the colour axis; `ramp_colour` | the hand-made ramp and colour bar gone | medium |
| 3.4 | An index axis per line | overlays of runs of other lengths | small |
| 3.5 | Time bases held for less | the largest memory risk | large |
| 3.6 | Lines reserved before their length; drawn as they arrive | streaming without holding blocks back | medium |
| 3.7 | View state without lines; `zoomed`; `set_x_view` | no JSON parsing, no throwaway scene | small |
| 4.1 | A scene as SVG | export of plots | medium |
| 4.2 | An envelope across lines | statistics across runs | large |
| 5 | No `from_chars` for `double` | macOS for both applications | small |
| 6.1 | Bands between two curves | every band, the stacked indices, the envelope | medium |
| 6.2 | Width and dash per line, dashed stretches | extrapolated shown dashed; widths that mean something | small |
| 6.3 | Lines without a legend row; legend groups | lines in pieces, contours, faded runs | small |
| 6.4 | A grid of values on the colour axis; a mask | the response map, its value on hover | medium |
| 6.5 | Paths that turn back | contour lines | medium |
| 6.6 | A rule at a slope | the parity plot's diagonal | small |
| 6.7 | Ticks the host names; an axis left out; text in data units | parallel coordinates | small |
| 6.8 | `data_at`/`pixel_at`; the wheel left to the page | clicks that move a point; scrolling past plots | small |
| 6.9 | A scene painted again while nothing changed | many figures, and overlays, in budget | medium |
| 6.10 | An accessible name for a figure | headless tests | small |

With 0 and 1.1–1.7 done, `widgets/scatter.rs` moves to plotcore. With 2.1 and
2.2 as well, `egui_plot` leaves the viewer and the designer. metasim-predict
needs 6.1–6.8 besides; 6.9 decides whether it can afford a screen of plotcore
figures.
