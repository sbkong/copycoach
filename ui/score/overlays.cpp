// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/score/overlays.h"

#include "core/theory/chordsymbol.h"

#include "core/model/locate.h"
#include "ui/theme/theme.h"

#include <QPen>

#include <algorithm>
#include <optional>
#include <utility>

namespace cc::ui
{

namespace
{

constexpr int playheadWidthPx = 3; // score-data-path.md section 6
constexpr float playheadAlpha = 0.75F;
constexpr double blockPadPx = 3.0; // a block of beats starts and ends this far before a note's left edge
constexpr int cursorWidthPx = 2;
constexpr double selectionAlpha = 0.25;
constexpr double chordRisePx = 4.0; // the predicted symbol's baseline above the measure box
constexpr float noteAlpha = 0.55F;
constexpr double noteMinWidthPx = 2.0;
constexpr int noteMarginMidi = 2; // air above and below the predicted range

/// The measure's box, which spans every staff of its system: the vertical extent for lines.
std::optional<QRectF> measureRect(const OverlayContext &ctx, std::size_t measure)
{
    return ctx.rectFor("m-" + ctx.score->measures[measure].id);
}

const model::Beat *beatAt(const model::Score &score, const BeatLocation &at)
{
    if (at.measure >= score.measures.size()) {
        return nullptr;
    }
    for (const model::Beat &beat : score.measures[at.measure].beats) {
        if (beat.track == at.track && beat.voice == at.voice && beat.tick == at.tick) {
            return &beat;
        }
    }
    return nullptr;
}

void unite(std::optional<QRectF> &box, const std::optional<QRectF> &rect)
{
    if (rect) {
        box = box ? box->united(*rect) : *rect;
    }
}

/// The beat as engraved: its tabGrp or chord/rest element, else the union of its notes (a TAB tabGrp draws nothing
/// itself; the strip's notation has no beat element). User 2026-12-06: the TAB line slid across the bar in
/// proportion instead of standing on the fret numbers.
std::optional<QRectF> beatBox(const OverlayContext &ctx, const model::Beat &beat)
{
    for (const char *prefix : {"b-", "bs-"}) {
        if (const auto rect = ctx.rectFor(prefix + beat.id)) {
            return rect;
        }
    }
    std::optional<QRectF> box;
    for (const model::Note &note : beat.notes) {
        unite(box, ctx.rectFor("ns-" + note.id));
        unite(box, ctx.rectFor("n-" + note.id));
    }
    return box;
}

/// The left edge of the beat that starts at an absolute tick, if it is drawn.
std::optional<double> beatLeftAt(const OverlayContext &ctx, model::Tick tick)
{
    const auto at = model::locateBeat(*ctx.score, tick, ctx.session->playheadTrack);
    const auto box = at && at->startTick == tick ? beatBox(ctx, *at->beat) : std::nullopt;
    return box ? std::optional(box->left()) : std::nullopt;
}

/// A measure's box widened to the height of its whole row: the union of the boxes of the measures on the same row
/// (a single measure's box is only as tall as its own notes). The playhead keeps one height past every barline
/// with it, and a selected block is one even band.
QRectF rowExtent(const OverlayContext &ctx, const QRectF &system)
{
    QRectF extent = system;
    for (const model::Measure &measure : ctx.score->measures) {
        const auto box = ctx.rectFor("m-" + measure.id);
        if (box && box->top() < system.bottom() && box->bottom() > system.top()) { // same row
            extent.setTop(std::min(extent.top(), box->top()));
            extent.setBottom(std::max(extent.bottom(), box->bottom()));
        }
    }
    return extent;
}

/// Selection: the measures' boxes at their row's height, filled with the selection color: a block like Guitar
/// Pro's, even along each line (user 2026-12-16).
class SelectionOverlay final : public IScoreOverlay
{
public:
    void paint(QPainter &painter, const OverlayContext &ctx) override
    {
        if (!ctx.session->selectedMeasures && !ctx.session->selectedTicks) {
            return;
        }
        QColor fill = ctx.theme->color(theme::Token::SelectionColor);
        fill.setAlphaF(selectionAlpha);
        painter.setPen(Qt::NoPen);
        painter.setBrush(fill);
        if (ctx.session->selectedMeasures) {
            paintMeasures(painter, ctx, ctx.session->selectedMeasures->first, ctx.session->selectedMeasures->second);
        }
        if (ctx.session->selectedTicks) {
            paintBeats(painter, ctx, ctx.session->selectedTicks->first, ctx.session->selectedTicks->second);
        }
    }

private:
    static void paintMeasures(QPainter &painter, const OverlayContext &ctx, std::size_t from, std::size_t to)
    {
        for (std::size_t m = from; m <= to && m < ctx.score->measures.size(); ++m) {
            if (const auto rect = measureRect(ctx, m)) {
                painter.drawRect(rowExtent(ctx, *rect));
            }
        }
    }

    /// Where a bar's music begins for a block: its left edge inside a line, but for the bar a line starts with, its
    /// first note, past the clef, the key and the time signature, which are no part of what is selected (user
    /// 2026-12-16).
    static double notesLeft(const OverlayContext &ctx, std::size_t measure, const QRectF &bar)
    {
        const auto before = measure > 0 ? measureRect(ctx, measure - 1) : std::nullopt;
        const bool startsRow = !before || before->bottom() <= bar.top() || before->top() >= bar.bottom();
        const auto first = startsRow ? beatLeftAt(ctx, ctx.score->measureStartTick(measure)) : std::nullopt;
        return first ? *first - blockPadPx : bar.left();
    }

    /// A block of beats, bar by bar: within a bar from the beat the block starts on (the bar's left when it started
    /// earlier) to the beat it ends before (the bar's right when it runs on), a little clear of the note it starts
    /// with.
    static void paintBeats(QPainter &painter, const OverlayContext &ctx, model::Tick from, model::Tick to)
    {
        for (std::size_t m = 0; m < ctx.score->measures.size(); ++m) {
            const model::Tick start = ctx.score->measureStartTick(m);
            const model::Tick end = start + model::measureTicks(ctx.score->timeSigAt(m));
            const auto bar = start < to && end > from ? measureRect(ctx, m) : std::nullopt;
            if (!bar) {
                continue;
            }
            const auto first = from > start ? beatLeftAt(ctx, from) : std::nullopt;
            const auto last = to < end ? beatLeftAt(ctx, to) : std::nullopt;
            const double left = first ? *first - blockPadPx : notesLeft(ctx, m, *bar);
            const double right = last ? *last - blockPadPx : bar->right();
            const QRectF row = rowExtent(ctx, *bar);
            painter.drawRect(QRectF(left, row.top(), right - left, row.height()));
        }
    }
};

/// Where a predicted chord's text starts: above the measure box, across it in proportion to the tick.
std::optional<QPointF> chordPoint(const OverlayContext &ctx, const model::PredictedItem &item)
{
    const auto measure = model::measureAtTick(*ctx.score, item.tick);
    if (!measure) {
        return std::nullopt;
    }
    const auto rect = measureRect(ctx, *measure);
    if (!rect) {
        return std::nullopt;
    }
    const auto length = static_cast<double>(model::measureTicks(ctx.score->timeSigAt(*measure)));
    const auto offset = static_cast<double>(item.tick - ctx.score->measureStartTick(*measure));
    const double fraction = length > 0.0 ? std::clamp(offset / length, 0.0, 1.0) : 0.0;
    return QPointF(rect->left() + (rect->width() * fraction), rect->top() - chordRisePx);
}

/// Predicted notes (copy-spec.md section 4 "음", C-6): a bar per note inside the measure box it falls in,
/// x by tick and duration, y by pitch over the range of all predicted notes (a measure-aligned piano roll
/// rather than engraved notes: the layer never enters the MEI, notes enter through copy.predict.accept).
class PredictedNotesOverlay final : public IScoreOverlay
{
public:
    void paint(QPainter &painter, const OverlayContext &ctx) override
    {
        const std::vector<model::PredictedItem> &notes = ctx.session->predictedNotes;
        if (notes.empty()) {
            return;
        }
        int low = 127;
        int high = 0;
        for (const model::PredictedItem &item : notes) {
            low = std::min(low, static_cast<int>(item.midi.value_or(low)));
            high = std::max(high, static_cast<int>(item.midi.value_or(high)));
        }
        low -= noteMarginMidi;
        high += noteMarginMidi;
        QColor fill = ctx.theme->color(theme::Token::PredictionColor);
        fill.setAlphaF(noteAlpha);
        painter.setPen(Qt::NoPen);
        painter.setBrush(fill);
        for (const model::PredictedItem &item : notes) {
            if (const auto rect = noteRect(ctx, item, low, high)) {
                painter.drawRect(*rect);
            }
        }
    }

private:
    static std::optional<QRectF>
    noteRect(const OverlayContext &ctx, const model::PredictedItem &item, int low, int high)
    {
        const auto measure = model::measureAtTick(*ctx.score, item.tick);
        if (!measure || !item.midi) {
            return std::nullopt;
        }
        const auto box = measureRect(ctx, *measure);
        if (!box) {
            return std::nullopt;
        }
        const auto length = static_cast<double>(model::measureTicks(ctx.score->timeSigAt(*measure)));
        const auto offset = static_cast<double>(item.tick - ctx.score->measureStartTick(*measure));
        const double x0 = box->left() + (box->width() * std::clamp(offset / length, 0.0, 1.0));
        const double width = std::max(noteMinWidthPx, box->width() * static_cast<double>(item.dur) / length);
        const double rowHeight = box->height() / static_cast<double>(high - low);
        const double y = box->top() + ((high - static_cast<int>(*item.midi)) * rowHeight);
        return QRectF(x0, y, std::min(width, box->right() - x0), rowHeight);
    }
};

/// Predicted chords (copy-spec.md section 4 "코드", C-6): the symbols in the prediction colour above the
/// measure they fall in; a view of the grey layer only, symbols enter the score through copy.predict.accept.
class PredictedChordsOverlay final : public IScoreOverlay
{
public:
    void paint(QPainter &painter, const OverlayContext &ctx) override
    {
        if (ctx.session->predictedChords.empty()) {
            return;
        }
        painter.setPen(ctx.theme->color(theme::Token::PredictionColor));
        painter.setFont(ctx.theme->font(theme::TypeStyle::BodyStrong));
        for (const model::PredictedItem &item : ctx.session->predictedChords) {
            if (const auto at = chordPoint(ctx, item)) {
                painter.drawText(*at, QString::fromStdString(theory::displayChordSymbol(item.text)));
            }
        }
    }
};

/// An empty slot (no beat there yet) is shown at the measure's right edge, as wide as a tab digit.
std::optional<QRectF> emptySlotRect(const OverlayContext &ctx, const BeatLocation &at)
{
    constexpr double slotWidth = 12.0;
    constexpr double slotMargin = 6.0;
    const auto measure = measureRect(ctx, at.measure);
    if (!measure) {
        return std::nullopt;
    }
    return QRectF(measure->right() - slotMargin - slotWidth, measure->top(), slotWidth, measure->height());
}

/// Cursor: the beat's TAB group outlined in the voice color.
class CursorOverlay final : public IScoreOverlay
{
public:
    void paint(QPainter &painter, const OverlayContext &ctx) override
    {
        if (!ctx.session->cursor) {
            return;
        }
        const model::Beat *beat = beatAt(*ctx.score, *ctx.session->cursor);
        const auto rect = beat != nullptr ? ctx.rectFor("b-" + beat->id) : emptySlotRect(ctx, *ctx.session->cursor);
        if (!rect) {
            return;
        }
        const theme::Token token = ctx.session->cursor->voice == 2 ? theme::Token::ScoreCursorVoice2Color
                                                                   : theme::Token::ScoreCursorVoice1Color;
        painter.setPen(QPen(ctx.theme->color(token), cursorWidthPx));
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(rect->adjusted(-cursorWidthPx, -cursorWidthPx, cursorWidthPx, cursorWidthPx));
    }
};

/// Playhead: a vertical line through the system that stands against the left of each note at the moment the note
/// starts (touching the notehead, not on it) and
/// moves evenly from there to the next note (user 2026-12-16: sweeping the bar at one speed, the line was on the
/// first note and further off every note after it, since engraved spacing is not proportional to time; and the
/// line is to stand in front of the note, not on it). From a bar's last note it runs on to the next bar's first
/// note, so it does not jump at a barline (the trouble of 2026-12-07).
class PlayheadOverlay final : public IScoreOverlay
{
public:
    void paint(QPainter &painter, const OverlayContext &ctx) override
    {
        const std::optional<model::Tick> playhead = ctx.session->playheadTick;
        if (!playhead) {
            return;
        }
        const auto line = playheadLine(ctx, *playhead);
        if (!line) {
            return;
        }
        const auto [x, system] = *line;
        QColor ink = ctx.theme->color(theme::Token::PlayheadColor);
        ink.setAlphaF(playheadAlpha);
        painter.setPen(QPen(ink, playheadWidthPx));
        painter.drawLine(QPointF(x, system.top()), QPointF(x, system.bottom()));
    }

private:
    using Line = std::pair<double, QRectF>; // x and the system box it crosses

    /// Where the line stands for a beat: against the left of its engraving, its own width outside it, so it touches
    /// the notehead and covers none of it (user 2026-12-16).
    static std::optional<double> beatX(const OverlayContext &ctx, const model::Beat &beat)
    {
        const auto box = beatBox(ctx, beat);
        return box ? std::optional(box->left() - (playheadWidthPx / 2.0)) : std::nullopt;
    }

    /// The x of a measure's first beat (where its notes begin, past the clef), or the measure's left when it has
    /// no beat of the track.
    static double measureStartX(const OverlayContext &ctx, std::size_t measure, const QRectF &system)
    {
        const auto located =
            model::locateBeat(*ctx.score, ctx.score->measureStartTick(measure), ctx.session->playheadTrack);
        const auto x = located && located->measure == measure ? beatX(ctx, *located->beat) : std::nullopt;
        return x.value_or(system.left());
    }

    /// Where the line is heading from the beat it stands at: the next beat of the bar, else the next bar's first
    /// beat when that bar is on the same row, else the bar's right end.
    static double nextX(const OverlayContext &ctx, const model::LocatedBeat &at, const QRectF &system)
    {
        const model::Tick barEnd =
            ctx.score->measureStartTick(at.measure) + model::measureTicks(ctx.score->timeSigAt(at.measure));
        if (at.nextTick < barEnd) {
            const auto next = model::locateBeat(*ctx.score, at.nextTick, ctx.session->playheadTrack);
            const auto x = next ? beatX(ctx, *next->beat) : std::nullopt;
            return x.value_or(system.right());
        }
        const std::size_t after = at.measure + 1;
        if (after < ctx.score->measures.size()) {
            // "same row" is a vertical overlap, not an equal top: a measure box's top is its tallest note
            if (const auto row = measureRect(ctx, after);
                row && row->top() < system.bottom() && row->bottom() > system.top()) {
                return measureStartX(ctx, after, *row);
            }
        }
        return system.right();
    }

    static std::optional<Line> playheadLine(const OverlayContext &ctx, model::Tick playhead)
    {
        const auto measure = model::measureAtTick(*ctx.score, playhead);
        const auto system = measure ? measureRect(ctx, *measure) : std::nullopt;
        if (!system) {
            return std::nullopt;
        }
        const auto at = model::locateBeat(*ctx.score, playhead, ctx.session->playheadTrack);
        const auto from = at && at->measure == *measure ? beatX(ctx, *at->beat) : std::nullopt;
        if (!from) { // a bar with nothing of the track in it: across its box in proportion to the time
            const auto barTicks = static_cast<double>(model::measureTicks(ctx.score->timeSigAt(*measure)));
            const auto into = static_cast<double>(playhead - ctx.score->measureStartTick(*measure));
            const double part = barTicks > 0.0 ? std::clamp(into / barTicks, 0.0, 1.0) : 0.0;
            return Line{system->left() + (system->width() * part), rowExtent(ctx, *system)};
        }
        const auto length = static_cast<double>(at->nextTick - at->startTick);
        const auto offset = static_cast<double>(playhead - at->startTick);
        const double fraction = length > 0.0 ? std::clamp(offset / length, 0.0, 1.0) : 0.0;
        return Line{*from + ((nextX(ctx, *at, *system) - *from) * fraction), rowExtent(ctx, *system)};
    }
};

} // namespace

std::vector<std::unique_ptr<IScoreOverlay>> standardOverlays()
{
    std::vector<std::unique_ptr<IScoreOverlay>> overlays;
    overlays.push_back(std::make_unique<SelectionOverlay>());
    overlays.push_back(std::make_unique<PredictedNotesOverlay>());
    overlays.push_back(std::make_unique<PredictedChordsOverlay>());
    overlays.push_back(std::make_unique<CursorOverlay>());
    overlays.push_back(std::make_unique<PlayheadOverlay>());
    return overlays;
}

} // namespace cc::ui
