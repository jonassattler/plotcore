// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-License-Identifier: BSD-3-Clause

// The labels of references set as tags: that none is on another, where each
// stands, what is left out when there is no room, and what is under the
// pointer.

#include "plotcore/Figure.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

using namespace plotcore;
using Catch::Approx;

namespace {

constexpr double kInfinity = std::numeric_limits<double>::infinity();

/// A figure of a sine over 0 to 100, between -1 and 1.
Figure waving(double width = 900.0, double height = 500.0)
{
    std::vector<double> values;
    for (int i = 0; i <= 1000; ++i) {
        values.push_back(std::sin(i * 0.1 * 2.0 * 3.14159265358979 / 25.0));
    }
    Figure figure;
    figure.setSize(width, height);
    (void)figure.plot().addLine(values.data(), static_cast<long long>(values.size()));
    figure.plot().setLineIndexAxis(0, 0.0, 0.1);
    return figure;
}

Reference tagged(Reference::Kind kind, double x, double y, std::string label)
{
    Reference out;
    out.kind = kind;
    out.x0 = x;
    out.y0 = y;
    out.label = std::move(label);
    out.tag = true;
    return out;
}

Reference stretch(double from, double to, std::string label, bool alongX = true)
{
    Reference out = tagged(Reference::Kind::Box, alongX ? from : -kInfinity,
                           alongX ? -kInfinity : from, std::move(label));
    out.x1 = alongX ? to : kInfinity;
    out.y1 = alongX ? kInfinity : to;
    return out;
}

/// A tag as it was drawn: its ground, and what is written on it.
struct Drawn
{
    PaneRect box;
    Rgba ground;
    std::vector<TextItem> texts;
    std::string label;
};

/// The tags of a scene: the boxes over the lines with a text on them.
std::vector<Drawn> tagsOf(const Scene& scene)
{
    std::vector<Drawn> out;
    for (const Mark& mark : scene.over) {
        if (mark.layer != Mark::Layer::Data) {
            continue;
        }
        if (mark.kind == Mark::Kind::Box) {
            out.push_back({{mark.from.x(), mark.from.y(), mark.to.x() - mark.from.x(),
                            mark.to.y() - mark.from.y()},
                           mark.fill,
                           {},
                           {}});
        }
        else if (mark.kind == Mark::Kind::Text && !out.empty()) {
            out.back().texts.push_back(mark.text);
            out.back().label += (out.back().label.empty() ? "" : "|") + mark.text.text;
        }
    }
    return out;
}

std::optional<Drawn> tagNamed(const Scene& scene, const std::string& label)
{
    for (const Drawn& tag : tagsOf(scene)) {
        if (tag.label == label) {
            return tag;
        }
    }
    return std::nullopt;
}

bool overlap(const PaneRect& a, const PaneRect& b)
{
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height &&
           b.y < a.y + a.height;
}

bool within(const PaneRect& box, const PaneRect& area)
{
    return box.x >= area.x && box.y >= area.y && box.x + box.width <= area.x + area.width &&
           box.y + box.height <= area.y + area.height;
}

void checkApart(const Scene& scene)
{
    const std::vector<Drawn> tags = tagsOf(scene);
    for (std::size_t i = 0; i < tags.size(); ++i) {
        CHECK(within(tags[i].box, scene.area));
        for (std::size_t j = i + 1; j < tags.size(); ++j) {
            CAPTURE(tags[i].label, tags[j].label);
            CHECK_FALSE(overlap(tags[i].box, tags[j].box));
        }
        for (const Mark& mark : scene.over) {
            if (mark.kind == Mark::Kind::Marker) {
                const PaneRect of{mark.from.x() - mark.radius, mark.from.y() - mark.radius,
                                  2.0 * mark.radius, 2.0 * mark.radius};
                CAPTURE(tags[i].label);
                CHECK_FALSE(overlap(tags[i].box, of));
            }
        }
    }
}

Reference peak(double x, double y, std::string label)
{
    Reference out = tagged(Reference::Kind::Point, x, y, std::move(label));
    out.over = true;
    return out;
}

} // namespace

TEST_CASE("a tag stands on no other, on no marker and in the pane", "[tags]")
{
    // Peaks side by side, a few pixels apart, as those of a spectrum are.
    Figure figure = waving();
    for (int i = 0; i < 12; ++i) {
        figure.addReference(peak(40.0 + i * 1.5, 0.2 * (i % 4), "peak " + std::to_string(i)));
    }
    for (const double at : {10.0, 11.0, 12.0, 99.0}) {
        figure.addReference(tagged(Reference::Kind::XRule, at, 0.0, "rule " + std::to_string(at)));
    }
    figure.addReference(tagged(Reference::Kind::YRule, 0.0, 0.5, "limit"));
    figure.addReference(tagged(Reference::Kind::YRule, 0.0, 0.51, "just over it"));
    figure.addReference(stretch(60.0, 80.0, "a stretch"));
    const Scene scene = figure.scene();
    // The pane has the room for every one of them.
    CHECK(tagsOf(scene).size() == 19);
    checkApart(scene);
    for (const double zoom : {20.0, 5.0, 1.0}) {
        figure.setViewRange(45.0 - zoom, 45.0 + zoom, -1.0, 1.0);
        checkApart(figure.scene());
    }
}

TEST_CASE("a tag has lines under its label, an edge, and room at its end", "[tags]")
{
    Figure figure = waving();
    const int plain = figure.addReference(peak(20.0, 0.0, "plain"));
    Reference more = peak(60.0, 0.0, "more");
    more.below = "60 s\n\n0.5 V\n";
    more.edge = Rgba(1.0, 0.0, 0.0, 1.0);
    more.labelRadius = 5.0;
    more.labelEnd = 18.0;
    const int id = figure.addReference(more);
    const Scene scene = figure.scene();
    checkApart(scene);
    const Drawn one = *tagNamed(scene, "plain");
    // An empty line is none.
    const Drawn three = *tagNamed(scene, "more|60 s|0.5 V");
    CHECK(three.box.height > 2.0 * one.box.height);
    REQUIRE(three.texts.size() == 3);
    CHECK(three.texts[0].at.y() < three.texts[1].at.y());
    CHECK(three.texts[1].at.y() < three.texts[2].at.y());
    CHECK(three.texts[0].at.x() == three.texts[2].at.x());

    const auto box = [&](const PaneRect& of) {
        return *std::find_if(scene.over.begin(), scene.over.end(), [&](const Mark& mark) {
            return mark.kind == Mark::Kind::Box && mark.from.x() == of.x && mark.from.y() == of.y;
        });
    };
    CHECK(box(three.box).radius == 5.0);
    CHECK(box(three.box).width > 0.0);
    CHECK(box(one.box).width == 0.0);

    // Where a host finds it, all of it: the room at its end too.
    const std::optional<PaneRect> at = figure.referenceTag(id);
    REQUIRE(at);
    CHECK(at->x == three.box.x);
    CHECK(at->width == three.box.width);
    const std::optional<ReferenceHit> end =
        figure.referenceAt(at->x + at->width - 2.0, at->y + at->height - 2.0, 0.0);
    REQUIRE(end);
    CHECK(end->id == id);
    CHECK(end->part == ReferenceHit::Part::Tag);

    // As wide as the same without that room, and it.
    more.labelEnd = 0.0;
    REQUIRE(figure.setReference(id, more));
    (void)figure.scene();
    CHECK(figure.referenceTag(id)->width == at->width - 18.0);

    // One that is gone, or was never there, has none.
    figure.removeReference(plain);
    CHECK_FALSE(figure.referenceTag(plain));
    CHECK_FALSE(figure.referenceTag(99));
}

TEST_CASE("a tag that is held stays where it is while what it says changes", "[tags]")
{
    Figure figure = waving();
    Reference written = peak(50.0, 0.0, "a");
    written.below = "50 s";
    const int id = figure.addReference(written);
    const int beside = figure.addReference(peak(50.5, 0.0, "beside it"));
    (void)figure.scene();
    const PaneRect was = *figure.referenceTag(id);
    for (const bool atLeft : {true, false}) {
        written.labelLeft = atLeft ? std::optional<double>(was.x) : std::nullopt;
        written.labelRight = was.x + was.width; // the left one counts, where there are both
        written.labelTop = was.y;
        for (const int letters : {1, 12, 40, 3}) {
            written.label = std::string(static_cast<std::size_t>(letters), 'm');
            REQUIRE(figure.setReference(id, written));
            const Scene scene = figure.scene();
            const PaneRect is = *figure.referenceTag(id);
            CHECK(is.y == was.y);
            CHECK(is.height == was.height);
            if (is.x > scene.area.x) {
                CHECK(std::abs(atLeft ? is.x - was.x : is.x + is.width - was.x - was.width) < 1e-9);
            }
            checkApart(scene);
        }
    }
    // No wider than the pane, however wide it may be.
    written.labelWidth = 1e6;
    written.label = std::string(2000, 'm');
    REQUIRE(figure.setReference(id, written));
    CHECK(figure.scene().area.width >= figure.referenceTag(id)->width);
    written.label = "m";
    // Held outside of the pane it is at its edge.
    written.labelLeft = 1e9;
    written.labelTop = -1e9;
    REQUIRE(figure.setReference(id, written));
    const Scene scene = figure.scene();
    const PaneRect is = *figure.referenceTag(id);
    CHECK(std::abs(is.x + is.width - scene.area.x - scene.area.width) < 1e-9);
    CHECK(is.y == scene.area.y);
    // With a side alone it is where there is room, as all others.
    written.labelTop.reset();
    REQUIRE(figure.setReference(id, written));
    checkApart(figure.scene());
    CHECK(figure.referenceTag(beside));
}

TEST_CASE("in a narrow pane a tag is at neither side of what it is of, and in the pane", "[tags]")
{
    const std::string wide = "as wide as most";
    for (const double at : {20.0, 50.0, 80.0}) {
        for (const Reference& of :
             {tagged(Reference::Kind::XRule, at, 0.0, wide), stretch(at, at + 2.0, wide),
              tagged(Reference::Kind::YRule, 0.0, 0.5, wide), peak(at, 0.0, wide)}) {
            Figure figure = waving();
            figure.setSize(190.0, 300.0);
            const int id = figure.addReference(of);
            const Scene scene = figure.scene();
            const std::optional<PaneRect> is = figure.referenceTag(id);
            REQUIRE(is);
            CHECK(is->width > scene.area.width / 2.0);
            CHECK(is->x >= scene.area.x);
            CHECK(is->x + is->width <= scene.area.x + scene.area.width);
            checkApart(scene);
        }
    }
}

TEST_CASE("tall tags among others stand on none of them", "[tags]")
{
    Figure figure = waving();
    for (int i = 0; i < 12; ++i) {
        Reference tall = peak(40.0 + i * 1.5, 0.2 * (i % 4), "peak " + std::to_string(i));
        tall.below = i % 2 == 0 ? "a\nb" : "";
        figure.addReference(tall);
    }
    for (const double at : {10.0, 11.0, 12.0, 99.0}) {
        Reference rule = tagged(Reference::Kind::XRule, at, 0.0, "rule " + std::to_string(at));
        rule.below = "so many seconds";
        figure.addReference(rule);
    }
    // No more lines than can be read.
    Reference endless = tagged(Reference::Kind::YRule, 0.0, 0.5, "limit");
    endless.below = std::string(200, '\n') + "a\nb\nc\nd\ne\nf\ng\nh\ni\nj";
    figure.addReference(endless);
    for (const double zoom : {100.0, 20.0, 5.0}) {
        figure.setViewRange(50.0 - zoom / 2.0, 50.0 + zoom / 2.0, -1.2, 1.2);
        const Scene scene = figure.scene();
        checkApart(scene);
        for (const Drawn& tag : tagsOf(scene)) {
            CHECK(tag.texts.size() <= 9);
        }
    }
}

TEST_CASE("the tags of rules are flags in lanes at the top, and at the right edge", "[tags]")
{
    Figure figure = waving();
    figure.addReference(tagged(Reference::Kind::XRule, 50.0, 0.0, "first"));
    figure.addReference(tagged(Reference::Kind::XRule, 50.5, 0.0, "second"));
    figure.addReference(tagged(Reference::Kind::XRule, 49.0, 0.0, "third"));
    figure.addReference(tagged(Reference::Kind::XRule, 99.9, 0.0, "last"));
    figure.addReference(tagged(Reference::Kind::YRule, 0.0, 0.5, "limit"));
    const Scene scene = figure.scene();
    const auto at = [&](double x, double y) { return *figure.pixelAt(x, y); };
    const PaneRect first = tagNamed(scene, "first")->box;
    CHECK(first.x == Approx(at(50.0, 0.0).x()));
    CHECK(first.y < scene.area.y + 5.0);
    // The first took the right; the second's right is on it, and so is its
    // left: a lane down.
    const PaneRect second = tagNamed(scene, "second")->box;
    CHECK(second.y >= first.y + first.height);
    CHECK(second.x == Approx(at(50.5, 0.0).x()));
    // The third's left end is free in the first lane.
    const PaneRect third = tagNamed(scene, "third")->box;
    CHECK(third.x + third.width == Approx(at(49.0, 0.0).x()));
    // At the pane's end a flag flies the other way.
    const PaneRect last = tagNamed(scene, "last")->box;
    CHECK(last.x + last.width == Approx(at(99.9, 0.0).x()));
    const PaneRect limit = tagNamed(scene, "limit")->box;
    CHECK(limit.y + limit.height == Approx(at(0.0, 0.5).y()));
    CHECK(limit.x + limit.width > scene.area.x + scene.area.width - 5.0);
}

TEST_CASE("a point's tag is off the line where it can be, and tied to it", "[tags]")
{
    Figure figure = waving();
    // On top of a wave, and at the bottom of one.
    const int top = figure.addReference(peak(6.25, 1.0, "highest"));
    figure.addReference(peak(18.75, -1.0, "lowest"));
    FigureSettings settings = figure.settings();
    settings.fitYLow = -2.0;
    settings.fitYHigh = 2.0;
    figure.setSettings(settings);
    figure.resetView();
    const Scene scene = figure.scene();
    const Drawn highest = *tagNamed(scene, "highest");
    const Drawn lowest = *tagNamed(scene, "lowest");
    CHECK(highest.box.y + highest.box.height < figure.pixelAt(6.25, 1.0)->y());
    CHECK(lowest.box.y > figure.pixelAt(18.75, -1.0)->y());
    // A line from each marker's edge to its tag.
    int leaders = 0;
    for (const Mark& mark : scene.over) {
        if (mark.layer == Mark::Layer::Data && mark.kind == Mark::Kind::Segment) {
            ++leaders;
            const double away =
                std::min(std::hypot(mark.from.x() - figure.pixelAt(6.25, 1.0)->x(),
                                    mark.from.y() - figure.pixelAt(6.25, 1.0)->y()),
                         std::hypot(mark.from.x() - figure.pixelAt(18.75, -1.0)->x(),
                                    mark.from.y() - figure.pixelAt(18.75, -1.0)->y()));
            CHECK(away == Approx(4.5));
        }
    }
    CHECK(leaders == 2);
    // The same with the lines left out of the scene, which the host holds.
    SceneRequest again;
    again.linesHeld = scene.linesGeneration;
    const Scene held = figure.scene(again);
    CHECK(held.linesLeftOut);
    CHECK(tagNamed(held, "highest")->box.y == highest.box.y);
    CHECK(tagNamed(held, "lowest")->box.y == lowest.box.y);
    REQUIRE(figure.removeReference(top));
    CHECK_FALSE(tagNamed(figure.scene(), "highest").has_value());
}

TEST_CASE("what finds no room keeps its mark and loses its label, the later first", "[tags]")
{
    Figure figure = waving(300.0, 160.0);
    for (int i = 0; i < 60; ++i) {
        figure.addReference(peak(50.0 + (i % 10) * 0.5, 0.1 * (i / 10), std::to_string(i) + " Hz"));
    }
    const Scene scene = figure.scene();
    const std::vector<Drawn> tags = tagsOf(scene);
    CHECK(tags.size() > 2);
    CHECK(tags.size() < 60);
    CHECK(tagNamed(scene, "0 Hz").has_value());
    CHECK(scene.marks(Mark::Kind::Marker).size() == 60);
    checkApart(scene);
}

TEST_CASE("a note stands after the label, is cut first and goes first", "[tags]")
{
    Figure figure = waving();
    Reference reference = peak(50.0, 0.0, "4 Hz");
    reference.note = "body";
    const int id = figure.addReference(reference);
    CHECK(tagNamed(figure.scene(), "4 Hz|body").has_value());
    // Cut to the width a tag may have, the label whole.
    reference.note = "the first bending mode of the body in white, as measured";
    REQUIRE(figure.setReference(id, reference));
    const std::vector<Drawn> cut = tagsOf(figure.scene());
    REQUIRE(cut.size() == 1);
    CHECK(cut[0].texts.size() == 2);
    CHECK(cut[0].texts[0].text == "4 Hz");
    CHECK(cut[0].texts[1].text.ends_with("\xE2\x80\xA6"));
    CHECK(cut[0].box.width <= FigureStyle{}.tagWidth);
    // No room for a note, but for a label.
    reference.labelWidth = 45.0;
    REQUIRE(figure.setReference(id, reference));
    CHECK(tagNamed(figure.scene(), "4 Hz").has_value());
    // A note alone is what the tag says.
    reference.label.clear();
    reference.labelWidth = 0.0;
    reference.note = "alone";
    REQUIRE(figure.setReference(id, reference));
    CHECK(tagNamed(figure.scene(), "alone").has_value());
    // And nothing to say is no tag.
    reference.note.clear();
    REQUIRE(figure.setReference(id, reference));
    CHECK(tagsOf(figure.scene()).empty());
}

TEST_CASE("a tag's ink is read on its ground", "[tags]")
{
    Figure figure = waving();
    Reference reference = peak(50.0, 0.0, "a");
    reference.colour = Rgba::of(0.0, 0.36, 0.36);
    const int id = figure.addReference(reference);
    const auto ink = [&] { return tagsOf(figure.scene()).at(0).texts.at(0).colour; };
    CHECK(tagsOf(figure.scene()).at(0).ground == *reference.colour);
    CHECK(ink() == Rgba::of(1.0, 1.0, 1.0));
    reference.ground = Rgba::of(0.24, 0.86, 0.85);
    REQUIRE(figure.setReference(id, reference));
    CHECK(ink() == Rgba::of(0.0, 0.0, 0.0));
    reference.ink = Rgba::of(0.1, 0.2, 0.3);
    REQUIRE(figure.setReference(id, reference));
    CHECK(ink() == Rgba::of(0.1, 0.2, 0.3));
}

TEST_CASE("a reference on a line's axes is where the line is, and goes with it", "[tags]")
{
    Figure figure = waving();
    const std::vector<double> large(1001, 5000.0);
    std::vector<double> ramp;
    for (int i = 0; i <= 1000; ++i) {
        ramp.push_back(i * 10.0);
    }
    (void)figure.plot().addLine(ramp.data(), static_cast<long long>(ramp.size()));
    figure.plot().setLineIndexAxis(1, 0.0, 0.1);
    LineSettings own = figure.lineSettings(1);
    own.ownAxis = true;
    figure.setLineSettings(1, own);
    Reference half = peak(50.0, 5000.0, "half");
    const int common = figure.addReference(half);
    half.line = 1;
    const int its = figure.addReference(half);
    const auto markers = [&] { return figure.scene().marks(Mark::Kind::Marker); };
    // Far off the common axis, and in the middle of the line's own.
    REQUIRE(markers().size() == 1);
    const PaneRect area = figure.scene().area;
    CHECK(markers()[0].from.y() == Approx(area.y + area.height / 2.0).margin(1.0));
    // A fit takes in the y of one on the common axis, and only the x of one
    // on another.
    half.inFit = true;
    REQUIRE(figure.setReference(its, half));
    figure.resetView();
    CHECK(figure.scene().y.high < 10.0);
    // Moved, it moves along.
    own.shift = 1000.0;
    figure.setLineSettings(1, own);
    CHECK(markers()[0].from.y() > area.y + area.height / 2.0 + 10.0);
    own.visible = false;
    figure.setLineSettings(1, own);
    CHECK(markers().empty());
    own.visible = true;
    figure.setLineSettings(1, own);
    figure.removeLine(0);
    REQUIRE(figure.reference(its).has_value());
    CHECK(figure.reference(its)->line == 0);
    figure.removeLine(0);
    CHECK_FALSE(figure.reference(its).has_value());
    CHECK(figure.reference(common).has_value());
}

TEST_CASE("what is under the pointer is a tag, then a mark, then a stretch", "[tags]")
{
    using Part = ReferenceHit::Part;
    Figure figure = waving();
    const int region = figure.addReference(stretch(40.0, 60.0, "between"));
    const int point = figure.addReference(peak(50.0, 0.0, "peak"));
    const int rule = figure.addReference(tagged(Reference::Kind::YRule, 0.0, 0.5, "limit"));
    const Scene scene = figure.scene();
    const auto at = [&](double x, double y, double reach = 4.0) {
        const std::optional<ReferenceHit> hit = figure.referenceAt(x, y, reach);
        return hit ? std::pair{hit->id, hit->part} : std::pair{-1, Part::Mark};
    };
    const PaneRect tag = tagNamed(scene, "peak")->box;
    CHECK(at(tag.x + tag.width / 2.0, tag.y + 3.0) == std::pair{point, Part::Tag});
    const Point peakAt = *figure.pixelAt(50.0, 0.0);
    CHECK(at(peakAt.x() + 6.0, peakAt.y()) == std::pair{point, Part::Mark});
    CHECK(at(peakAt.x() + 30.0, peakAt.y() + 30.0) == std::pair{region, Part::Inside});
    CHECK(at(figure.pixelAt(40.0, 0.0)->x() - 3.0, peakAt.y() + 30.0) ==
          std::pair{region, Part::Mark});
    CHECK(at(figure.pixelAt(10.0, 0.5)->x(), figure.pixelAt(10.0, 0.5)->y() + 2.0) ==
          std::pair{rule, Part::Mark});
    CHECK(at(figure.pixelAt(10.0, 0.5)->x(), figure.pixelAt(10.0, 0.5)->y() + 20.0).first == -1);
    CHECK(at(2.0, 2.0).first == -1);
}

TEST_CASE("a flipped figure has the tags of x at the right and of y at the top", "[tags]")
{
    Figure figure = waving();
    FigureSettings settings = figure.settings();
    settings.flipped = true;
    figure.setSettings(settings);
    figure.addReference(tagged(Reference::Kind::XRule, 50.0, 0.0, "x"));
    figure.addReference(stretch(-0.5, 0.0, "y", false));
    const Scene scene = figure.scene();
    const PaneRect x = tagNamed(scene, "x")->box;
    CHECK(x.x + x.width > scene.area.x + scene.area.width - 5.0);
    CHECK(tagNamed(scene, "y")->box.y < scene.area.y + 5.0);
    checkApart(scene);
}

TEST_CASE("a tag is not on the legend", "[tags]")
{
    Figure figure = waving();
    FigureSettings settings = figure.settings();
    settings.legend = true;
    settings.legendCorner = Corner::TopRight;
    figure.setSettings(settings);
    figure.addReference(tagged(Reference::Kind::XRule, 97.0, 0.0, "under the legend"));
    const Scene scene = figure.scene();
    REQUIRE(scene.legendRect.width > 0.0);
    const std::optional<Drawn> tag = tagNamed(scene, "under the legend");
    REQUIRE(tag.has_value());
    CHECK_FALSE(overlap(tag->box, scene.legendRect));
}

TEST_CASE("ten thousand marks cost a frame no more labels than it can show", "[tags]")
{
    Figure figure = waving();
    int measured = 0;
    TextMeasure measure = figure.style().approximateMeasure();
    const auto width = measure.width;
    measure.width = [&measured, width](const std::string& text, TextRole role) {
        ++measured;
        return width(text, role);
    };
    figure.setMeasure(measure);
    for (int i = 0; i < 10000; ++i) {
        figure.addReference(peak(i * 0.01, std::sin(i * 0.7), std::to_string(i)));
    }
    const Scene scene = figure.scene();
    CHECK(scene.marks(Mark::Kind::Marker).size() == 10000);
    CHECK(tagsOf(scene).size() <= 200);
    CHECK(measured < 5000);
}

TEST_CASE("a box with no extent across is a line, and one with none at all is nothing", "[tags]")
{
    Figure figure = waving();
    Reference flat = stretch(20.0, 60.0, "");
    flat.y0 = flat.y1 = 0.5;
    flat.fill = Rgba{0.0, 0.5, 0.5, 0.2};
    // Those between the marks the figure has anyway.
    const auto drawn = [&] {
        std::vector<Mark> out;
        const Scene scene = figure.scene();
        for (const auto& marks : {scene.under, scene.over}) {
            std::copy_if(marks.begin(), marks.end(), std::back_inserter(out),
                         [](const Mark& mark) { return mark.layer == Mark::Layer::Data; });
        }
        return out;
    };
    REQUIRE(drawn().empty());
    const int id = figure.addReference(flat);
    const std::vector<Mark> line = drawn();
    REQUIRE(line.size() == 1);
    CHECK(line[0].kind == Mark::Kind::Segment);
    CHECK(line[0].from.y() == line[0].to.y());
    const PaneRect area = figure.scene().area;
    CHECK(std::abs(line[0].to.x() - line[0].from.x()) == Approx(area.width * 0.4).margin(1.0));
    // Upright, and flat on the other axis.
    std::swap(flat.x0, flat.y0);
    std::swap(flat.x1, flat.y1);
    flat.x0 = flat.x1 = 30.0;
    flat.y0 = -0.5;
    flat.y1 = 0.5;
    REQUIRE(figure.setReference(id, flat));
    REQUIRE(drawn().size() == 1);
    CHECK(drawn()[0].from.x() == drawn()[0].to.x());
    flat.y0 = 0.5;
    REQUIRE(figure.setReference(id, flat));
    CHECK(drawn().empty());
}
