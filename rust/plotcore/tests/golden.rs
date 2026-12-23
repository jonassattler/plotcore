// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-License-Identifier: BSD-3-Clause

//! One plot in three languages: golden/script.txt run through
//! the Rust binding must write the digest test_capi.c wrote from C. The
//! language and the digest are golden/README.md's.

use std::path::PathBuf;

use plotcore::{
    Axis, Button, Figure, Layer, LineKind, Mark, MarkKind, MarkerShape, Modifiers, Rgba, Scene,
    SceneRequest,
};

/// What the `svg` command counts, in the order test_capi prints them.
const SVG_ELEMENTS: [&str; 9] = [
    "<polyline",
    "<path",
    "<circle",
    "<rect",
    "<line ",
    "<text",
    "<image",
    "<polygon",
    "<linearGradient",
];

fn golden() -> PathBuf {
    PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../golden")
}

/// A generator of README.md, and how many words it took.
/// README.md's map: its nodes and a value a node.
fn grid_of(words: &[&str]) -> (Vec<f64>, Vec<f64>, Vec<f64>) {
    let number = |i: usize| -> f64 { words[i].parse().unwrap() };
    let count = |i: usize| -> usize { words[i].parse().unwrap() };
    let (nx, ny) = (count(2), count(5));
    let xs: Vec<f64> = (0..nx).map(|i| number(0) + i as f64 * number(1)).collect();
    let ys: Vec<f64> = (0..ny).map(|j| number(3) + j as f64 * number(4)).collect();
    let mut values = Vec::with_capacity(nx * ny);
    for j in 0..ny {
        for i in 0..nx {
            values.push(if (i * j) % 19 == 5 { f64::NAN } else { ((i * 7 + j * 13) % 17) as f64 });
        }
    }
    (xs, ys, values)
}

fn generate(words: &[&str]) -> (Vec<f64>, usize) {
    let n: usize = words[1].parse().unwrap();
    let number = |i: usize| -> f64 { words[i].parse().unwrap() };
    match words[0] {
        "ramp" => {
            let (from, step) = (number(2), number(3));
            ((0..n).map(|i| from + i as f64 * step).collect(), 4)
        }
        "quadratic" => {
            let scale = number(2);
            ((0..n).map(|i| scale * (i + 1) as f64 * (i + 1) as f64).collect(), 3)
        }
        "square" => {
            let period: usize = words[2].parse().unwrap();
            let (low, high) = (number(3), number(4));
            ((0..n).map(|i| if i % period < period / 2 { low } else { high }).collect(), 5)
        }
        "burst" => {
            let from: usize = words[2].parse().unwrap();
            let to: usize = words[3].parse().unwrap();
            let values = (0..n)
                .map(|i| {
                    if i >= from && i < to {
                        if i % 2 == 0 {
                            -100.0
                        } else {
                            100.0
                        }
                    } else {
                        i as f64 * 0.0001
                    }
                })
                .collect();
            (values, 4)
        }
        "holes" => {
            let every: usize = words[2].parse().unwrap();
            ((0..n).map(|i| if i % every < 3 { f64::NAN } else { i as f64 }).collect(), 3)
        }
        "cloud" => {
            // The x of every point and then its y: each the mean of two draws
            // of the walk's stream.
            let mut state: u32 = words[2].parse().unwrap();
            let mut draw = || {
                state = state.wrapping_mul(1_103_515_245).wrapping_add(12_345);
                f64::from((state >> 16) & 0x7fff) / 32767.0
            };
            let values = (0..2 * n)
                .map(|_| {
                    let a = draw();
                    let b = draw();
                    (a + b) / 2.0
                })
                .collect();
            (values, 3)
        }
        "walk" => {
            let mut state: u32 = words[2].parse().unwrap();
            let mut at = 0.0f64;
            let values = (0..n)
                .map(|i| {
                    state = state.wrapping_mul(1_103_515_245).wrapping_add(12_345);
                    at += f64::from((state >> 16) & 0x7fff) / 32767.0 - 0.5;
                    if i % 997 == 996 {
                        at + 500.0
                    } else {
                        at
                    }
                })
                .collect();
            (values, 3)
        }
        other => panic!("no generator {other}"),
    }
}

fn modifiers(word: &str) -> Modifiers {
    let mut out = Modifiers::NONE;
    if word.contains("shift") {
        out |= Modifiers::SHIFT;
    }
    if word.contains("control") {
        out |= Modifiers::CONTROL;
    }
    if word.contains("alt") {
        out |= Modifiers::ALT;
    }
    out
}

fn button(word: &str) -> Button {
    match word {
        "middle" => Button::Middle,
        "right" => Button::Right,
        _ => Button::Left,
    }
}

/// A number as Rust writes one: a round trip, which is all the comparison
/// needs.
fn g(value: f64) -> String {
    format!("{value:?}")
}

fn colour(c: &Rgba) -> String {
    format!(" {} {} {} {}", g(c.red), g(c.green), g(c.blue), g(c.alpha))
}

/// The segments of each layer as a count and sums, and every other mark on a
/// line of its own, in the order it is painted -- test_capi's marks().
fn marks(out: &mut Vec<String>, what: &str, marks: &[Mark]) {
    for layer in [Layer::Grid, Layer::Frame, Layer::Overlay, Layer::Data] {
        let segments: Vec<&Mark> =
            marks.iter().filter(|m| m.kind == MarkKind::Segment && m.layer == layer).collect();
        if segments.is_empty() {
            continue;
        }
        let (mut sx, mut sy, mut width) = (0.0, 0.0, 0.0);
        for m in &segments {
            sx += m.x0;
            sx += m.x1;
            sy += m.y0;
            sy += m.y1;
            width += m.width;
        }
        out.push(format!(
            "{what} segments {} {} {} {} {}",
            layer_number(layer),
            segments.len(),
            g(sx),
            g(sy),
            g(width)
        ));
    }
    for m in marks {
        match m.kind {
            MarkKind::Box => out.push(format!(
                "{what} box {} {} {} {} {} {} {}{}{} {} {}{}",
                layer_number(m.layer),
                m.clipped as i32,
                m.dashed as i32,
                g(m.x0),
                g(m.y0),
                g(m.x1),
                g(m.y1),
                colour(&m.fill),
                colour(&m.stroke),
                g(m.width),
                g(m.radius),
                if m.fill_to.alpha > 0.0 { colour(&m.fill_to) } else { String::new() }
            )),
            MarkKind::Circle => out.push(format!(
                "{what} circle {} {} {} {} {}{}{} {}",
                layer_number(m.layer),
                m.clipped as i32,
                g(m.x0),
                g(m.y0),
                g(m.radius),
                colour(&m.fill),
                colour(&m.stroke),
                g(m.width)
            )),
            MarkKind::Marker => out.push(format!(
                "{what} marker {} {} {} {} {} {}{}{} {}",
                layer_number(m.layer),
                m.clipped as i32,
                m.shape as i32,
                g(m.x0),
                g(m.y0),
                g(m.radius),
                colour(&m.fill),
                colour(&m.stroke),
                g(m.width)
            )),
            MarkKind::Text => out.push(format!(
                "{what} text {} {} {} {} {} {} {}{} |{}",
                layer_number(m.layer),
                role(m.role),
                align(m.across),
                align(m.down),
                g(m.turn),
                g(m.x0),
                g(m.y0),
                colour(&m.colour),
                m.text
            )),
            MarkKind::Segment => {}
        }
    }
}

fn layer_number(layer: Layer) -> i32 {
    match layer {
        Layer::Grid => 0,
        Layer::Frame => 1,
        Layer::Overlay => 2,
        Layer::Data => 3,
    }
}

fn digest(figure: &Figure, scene: &Scene, index: usize, out: &mut Vec<String>) {
    out.push(format!("scene {index}"));
    out.push(format!("size {} {}", g(scene.width), g(scene.height)));
    let a = &scene.area;
    out.push(format!("area {} {} {} {}", g(a.x), g(a.y), g(a.width), g(a.height)));
    let [x0, x1, y0, y1] = scene.view;
    out.push(format!("view {} {} {} {}", g(x0), g(x1), g(y0), g(y1)));
    out.push(format!("ground{}", colour(&scene.ground)));
    let c = &scene.chrome;
    out.push(format!("chrome{}{}{}", colour(&c.ink), colour(&c.axis_rule), colour(&c.cursor_ink)));
    out.push(format!("message |{}", scene.message));
    for line in &scene.lines {
        let (mut sx, mut sy, mut vx, mut vy) = (0.0, 0.0, 0.0, 0.0);
        let mut points = 0;
        for (run, values) in line.runs.iter().zip(&line.values) {
            for (p, v) in run.iter().zip(values) {
                sx += p[0];
                sy += p[1];
                vx += v[0];
                vy += v[1];
            }
            points += run.len();
        }
        out.push(format!(
            "line {}{} {} {} {} {} {} {} {}",
            line.line,
            colour(&line.colour),
            g(line.width),
            line.runs.len(),
            points,
            line.triangles.len(),
            line.markers.len(),
            g(sx),
            g(sy)
        ));
        out.push(format!(
            "window {} {} {} {} {} {} {}",
            g(line.y_low),
            g(line.y_high),
            line.y_log as i32,
            line.own as i32,
            line.numbered as i32,
            g(vx),
            g(vy)
        ));
        if line.own_x {
            out.push(format!("xwindow {} {}", g(line.x_low), g(line.x_high)));
        }
        if line.marker_shape != MarkerShape::Circle || !line.marker_filled {
            out.push(format!(
                "marker {} {} {} {}",
                line.marker_shape as i32,
                line.marker_filled as i32,
                g(line.marker_radius),
                g(line.marker_edge)
            ));
        }
        if !line.bars.is_empty() {
            let sum =
                |points: &[[f64; 2]], axis: usize| -> f64 { points.iter().map(|p| p[axis]).sum() };
            out.push(format!(
                "bars {} {} {} {} {}",
                line.bars.len() / 2,
                g(sum(&line.bars, 0)),
                g(sum(&line.bars, 1)),
                g(sum(&line.bar_values, 0)),
                g(sum(&line.bar_values, 1))
            ));
        }
        if !line.area.is_empty() || !line.rings.is_empty() || !line.ring_values.is_empty() {
            let (mut ax, mut ay, mut rx, mut ry, mut ru, mut rv) = (0.0, 0.0, 0.0, 0.0, 0.0, 0.0);
            let mut corners = 0;
            for p in &line.area {
                ax += p[0];
                ay += p[1];
            }
            for ring in &line.rings {
                for p in ring {
                    rx += p[0];
                    ry += p[1];
                }
                corners += ring.len();
            }
            for ring in &line.ring_values {
                for p in ring {
                    ru += p[0];
                    rv += p[1];
                }
            }
            out.push(format!(
                "area{} {} {} {} {} {} {} {} {} {}",
                colour(&line.fill),
                line.area.len(),
                line.rings.len().max(line.ring_values.len()),
                corners,
                g(ax),
                g(ay),
                g(rx),
                g(ry),
                g(ru),
                g(rv)
            ));
        }
        if line.kind == LineKind::Points {
            let (mut mx, mut my, mut me, mut ux, mut uy) = (0.0, 0.0, 0.0, 0.0, 0.0);
            let mut rgba = [0.0f64; 4];
            for k in 0..line.markers.len() {
                mx += line.markers[k][0];
                my += line.markers[k][1];
                me += line.marker_elements[k] as f64;
                if let Some(c) = line.marker_colours.get(k) {
                    rgba[0] += c.red;
                    rgba[1] += c.green;
                    rgba[2] += c.blue;
                    rgba[3] += c.alpha;
                }
                if let Some(v) = line.marker_values.get(k) {
                    ux += v[0];
                    uy += v[1];
                }
            }
            out.push(format!(
                "points {} {} {} {} {} {} {} {} {} {} {}",
                line.markers.len(),
                g(line.marker_radius),
                g(mx),
                g(my),
                g(me),
                g(rgba[0]),
                g(rgba[1]),
                g(rgba[2]),
                g(rgba[3]),
                g(ux),
                g(uy)
            ));
        }
        if matches!(line.kind, LineKind::Points | LineKind::Grid) {
            if let Some(image) = &line.image {
                let covered = image.rgba.chunks_exact(4).filter(|p| p[3] >= 128).count();
                let r = &image.rect;
                out.push(format!(
                    "image {} {} {} {} {} {} {covered}",
                    image.width,
                    image.height,
                    g(r.x),
                    g(r.y),
                    g(r.width),
                    g(r.height)
                ));
                if line.kind == LineKind::Grid {
                    let mut sums = [0u64; 4];
                    for (k, byte) in image.rgba.iter().enumerate() {
                        sums[k % 4] += u64::from(*byte);
                    }
                    out.push(format!("tiles {} {} {} {}", sums[0], sums[1], sums[2], sums[3]));
                }
            }
        }
    }
    marks(out, "under", &scene.under);
    marks(out, "over", &scene.over);
    for e in &scene.legend {
        let [a, b, c, d] = e.swatch;
        let [tx, ty] = e.text_at;
        out.push(format!(
            "legend {}{} {} {} {} {} {} {} |{}",
            e.line,
            colour(&e.colour),
            g(a),
            g(b),
            g(c),
            g(d),
            g(tx),
            g(ty),
            e.name
        ));
        if e.marker != MarkerShape::Circle || !e.marker_filled {
            out.push(format!("legend_marker {} {}", e.marker as i32, e.marker_filled as i32));
        }
    }
    if let Some(r) = &scene.legend_rect {
        out.push(format!("legend_rect {} {} {} {}", g(r.x), g(r.y), g(r.width), g(r.height)));
    }
    match &scene.reading {
        Some(r) => out.push(format!(
            "reading 1 {} {} {} {} {} |{}|{}",
            r.line,
            g(r.x),
            g(r.y),
            g(r.px),
            g(r.py),
            r.x_text,
            r.y_text
        )),
        None => out.push("reading 0 -1 0 0 0 0 ||".to_owned()),
    }
    if let Some(r) = &scene.reading {
        if r.element >= 0 || !r.value_text.is_empty() {
            out.push(format!("reading_element {} |{}", r.element, r.value_text));
        }
    }
    if let Some(axis) = &scene.colour_axis {
        out.push(format!(
            "colour_axis {} {} {} {} {} {} {}",
            g(axis.low),
            g(axis.high),
            axis.log as i32,
            g(axis.bar.x),
            g(axis.bar.y),
            g(axis.bar.width),
            g(axis.bar.height)
        ));
    }
    match &scene.band {
        Some(b) => out.push(format!("band 1 {} {} {} {}", g(b.x), g(b.y), g(b.width), g(b.height))),
        None => out.push("band 0 0 0 0 0".to_owned()),
    }
    for line in 0..figure.line_count() {
        if figure.line_kind(line) != LineKind::Points {
            continue;
        }
        let chosen = figure.selection(line).unwrap();
        if !chosen.is_empty() {
            out.push(format!("selection {line} {} {}", chosen.len(), chosen.iter().sum::<i64>()));
        }
    }
}

fn role(role: plotcore::TextRole) -> i32 {
    plotcore::TextRole::ALL.iter().position(|r| *r == role).unwrap() as i32
}

fn align(align: plotcore::Align) -> i32 {
    match align {
        plotcore::Align::Start => 0,
        plotcore::Align::Middle => 1,
        plotcore::Align::End => 2,
    }
}

/// The text after the first `skip` words.
fn rest(line: &str, skip: usize) -> &str {
    line.splitn(skip + 1, ' ').nth(skip).unwrap_or("")
}

fn run(script: &str) -> Vec<String> {
    let mut figure = Figure::new();
    let mut out = Vec::new();
    let mut last: Option<Scene> = None;
    let mut kept: Option<String> = None;
    let mut pointer = [0.0f64; 2];
    let mut scenes = 0;
    let number = |w: &str| -> f64 { w.parse().unwrap() };
    let index = |w: &str| -> i32 { w.parse().unwrap() };
    for raw in script.lines() {
        let line = raw.trim_end_matches('\r');
        if line.is_empty() || line.starts_with('#') {
            continue;
        }
        let w: Vec<&str> = line.split(' ').collect();
        let sample = |last: &Option<Scene>, line: i32, at: usize| -> [f64; 2] {
            last.as_ref()
                .and_then(|s| s.lines.iter().find(|d| d.line == line))
                .and_then(|d| d.runs.first())
                .and_then(|run| run.get(at))
                .copied()
                .unwrap_or_else(|| panic!("no sample {at} of line {line}"))
        };
        let marker = |last: &Option<Scene>, line: i32, at: usize| -> [f64; 2] {
            last.as_ref()
                .and_then(|s| s.lines.iter().find(|d| d.line == line))
                .and_then(|d| d.markers.get(at))
                .copied()
                .unwrap_or_else(|| panic!("no marker {at} of scatter {line}"))
        };
        let result = match w[0] {
            "size" => figure.set_size(number(w[1]), number(w[2]), number(w[3])),
            "points" => {
                let (xy, used) = generate(&w[1..]);
                let half = xy.len() / 2;
                figure.add_points(&xy[..half], &xy[half..], rest(line, 1 + used)).map(|_| ())
            }
            "path" => {
                let (xy, used) = generate(&w[1..]);
                let half = xy.len() / 2;
                figure.add_path(&xy[..half], &xy[half..], rest(line, 1 + used)).map(|_| ())
            }
            "bins" => {
                let start: f64 = w[1].parse().unwrap();
                let step: f64 = w[2].parse().unwrap();
                let (counts, used) = generate(&w[3..]);
                let edges: Vec<f64> = (0..=counts.len()).map(|k| start + step * k as f64).collect();
                figure.add_bins(&edges, &counts, rest(line, 3 + used)).map(|_| ())
            }
            "band" => {
                let spread: f64 = w[1].parse().unwrap();
                let (low, used) = generate(&w[2..]);
                let high: Vec<f64> = low.iter().map(|v| v + spread).collect();
                figure.add_band(&low, &high, rest(line, 2 + used)).map(|_| ())
            }
            "envelope" => {
                let members: usize = w[2].parse().unwrap();
                let lines: Vec<i32> = w[3..3 + members].iter().map(|v| index(v)).collect();
                figure.add_envelope(&lines, rest(line, 3 + members), w[1] == "1").map(|_| ())
            }
            "grid" => {
                let (xs, ys, values) = grid_of(&w[1..7]);
                figure.add_grid(&xs, &ys, &values, rest(line, 7)).map(|_| ())
            }
            "grid_set" => {
                let (xs, ys, values) = grid_of(&w[2..8]);
                figure.set_grid(index(w[1]), &xs, &ys, &values)
            }
            "grid_mask" => {
                let count: usize = w[2].parse().unwrap();
                let step: usize = w[3].parse().unwrap();
                let mask: Vec<bool> = (0..count).map(|k| k % step == 0).collect();
                let c: Vec<f64> = w[4..8].iter().map(|v| v.parse().unwrap()).collect();
                figure.set_grid_mask(
                    index(w[1]),
                    Some(&mask),
                    Rgba::new(c[0], c[1], c[2], c[3]),
                    w[8] != "0",
                )
            }
            "point_values" => figure.set_point_values(index(w[1]), Some(&generate(&w[2..]).0)),
            "point_colours" => {
                let target = index(w[1]);
                let n = figure.line_length(target).max(0) as usize;
                let mut state: u32 = w[2].parse().unwrap();
                let mut colours = vec![[0u8; 4]; n];
                for (k, byte) in colours.iter_mut().flatten().enumerate() {
                    state = state.wrapping_mul(1_103_515_245).wrapping_add(12_345);
                    *byte = if k % 4 == 3 { 255 } else { ((state >> 16) & 0xff) as u8 };
                }
                figure.set_point_colours(target, Some(&colours))
            }
            "point_labels" => {
                let target = index(w[1]);
                let n = if w.len() > 2 { figure.line_length(target).max(0) } else { 0 };
                let labels: Vec<String> = (0..n).map(|k| format!("{}{k}", w[2])).collect();
                let said: Vec<&str> = labels.iter().map(String::as_str).collect();
                figure.set_point_labels(target, &said)
            }
            "select" => {
                let chosen: Vec<i64> = w[2..].iter().map(|v| v.parse().unwrap()).collect();
                figure.set_selection(index(w[1]), &chosen)
            }
            "clear_selection" => figure.clear_selection(),
            "click_point" => {
                pointer = marker(&last, index(w[1]), w[2].parse().unwrap());
                figure.press(pointer[0], pointer[1], Button::Left, modifiers(w[3])).and_then(|()| {
                    figure.release(pointer[0], pointer[1], Button::Left, modifiers(w[3]))
                })
            }
            "points_in" => {
                let held = figure.points_in(number(w[1]), number(w[2]), number(w[3]), number(w[4]));
                held.map(|held| {
                    let sum: i64 = held
                        .iter()
                        .enumerate()
                        .map(|(i, &(l, e))| i64::from(l) * 1000003 + e * (i as i64 % 7 + 1))
                        .sum();
                    out.push(format!("points_in {} {sum}", held.len()));
                })
            }
            "pick" => {
                match figure.point_at(number(w[1]), number(w[2]), 12.0, false) {
                    Some(p) => {
                        out.push(format!("pick 1 {} {} {} {}", p.line, p.element, g(p.x), g(p.y)))
                    }
                    None => out.push("pick 0 -1 -1 0 0".to_owned()),
                }
                Ok(())
            }
            "line" => {
                let (values, used) = generate(&w[1..]);
                figure.add_line(&values, rest(line, 1 + used)).map(|_| ())
            }
            "remove" => figure.remove_line(index(w[1])),
            "reserve" => figure.reserve_line(rest(line, 1)).map(|_| ()),
            "begin_reserved" => figure.begin_reserved_line(index(w[1]), w[2].parse().unwrap()),
            "append" => {
                let (values, _) = generate(&w[4..]);
                let (from, to): (usize, usize) = (w[2].parse().unwrap(), w[3].parse().unwrap());
                figure.append_line(index(w[1]), &values[from..to])
            }
            "finish" => figure.finish_line(index(w[1])),
            "clear" => figure.clear(),
            "time" if w[1] == "none" => figure.set_time(None),
            "time" => figure.set_time(Some(&generate(&w[1..]).0)),
            "line_time" => figure.set_line_time(index(w[1]), Some(&generate(&w[2..]).0)),
            "line_time_read" => {
                let times = generate(&w[2..]).0;
                let count = times.len();
                figure.set_line_time_reader(
                    index(w[1]),
                    count,
                    Some(Box::new(move |first, out: &mut [f64]| {
                        let first = first as usize;
                        out.copy_from_slice(&times[first..first + out.len()]);
                        true
                    })),
                )
            }
            "line_index" => figure.set_line_index_axis(index(w[1]), number(w[2]), number(w[3])),
            "line_dashed" => {
                let count: usize = w[2].parse().unwrap();
                let (first, last): (usize, usize) = (w[3].parse().unwrap(), w[4].parse().unwrap());
                let flags: Vec<bool> = (0..count).map(|i| i >= first && i < last).collect();
                figure.set_line_dashed(index(w[1]), (count > 0).then_some(&flags[..]))
            }
            "ticks" => {
                let axis = if w[1] == "0" { Axis::X } else { Axis::Y };
                let pairs: Vec<(f64, &str)> = w[2..]
                    .iter()
                    .map(|word| {
                        let (v, t) = word.split_once(':').unwrap();
                        (number(v), t)
                    })
                    .collect();
                let values: Vec<f64> = pairs.iter().map(|p| p.0).collect();
                let labels: Vec<&str> = pairs.iter().map(|p| p.1).collect();
                figure.set_ticks(axis, &values, &labels)
            }
            "rule" => {
                let axis = if w[1] == "0" { Axis::X } else { Axis::Y };
                figure.add_rule(axis, number(w[2]), rest(line, 3)).map(drop)
            }
            "slope" => {
                figure.add_slope(number(w[1]), number(w[2]), number(w[3]), rest(line, 4)).map(drop)
            }
            "box" => {
                let (x, y) = ([number(w[1]), number(w[2])], [number(w[3]), number(w[4])]);
                figure.add_box(x, y, rest(line, 5)).map(drop)
            }
            "text" => figure.add_text(number(w[1]), number(w[2]), rest(line, 3)).map(drop),
            "point" => figure.add_point(number(w[1]), number(w[2]), rest(line, 3)).map(drop),
            "reference_bool" => figure.set_reference_bool(index(w[1]), w[2], w[3] != "0"),
            "reference_number" => figure.set_reference_number(index(w[1]), w[2], number(w[3])),
            "reference_text" => figure.set_reference_text(index(w[1]), w[2], rest(line, 3)),
            "reference_colour" => {
                let c = Rgba::new(number(w[3]), number(w[4]), number(w[5]), number(w[6]));
                figure.set_reference_colour(index(w[1]), w[2], Some(c))
            }
            "remove_reference" => figure.remove_reference(index(w[1])),
            "clear_references" => figure.clear_references(),
            "budget" => figure.set_budget_bytes(w[1].parse().unwrap()),
            "set_bool" => figure.set_bool(w[1], w[2] != "0"),
            "style" => figure.set_style(w[1], number(w[2])),
            "set_number" => figure.set_number(w[1], number(w[2])),
            "set_text" => figure.set_text(w[1], rest(line, 2)),
            "set_colour" => figure.set_colour(
                w[1],
                Rgba::new(number(w[2]), number(w[3]), number(w[4]), number(w[5])),
            ),
            "line_bool" => figure.set_line_bool(index(w[1]), w[2], w[3] != "0"),
            "line_number" => figure.set_line_number(index(w[1]), w[2], number(w[3])),
            "line_text" => figure.set_line_text(index(w[1]), w[2], rest(line, 3)),
            "line_colour" => figure.set_line_colour(
                index(w[1]),
                Some(Rgba::new(number(w[2]), number(w[3]), number(w[4]), number(w[5]))),
            ),
            "wheel" => {
                pointer = [number(w[1]), number(w[2])];
                figure.wheel(pointer[0], pointer[1], number(w[3]), modifiers(w[4]))
            }
            "press" => {
                pointer = [number(w[1]), number(w[2])];
                figure.press(pointer[0], pointer[1], button(w[3]), modifiers(w[4]))
            }
            "move" => {
                pointer = [number(w[1]), number(w[2])];
                figure.move_to(pointer[0], pointer[1], modifiers(w[3]))
            }
            "release" => {
                pointer = [number(w[1]), number(w[2])];
                figure.release(pointer[0], pointer[1], button(w[3]), modifiers(w[4]))
            }
            "double" => figure.double_click(number(w[1]), number(w[2]), button(w[3])),
            "hover" => {
                pointer = [number(w[1]), number(w[2])];
                figure.hover(pointer[0], pointer[1])
            }
            "leave" => figure.leave(),
            "reset" => figure.reset_view(),
            "view" => figure.set_view(number(w[1]), number(w[2]), number(w[3]), number(w[4])),
            "x_view" => figure.set_x_view(number(w[1]), number(w[2])),
            "data_at" | "pixel_at" => {
                let line = w[3].parse::<i32>().unwrap();
                let line = (line >= 0).then_some(line);
                let found = if w[0] == "data_at" {
                    figure.data_at(number(w[1]), number(w[2]), line)
                } else {
                    figure.pixel_at(number(w[1]), number(w[2]), line)
                };
                let [a, b] = found.unwrap_or([0.0, 0.0]);
                out.push(format!("{} {} {} {}", w[0], i32::from(found.is_some()), g(a), g(b)));
                Ok(())
            }
            "takes_wheel" => {
                let taken = figure.takes_wheel(modifiers(w[1]));
                out.push(format!("takes_wheel {}", i32::from(taken)));
                Ok(())
            }
            "zoom" => {
                let [x, y] = figure.zoom();
                out.push(format!("zoom {} {}", g(x), g(y)));
                Ok(())
            }
            "press_line" => {
                pointer = sample(&last, index(w[1]), w[2].parse().unwrap());
                figure.press(pointer[0], pointer[1], Button::Left, modifiers(w[3]))
            }
            "wheel_line" => {
                pointer = sample(&last, index(w[1]), w[2].parse().unwrap());
                figure.wheel(pointer[0], pointer[1], number(w[3]), modifiers(w[4]))
            }
            "click_line" => {
                pointer = sample(&last, index(w[1]), w[2].parse().unwrap());
                figure.press(pointer[0], pointer[1], Button::Left, modifiers(w[3])).and_then(|()| {
                    figure.release(pointer[0], pointer[1], Button::Left, modifiers(w[3]))
                })
            }
            "move_by" => {
                pointer = [pointer[0] + number(w[1]), pointer[1] + number(w[2])];
                figure.move_to(pointer[0], pointer[1], modifiers(w[3]))
            }
            "release_here" => figure.release(pointer[0], pointer[1], button(w[1]), modifiers(w[2])),
            "state" | "view_state" => {
                let state = if w[0] == "state" {
                    figure.state().unwrap()
                } else {
                    figure.state_without_lines().unwrap()
                };
                out.push(format!("{} |{state}", w[0]));
                kept = Some(state);
                Ok(())
            }
            "restore" => figure.restore(kept.as_deref().unwrap_or("")),
            "svg" => figure.svg(&SceneRequest::default(), None).map(|svg| {
                let counts: Vec<String> = SVG_ELEMENTS
                    .iter()
                    .map(|element| svg.matches(element).count().to_string())
                    .collect();
                out.push(format!("svg {}", counts.join(" ")));
            }),
            "scene" => {
                let scene = figure.scene().unwrap();
                digest(&figure, &scene, scenes, &mut out);
                scenes += 1;
                last = Some(scene);
                Ok(())
            }
            other => panic!("no command {other}"),
        };
        result.unwrap_or_else(|error| panic!("{line}: {error}"));
    }
    out
}

/// README.md's comparison: numbers within a relative 1e-9, everything after
/// the first '|' character for character.
fn same_line(expected: &str, actual: &str) -> bool {
    let (head_e, tail_e) = expected.split_once('|').map_or((expected, None), |(h, t)| (h, Some(t)));
    let (head_a, tail_a) = actual.split_once('|').map_or((actual, None), |(h, t)| (h, Some(t)));
    if tail_e != tail_a {
        return false;
    }
    let words_e: Vec<&str> = head_e.split_whitespace().collect();
    let words_a: Vec<&str> = head_a.split_whitespace().collect();
    words_e.len() == words_a.len()
        && words_e.iter().zip(&words_a).all(|(e, a)| match (e.parse::<f64>(), a.parse::<f64>()) {
            (Ok(x), Ok(y)) if x.is_nan() || y.is_nan() => x.is_nan() && y.is_nan(),
            (Ok(x), Ok(y)) => (x - y).abs() <= 1e-9 * 1f64.max(x.abs()).max(y.abs()),
            _ => e == a,
        })
}

#[test]
fn the_golden_script_draws_the_c_digest() {
    let script = std::fs::read_to_string(golden().join("script.txt")).unwrap();
    let expected = std::fs::read_to_string(golden().join("expected.txt")).unwrap();
    let actual = run(&script);
    let expected: Vec<&str> = expected.lines().collect();
    for (number, (e, a)) in expected.iter().zip(&actual).enumerate() {
        assert!(same_line(e, a), "golden line {}\n  expected: {e}\n  actual:   {a}", number + 1);
    }
    assert_eq!(actual.len(), expected.len(), "a digest of a different length");
}

#[test]
fn the_comparison_catches_a_changed_number() {
    assert!(same_line("line 0 1 2 |a b", "line 0 1.0 2.0000000000001 |a b"));
    assert!(!same_line("line 0 1 1404", "line 0 1 1405"));
    assert!(!same_line("message |one", "message |two"));
}
