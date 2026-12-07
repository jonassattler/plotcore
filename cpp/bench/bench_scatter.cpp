// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-License-Identifier: BSD-3-Clause

// What a scatter costs to build, and a frame of it to draw.
//
// The clouds are the ones that tell the walk's cases apart:
//
// - **uniform**: every cell of the pane holds points; the walk stops at nodes
//   the size of a cell, and what it visits is the pane's size.
// - **blob**: a bell in each coordinate, dense in the middle and sparse at the
//   edge, where the leaves are opened point by point.
// - **clusters**: a few dozen tight clusters, with points that stand at one
//   place thousands of times over -- nodes of no size, which fit any cell.
// - **decades**: uniform in the logarithm over six decades, on logarithmic
//   axes, for the tree built in axis positions.
//
// The gestures are a pan (three device pixels a frame, which walks only what it
// uncovers), a wheel going in and out (a new grid at every notch, walked whole)
// and a zoom across alone, the walk's worst case: a node fits a cell only when
// it fits the narrower of its sides.
//
// `--grid` draws a pairs grid instead: six parameters, every pair of them a
// bare figure (frame = bare, no gestures of the view), 36 a frame -- what
// metasim's design view draws, and what it costs a frame to draw them all,
// the first frame and every one after it.
//
// `--smoke` runs a little of it and fails on a count that is wrong. Durations
// are printed and never asserted.

#include "plotcore/Figure.hpp"

#ifdef PLOTCORE_BENCH_QT
#include "plotcore/qt/PlotWidget.hpp"

#include <QApplication>
#include <QImage>
#include <QPainter>
#endif

#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <vector>

namespace {

using namespace plotcore;
using Clock = std::chrono::steady_clock;

class Noise
{
public:
    explicit Noise(unsigned seed) : state_(seed) {}
    double operator()()
    {
        state_ = state_ * 1103515245u + 12345u;
        return static_cast<double>((state_ >> 16) & 0x7fff) / 32767.0;
    }

private:
    unsigned state_;
};

struct Cloud
{
    std::vector<double> x;
    std::vector<double> y;
};

Cloud uniform(long long count, unsigned seed)
{
    Noise noise(seed);
    Cloud c;
    c.x.resize(static_cast<std::size_t>(count));
    c.y.resize(static_cast<std::size_t>(count));
    for (std::size_t i = 0; i < c.x.size(); ++i) {
        c.x[i] = noise();
        c.y[i] = noise();
    }
    return c;
}

Cloud blob(long long count, unsigned seed)
{
    Noise noise(seed);
    Cloud c;
    c.x.resize(static_cast<std::size_t>(count));
    c.y.resize(static_cast<std::size_t>(count));
    for (std::size_t i = 0; i < c.x.size(); ++i) {
        c.x[i] = (noise() + noise() + noise() + noise()) / 4.0;
        c.y[i] = (noise() + noise() + noise() + noise()) / 4.0;
    }
    return c;
}

Cloud clusters(long long count, unsigned seed)
{
    Noise noise(seed);
    double cx[40];
    double cy[40];
    double spread[40];
    for (int k = 0; k < 40; ++k) {
        cx[k] = noise();
        cy[k] = noise();
        spread[k] = 0.001 + 0.03 * noise() * noise();
    }
    Cloud c;
    c.x.resize(static_cast<std::size_t>(count));
    c.y.resize(static_cast<std::size_t>(count));
    for (std::size_t i = 0; i < c.x.size(); ++i) {
        const int k = static_cast<int>(noise() * 39.0);
        const bool centre = i % 100 == 0;
        c.x[i] = cx[k] + (centre ? 0.0 : spread[k] * (noise() + noise() - 1.0));
        c.y[i] = cy[k] + (centre ? 0.0 : spread[k] * (noise() + noise() - 1.0));
    }
    return c;
}

Cloud decades(long long count, unsigned seed)
{
    Noise noise(seed);
    Cloud c;
    c.x.resize(static_cast<std::size_t>(count));
    c.y.resize(static_cast<std::size_t>(count));
    for (std::size_t i = 0; i < c.x.size(); ++i) {
        c.x[i] = std::pow(10.0, -3.0 + 6.0 * noise());
        c.y[i] = std::pow(10.0, -3.0 + 6.0 * noise());
    }
    return c;
}

struct Kind
{
    const char* name;
    Cloud (*make)(long long, unsigned);
    bool logarithmic;
};
const Kind kClouds[] = {
    {"uniform", uniform, false},
    {"blob", blob, false},
    {"clusters", clusters, false},
    {"decades", decades, true},
};

enum class Gesture
{
    Pan,
    Wheel,
    Across,
};

const char* nameOf(Gesture gesture)
{
    switch (gesture) {
    case Gesture::Wheel:
        return "wheel";
    case Gesture::Across:
        return "across";
    case Gesture::Pan:
        break;
    }
    return "pan";
}

struct Result
{
    double sceneMean = 0.0;
    double sceneWorst = 0.0;
    double paintMean = 0.0;
    double drawn = 0.0;
    double nodes = 0.0;
    double images = 0.0;
};

Result run(Figure& figure, const std::function<void(const Scene&)>& paint, Gesture gesture,
           int frames)
{
    figure.resetView();
    (void)figure.scene();
    const double x0 = figure.camera().viewMinX();
    const double x1 = figure.camera().viewMaxX();
    const double y0 = figure.camera().viewMinY();
    const double y1 = figure.camera().viewMaxY();
    const bool log = figure.settings().xLog;
    const auto along = [&](double from, double to, double at) {
        return log ? from * std::pow(to / from, at) : from + (to - from) * at;
    };
    // A window of the middle half, so a pan has somewhere to go.
    double left = along(x0, x1, 0.25);
    double right = along(x0, x1, 0.75);
    const double bottom = along(y0, y1, 0.25);
    const double top = along(y0, y1, 0.75);
    if (gesture == Gesture::Across) {
        right = along(left, right, 1.0 / 16.0); // sixteen times across, once up
    }
    figure.setViewRange(left, right, bottom, top);
    const Scene opening = figure.scene();
    const double column = 1.0 / std::max(opening.area.width, 1.0);

    Result result;
    const PointWalk before = figure.pointsWalked();
    for (int i = 1; i <= frames; ++i) {
        switch (gesture) {
        case Gesture::Pan:
        case Gesture::Across: {
            const double step = 3.0 * static_cast<double>(i) * column;
            figure.setViewRange(along(left, right, step), along(left, right, 1.0 + step), bottom,
                                top);
            break;
        }
        case Gesture::Wheel: {
            const double scale = i % 2 == 0 ? 1.0 : 0.8;
            figure.setViewRange(left, along(left, right, scale), bottom, top);
            break;
        }
        }
        const auto start = Clock::now();
        const Scene scene = figure.scene();
        const auto built = Clock::now();
        paint(scene);
        const auto painted = Clock::now();
        const double took = std::chrono::duration<double, std::milli>(built - start).count();
        result.sceneMean += took;
        result.sceneWorst = std::max(result.sceneWorst, took);
        result.paintMean += std::chrono::duration<double, std::milli>(painted - built).count();
        for (const DrawnLine& line : scene.lines) {
            result.images += line.image.has_value() ? 1.0 : 0.0;
        }
    }
    const auto each = static_cast<double>(frames);
    result.sceneMean /= each;
    result.paintMean /= each;
    result.images /= each;
    result.drawn = static_cast<double>(figure.pointsWalked().drawn - before.drawn) / each;
    result.nodes = static_cast<double>(figure.pointsWalked().nodes - before.nodes) / each;
    return result;
}

void setUp(Figure& figure, const Kind& kind, PointDrawing drawing)
{
    FigureSettings settings = figure.settings();
    settings.pointDrawing = drawing;
    settings.xLog = kind.logarithmic;
    settings.yLog = kind.logarithmic;
    settings.cursor = false;
    settings.legend = false;
    settings.colourBar = false;
    figure.setSettings(settings);
}

/// A pairs grid: `parameters` columns of `rows` samples each, a bare figure
/// `cell` pixels square for every pair, the column's parameter along x and
/// the row's up y.
struct PairsGrid
{
    double cell = 0.0;
    std::vector<std::vector<double>> columns;
    std::vector<std::unique_ptr<Figure>> cells;
};

PairsGrid pairsGrid(int parameters, long long rows, double cell)
{
    PairsGrid grid;
    grid.cell = cell;
    Noise noise(23);
    for (int p = 0; p < parameters; ++p) {
        std::vector<double> column(static_cast<std::size_t>(rows));
        for (double& value : column) {
            // Each parameter leans on the one before, so some cells are a band
            // and some a square.
            const double own = noise();
            value = p == 0 ? own : 0.5 * own + 0.5 * grid.columns.back()[&value - column.data()];
        }
        grid.columns.push_back(std::move(column));
    }
    for (int row = 0; row < parameters; ++row) {
        for (int column = 0; column < parameters; ++column) {
            auto figure = std::make_unique<Figure>();
            figure->setSize(cell, cell, 1.0);
            const std::vector<double>& x = grid.columns[static_cast<std::size_t>(column)];
            const std::vector<double>& y = grid.columns[static_cast<std::size_t>(row)];
            (void)figure->plot().addPoints(x.data(), y.data(), rows);
            FigureSettings settings = figure->settings();
            settings.frame = FrameKind::Bare;
            settings.viewGestures = false;
            settings.legend = false;
            settings.cursor = false;
            settings.grid = GridMode::None;
            figure->setSettings(settings);
            grid.cells.push_back(std::move(figure));
        }
    }
    return grid;
}

struct GridResult
{
    double firstMs = 0.0;
    double steadyMs = 0.0;
    double firstNodes = 0.0;
    double steadyNodes = 0.0;
    double drawn = 0.0;
    int bare = 0;
};

/// The grid's first frame, then `frames` more with nothing changed, each
/// frame a scene of every cell.
GridResult runGrid(PairsGrid& grid, const std::function<void(const Scene&)>& paint, int frames)
{
    GridResult result;
    const auto frame = [&](bool first) {
        const auto start = Clock::now();
        double nodes = 0.0;
        for (const std::unique_ptr<Figure>& figure : grid.cells) {
            const PointWalk before = figure->pointsWalked();
            const Scene scene = figure->scene();
            paint(scene);
            nodes += static_cast<double>(figure->pointsWalked().nodes - before.nodes);
            if (first) {
                result.drawn += static_cast<double>(figure->pointsWalked().drawn - before.drawn);
                const double rule = figure->style().ruleWidth;
                result.bare += scene.area.x == 0.0 && scene.area.y == 0.0 &&
                                       scene.area.width == grid.cell - rule &&
                                       scene.area.height == grid.cell - rule
                                   ? 1
                                   : 0;
            }
        }
        return std::pair{std::chrono::duration<double, std::milli>(Clock::now() - start).count(),
                         nodes};
    };
    const auto [firstMs, firstNodes] = frame(true);
    result.firstMs = firstMs;
    result.firstNodes = firstNodes;
    for (int i = 0; i < frames; ++i) {
        const auto [ms, nodes] = frame(false);
        result.steadyMs += ms / frames;
        result.steadyNodes += nodes / frames;
    }
    return result;
}

/// A little of it, failing on a count that is wrong.
int smoke()
{
    int failures = 0;
    const auto expect = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        failures += ok ? 0 : 1;
    };
    const auto none = [](const Scene&) {};
    Figure figure;
    figure.setSize(800.0, 400.0);
    const Cloud cloud = uniform(1000000, 9);
    (void)figure.plot().addPoints(cloud.x.data(), cloud.y.data(), 1000000);
    setUp(figure, kClouds[0], PointDrawing::Adaptive);
    const Result wheel = run(figure, none, Gesture::Wheel, 10);
    const Result pan = run(figure, none, Gesture::Pan, 10);
    std::printf("uniform, a million points: %.0f nodes a frame zooming, %.0f panning\n",
                wheel.nodes, pan.nodes);
    const double cells = 800.0 * 400.0;
    expect(wheel.drawn <= cells, "no more points drawn than the pane has cells");
    expect(wheel.nodes <= 5.0 * cells, "a frame walked whole visits the pane, not the points");
    expect(pan.nodes * 4.0 < wheel.nodes, "a pan walks only what it uncovers");
    expect(pan.images == 1.0, "a dense cloud is an image");
    Figure few;
    few.setSize(800.0, 400.0);
    const Cloud sparse = uniform(1000, 11);
    (void)few.plot().addPoints(sparse.x.data(), sparse.y.data(), 1000);
    setUp(few, kClouds[0], PointDrawing::Adaptive);
    const Result dots = run(few, none, Gesture::Pan, 5);
    expect(dots.images == 0.0 && dots.drawn > 100.0, "a sparse one is markers");

    PairsGrid grid = pairsGrid(6, 5000, 120.0);
    const GridResult pairs = runGrid(grid, none, 3);
    std::printf("a pairs grid of 36: %.0f nodes the first frame, %.0f a frame after it\n",
                pairs.firstNodes, pairs.steadyNodes);
    expect(pairs.bare == 36, "every cell of the grid is its pane, bare");
    expect(pairs.firstNodes <= 36.0 * 5.0 * 120.0 * 120.0,
           "the grid's first frame visits its panes, not its points");
    expect(pairs.drawn > 0.0 && pairs.drawn <= 36.0 * 5000.0, "...and draws its points");
    std::printf(failures == 0 ? "all counts as they should be\n" : "%d counts wrong\n", failures);
    return failures == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char** argv)
{
#ifdef PLOTCORE_BENCH_QT
    QApplication application(argc, argv);
#endif
    bool quick = false;
    bool pairs = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--smoke") == 0) {
            return smoke();
        }
        quick = quick || std::strcmp(argv[i], "--quick") == 0;
        pairs = pairs || std::strcmp(argv[i], "--grid") == 0;
    }
    if (pairs) {
        std::printf("A pairs grid of six parameters, 36 bare figures of 160 by 160, in ms a\n"
                    "frame of all of them: the first, and one with nothing changed.\n\n");
        std::printf("%9s %9s %9s %11s %11s %9s\n", "rows", "first", "steady", "nodes first",
                    "nodes after", "drawn");
        for (const long long rows : {1000LL, 10000LL, 100000LL}) {
            PairsGrid grid = pairsGrid(6, rows, 160.0);
#ifdef PLOTCORE_BENCH_QT
            plotcore::qt::PlotWidget host;
            QImage image(160, 160, QImage::Format_ARGB32_Premultiplied);
            const std::function<void(const Scene&)> paint = [&](const Scene& scene) {
                QPainter painter(&image);
                host.paintScene(painter, scene);
            };
#else
            const std::function<void(const Scene&)> paint = [](const Scene&) {};
#endif
            const GridResult r = runGrid(grid, paint, quick ? 5 : 20);
            std::printf("%9lld %9.2f %9.2f %11.0f %11.0f %9.0f\n", rows, r.firstMs, r.steadyMs,
                        r.firstNodes, r.steadyNodes, r.drawn);
            std::fflush(stdout);
        }
        return 0;
    }
    const int width = 1100;
    const int height = 480;
    const long long sizes[] = {1000000, 10000000};
    std::printf("A scatter on a pane %d by %d, in ms. build: the tree. nodes: what a frame\n"
                "visits. drawn: the points it draws. image: the share of frames drawn as one.\n\n",
                width, height);
    std::printf("%-9s %9s %-9s %-7s %8s %8s %8s %8s %8s %9s %9s %6s\n", "cloud", "points",
                "drawing", "gesture", "build", "scene", "worst", "paint", "total", "nodes", "drawn",
                "image");
    for (const Kind& kind : kClouds) {
        for (const long long size : sizes) {
            if (quick && size > 1000000) {
                continue;
            }
            const Cloud cloud = kind.make(size, 17);
#ifdef PLOTCORE_BENCH_QT
            plotcore::qt::PlotWidget host;
            Figure& figure = host.figure();
            QImage image(width, height, QImage::Format_ARGB32_Premultiplied);
            const std::function<void(const Scene&)> paint = [&](const Scene& scene) {
                QPainter painter(&image);
                host.paintScene(painter, scene);
            };
#else
            Figure figure;
            const std::function<void(const Scene&)> paint = [](const Scene&) {};
#endif
            figure.setSize(width, height, 1.0);
            const auto start = Clock::now();
            (void)figure.plot().addPoints(cloud.x.data(), cloud.y.data(), size);
            const double built =
                std::chrono::duration<double, std::milli>(Clock::now() - start).count();
            for (const PointDrawing drawing : {PointDrawing::Adaptive, PointDrawing::Markers}) {
                setUp(figure, kind, drawing);
                for (const Gesture gesture : {Gesture::Pan, Gesture::Wheel, Gesture::Across}) {
                    const Result r = run(figure, paint, gesture, quick ? 5 : 20);
                    std::printf("%-9s %9lld %-9s %-7s %8.1f %8.2f %8.2f %8.2f %8.2f %9.0f %9.0f "
                                "%6.2f\n",
                                kind.name, size, pointDrawingName(drawing), nameOf(gesture), built,
                                r.sceneMean, r.sceneWorst, r.paintMean, r.sceneMean + r.paintMean,
                                r.nodes, r.drawn, r.images);
                    std::fflush(stdout);
                }
            }
        }
    }
    return 0;
}
