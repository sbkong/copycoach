// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/score/chordbands.h"

#include <algorithm>

namespace cc::ui
{

namespace
{

constexpr double padPx = 3.0; // around the chord name, above and below, and before a name that starts mid-bar
constexpr double gapPx = 2.0; // between a band and the next, so two chords of one colour still read as two

using RectFor = std::function<std::optional<QRectF>(const std::string &)>;

/// A bar's chords in the order they sound, each with its drawn name.
struct Named {
    const model::ChordSymbol *chord = nullptr;
    QRectF name;
};

std::vector<Named> namedChords(const model::Measure &measure, const RectFor &rectFor)
{
    std::vector<Named> named;
    for (const model::ChordSymbol &chord : measure.chords) {
        if (const std::optional<QRectF> name = rectFor("h-" + chord.id)) {
            named.push_back({&chord, *name});
        }
    }
    std::ranges::sort(named, {}, [](const Named &each) {
        return each.chord->tick;
    });
    return named;
}

/// The bands of one bar: from the bar's left edge for a chord on the downbeat, else from just before its name; to
/// just before the next name, else to the bar's right edge.
void addBarBands(std::vector<ChordBand> &bands,
                 const QRectF &bar,
                 const std::vector<Named> &named,
                 const ChordColors &colors)
{
    for (std::size_t i = 0; i < named.size(); ++i) {
        const auto color = colors.find(named[i].chord->id);
        if (color == colors.end()) {
            continue;
        }
        const QRectF &name = named[i].name;
        const double left = named[i].chord->tick == 0 ? bar.left() : name.left() - padPx;
        const double right = i + 1 < named.size() ? named[i + 1].name.left() - padPx : bar.right();
        const QRectF rect(left, name.top() - padPx, right - left - gapPx, name.height() + (2.0 * padPx));
        if (rect.width() > 0.0) {
            bands.push_back({rect, color->second});
        }
    }
}

/// Names differ a little in height (a flat sign, a slash): the bands of one row take the row's highest top and
/// lowest bottom. A band belongs to the row of the band before it when the two overlap vertically.
void levelRows(std::vector<ChordBand> &bands)
{
    std::ranges::sort(bands, {}, [](const ChordBand &band) {
        return band.rect.top();
    });
    std::size_t first = 0;
    while (first < bands.size()) {
        const double top = bands[first].rect.top();
        double bottom = bands[first].rect.bottom();
        std::size_t last = first;
        while (last + 1 < bands.size() && bands[last + 1].rect.top() < bottom) {
            ++last;
            bottom = std::max(bottom, bands[last].rect.bottom());
        }
        for (std::size_t i = first; i <= last; ++i) {
            bands[i].rect.setTop(top);
            bands[i].rect.setBottom(bottom);
        }
        first = last + 1;
    }
}

} // namespace

std::vector<ChordBand> layoutChordBands(const model::Score &score, const ChordColors &colors, const RectFor &rectFor)
{
    std::vector<ChordBand> bands;
    if (colors.empty()) {
        return bands;
    }
    for (const model::Measure &measure : score.measures) {
        const std::optional<QRectF> bar = rectFor("m-" + measure.id);
        if (bar) {
            addBarBands(bands, *bar, namedChords(measure, rectFor), colors);
        }
    }
    levelRows(bands);
    return bands;
}

} // namespace cc::ui
