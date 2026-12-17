// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/model/score.h"
#include "ui/score/chordbands.h"
#include "ui/score/overlays.h"
#include "ui/score/scoredocument.h"

#include <QAbstractScrollArea>

#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace cc::ui
{

class Theme;

/// The copy workspace's centre: pages of the engraved score stacked vertically, drawn from ScoreDocument's
/// cached pictures, overlays (selection, cursor, playhead) on top, the empty state of states.md section 3
/// when nothing is loaded. Page width follows the viewport, zoom is a painter scale. Click = cursor on the
/// beat, shift + click = extend the measure selection, double click = seek there.
class ScoreView final : public QAbstractScrollArea
{
    Q_OBJECT
public:
    static constexpr double minZoom = 0.5;
    static constexpr double maxZoom = 3.0;

    ScoreView(const Theme &theme, const std::filesystem::path &verovioResources, QWidget *parent = nullptr);
    ~ScoreView() override;
    Q_DISABLE_COPY_MOVE(ScoreView)

    void setScore(const model::Score &score);
    /// A new version of the same score (an edit): re-engraves, keeps cursor, selection and playhead.
    void updateScore(const model::Score &score);
    /// How the next setScore / updateScore writes the MEI (TAB only for the routine strip).
    void setMeiOptions(const score::MeiOptions &options);
    [[nodiscard]] const score::MeiOptions &meiOptions() const;
    /// The routine strip (2026-11-29): no focus, no scroll bars; a click only reports its measure
    /// (measureClicked / measureDoubleClicked) instead of moving the editor cursor.
    void setStripMode(bool on);
    void clear();
    [[nodiscard]] bool hasScore() const;
    [[nodiscard]] const model::Score &score() const;
    [[nodiscard]] int pageCount() const;

    void setZoom(double factor);
    [[nodiscard]] double zoom() const;

    // session state the overlays draw
    void setBeatCursor(std::optional<BeatLocation> cursor);
    [[nodiscard]] std::optional<BeatLocation> beatCursor() const;
    void setCursorString(int string);
    void setSelectedMeasures(std::optional<std::pair<std::size_t, std::size_t>> range);
    [[nodiscard]] std::optional<std::pair<std::size_t, std::size_t>> selectedMeasures() const;
    /// Strip mode: a block of beats, from the start of its first beat to the end of its last (absolute ticks). A
    /// drag over notes, or Shift + click, makes one; a plain click drops it. Emits selectionChanged.
    void setSelectedTicks(std::optional<std::pair<model::Tick, model::Tick>> range);
    [[nodiscard]] std::optional<std::pair<model::Tick, model::Tick>> selectedTicks() const;
    /// Absolute tick while playing, nullopt hides the playhead.
    void setPlayheadTick(std::optional<model::Tick> tick);
    /// The grey chord layer (absolute ticks, text = symbol); empty hides it.
    void setPredictedChords(std::vector<model::PredictedItem> chords);
    /// The grey note layer (absolute tick + dur, midi); empty hides it.
    void setPredictedNotes(std::vector<model::PredictedItem> notes);
    [[nodiscard]] const ScoreSession &session() const;
    /// Colour behind the chord names, by chord id (chordbands.h): a band from each chord to the next. Empty = none.
    void setChordColors(ChordColors colors);
    [[nodiscard]] std::vector<ChordBand> chordBands(); // where they are drawn now, in viewport pixels
    /// Sections picked, by section id: a check in the box before each one's line and a veil over the bars of the
    /// others, so what is picked stands out (rhythm.md section 19). Empty = nothing checked.
    void setPickedSections(std::set<std::string> ids);
    /// Strip mode: every section's line gets a handle (a small check box in the margin before it), and a click
    /// there says sectionClicked instead of moving the playhead.
    void setSectionPicking(bool on);
    /// The margin before a section's line that takes the click, in viewport pixels, if the line is drawn.
    [[nodiscard]] std::optional<QRectF> sectionHeadRect(std::size_t section);
    /// The section whose line's head is at the point.
    [[nodiscard]] std::optional<std::size_t> sectionHeadAt(QPoint viewportPoint);

    /// An element's rectangle in viewport pixels (all pages, current scroll and zoom), if drawn.
    [[nodiscard]] std::optional<QRectF> rectFor(const std::string &id);
    /// The element of that class under a viewport point; empty when none.
    [[nodiscard]] std::string elementAt(QPoint viewportPoint, const QString &className);
    /// The beat whose TAB group lies under the point, if any.
    [[nodiscard]] std::optional<BeatLocation> beatAt(QPoint viewportPoint);
    /// The beat of the measure whose engraving is horizontally nearest to the point (strip clicks beside a note).
    [[nodiscard]] std::optional<BeatLocation> nearestBeatIn(std::size_t measure, QPoint viewportPoint);
    /// The measure whose box holds the point (a click between the notes of a bar still means that bar).
    [[nodiscard]] std::optional<std::size_t> measureAt(QPoint viewportPoint);

    [[nodiscard]] ScoreDocument &document();

signals:
    void cursorChanged();
    void focusChanged(bool focused); // the editor context follows it
    void selectionChanged();
    void seekRequested(std::int64_t absoluteTick);
    void measureClicked(std::size_t measure); // strip mode only, a click beside any beat
    void sectionClicked(std::size_t section, bool extend); // the head of its line, picking on; extend = Shift
    /// Strip mode only: a click on a beat (note, chord, rest or tabGrp) with its absolute tick.
    void beatClicked(std::size_t measure, model::Tick tick);
    void measureDoubleClicked(std::size_t measure); // strip mode only
    void laidOut(); // pages and scroll ranges are fresh (after a score, width or zoom change)

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;

private:
    void relayout(); // page width from the viewport, scroll range from the pages
    [[nodiscard]] int pageWidthForViewport() const; // the viewport less the gap on each side
    void keepPlayheadVisible(model::Tick tick);
    void applyTheme();
    void indexBeats();
    void indexBeat(std::size_t measure, const model::Beat &beat);
    [[nodiscard]] double pageTop(int page); // in zoomed document pixels
    void paintEmptyState(QPainter &painter);
    void paintPages(QPainter &painter);
    void paintPaper(QPainter &painter, const QRectF &page) const;
    void paintChordBands(QPainter &painter);
    void paintPickedSections(QPainter &painter);
    void paintSectionCheck(QPainter &painter, QPointF centre, bool picked) const;
    void pressInStrip(const QMouseEvent *event);
    [[nodiscard]] std::optional<std::pair<model::Tick, model::Tick>> beatSpanAt(QPoint viewportPoint);
    void blockTo(const std::pair<model::Tick, model::Tick> &beat);
    [[nodiscard]] std::optional<QRectF> sectionBarsRect(std::size_t section);
    void paintOverlays(QPainter &painter);

    const Theme *m_theme;
    ScoreDocument m_document;
    model::Score m_score;
    std::unordered_map<std::string, BeatLocation> m_beatsById; // "b-<id>" -> where it is
    ScoreSession m_session;
    std::vector<std::unique_ptr<IScoreOverlay>> m_overlays;
    score::MeiOptions m_meiOptions;
    ChordColors m_chordColors;
    std::set<std::string> m_pickedSections;
    bool m_sectionPicking = false;
    // strip mode: the beat a press landed on, as its start and end ticks: where a dragged block starts
    std::optional<std::pair<model::Tick, model::Tick>> m_blockAnchor;
    bool m_strip = false;
    double m_zoom = 1.0;
    int m_gap = 0; // between pages, from the theme
};

} // namespace cc::ui
