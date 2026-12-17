// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/score/scoreview.h"

#include "core/model/locate.h"
#include "ui/theme/theme.h"

#include <QFocusEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace cc::ui
{

namespace
{

// The handle of a section's line: a small check box in the margin before the line's first bar, at the staff's
// height. A click anywhere in that margin beside the bar counts. A line no longer starts with a clef to click on
// (the clef and the key stand on the first line only, user 2026-12-17).
constexpr double handleGapPx = 14.0; // from the box's centre to the bar's left edge
constexpr double handleHalfPx = 5.5; // half the box's side
constexpr double handleCornerPx = 2.0;
constexpr double handleBoxPenPx = 1.2;
constexpr double handleCheckPenPx = 1.8;
constexpr double handleZonePx = 26.0; // the margin that takes the click
constexpr double handleReachYPx = 6.0;
constexpr float handleIdleAlpha = 0.5F; // a box that is not checked stays quiet
constexpr double veilReachYPx = 14.0; // the veil over a section that is not picked: its stems too, not its label
constexpr float unpickedVeilAlpha = 0.62F;
constexpr double paperRadiusPx = 4.0; // when the theme has no control radius
constexpr int scrollStepPx = 40; // one arrow click; a wheel notch is three of them
constexpr float chordBandAlpha = 0.3F; // the function colour on the paper: the name's ink keeps 5:1 or more on it
constexpr double chordBandRadiusPx = 3.0;

} // namespace

ScoreView::ScoreView(const Theme &theme, const std::filesystem::path &verovioResources, QWidget *parent)
    : QAbstractScrollArea(parent)
    , m_theme(&theme)
    , m_document(verovioResources)
    , m_overlays(standardOverlays())
{
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setAccessibleName(tr("악보"));
    setFocusPolicy(Qt::StrongFocus);
    // A scroll bar steps one pixel unless told otherwise, and a wheel notch is three steps: the page crawled
    // (user 2026-12-12 "스크롤이 너무 뻑뻑해"). 40 px a step = 120 px a notch, about a staff.
    verticalScrollBar()->setSingleStep(scrollStepPx);
    horizontalScrollBar()->setSingleStep(scrollStepPx);
    applyTheme();
    connect(m_theme, &Theme::changed, this, &ScoreView::applyTheme);
    connect(verticalScrollBar(), &QScrollBar::valueChanged, viewport(), qOverload<>(&QWidget::update));
    connect(horizontalScrollBar(), &QScrollBar::valueChanged, viewport(), qOverload<>(&QWidget::update));
}

ScoreView::~ScoreView() = default;

void ScoreView::applyTheme()
{
    m_gap = m_theme->spacing(theme::Spacing::ContentArea);
    m_document.setInk(m_theme->color(theme::Token::ScoreNotationColor),
                      m_theme->fontFamilies(theme::FontKey::FontFamilyScoreText).value(0));
    QPalette pal = viewport()->palette();
    const QColor around =
        m_theme->color(m_strip ? theme::Token::BackgroundContentColor : theme::Token::BackgroundCanvasColor);
    pal.setColor(QPalette::Window, around);
    pal.setColor(QPalette::Base, around);
    viewport()->setPalette(pal);
    viewport()->setBackgroundRole(QPalette::Base);
    viewport()->setAutoFillBackground(true);
    viewport()->update();
}

void ScoreView::setScore(const model::Score &score)
{
    m_score = score;
    indexBeats();
    m_session = ScoreSession{};
    m_document.setPageWidth(pageWidthForViewport());
    m_document.setScore(score, m_meiOptions);
    relayout();
    emit cursorChanged();
}

void ScoreView::updateScore(const model::Score &score)
{
    m_score = score;
    indexBeats();
    m_document.setScore(score, m_meiOptions);
    relayout();
}

const score::MeiOptions &ScoreView::meiOptions() const
{
    return m_meiOptions;
}

void ScoreView::setMeiOptions(const score::MeiOptions &options)
{
    m_meiOptions = options;
}

void ScoreView::setStripMode(bool on)
{
    m_strip = on;
    applyTheme(); // the strip sits in the practice card, not on the canvas
    setFocusPolicy(on ? Qt::NoFocus : Qt::StrongFocus);
    setHorizontalScrollBarPolicy(on ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
    setVerticalScrollBarPolicy(on ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
}

void ScoreView::setCursorString(int string)
{
    if (m_session.cursorString == string) {
        return;
    }
    m_session.cursorString = string;
    viewport()->update();
}

void ScoreView::clear()
{
    m_score = model::Score{};
    m_beatsById.clear();
    m_session = ScoreSession{};
    m_document.clear();
    relayout();
    emit cursorChanged();
}

void ScoreView::indexBeats()
{
    m_beatsById.clear();
    for (std::size_t m = 0; m < m_score.measures.size(); ++m) {
        for (const model::Beat &beat : m_score.measures[m].beats) {
            indexBeat(m, beat);
        }
    }
}

/// The ids a click or the playhead may meet: the tabGrp, the notation side's chord or rest, and a single
/// note (which has no chord element).
void ScoreView::indexBeat(std::size_t measure, const model::Beat &beat)
{
    const BeatLocation where{measure, beat.track, beat.voice, beat.tick};
    m_beatsById["b-" + beat.id] = where;
    m_beatsById["bs-" + beat.id] = where;
    if (beat.notes.size() == 1) {
        m_beatsById["ns-" + beat.notes.front().id] = where;
    }
}

bool ScoreView::hasScore() const
{
    return m_document.hasScore();
}

const model::Score &ScoreView::score() const
{
    return m_score;
}

int ScoreView::pageCount() const
{
    return m_document.pageCount();
}

void ScoreView::setZoom(double factor)
{
    const double zoom = std::clamp(factor, minZoom, maxZoom);
    if (zoom == m_zoom) {
        return;
    }
    m_zoom = zoom;
    m_document.setPageWidth(pageWidthForViewport());
    relayout();
}

/// The paper sits at m_gap from the left and must clear m_gap on the right too, so the page is the viewport less
/// both gaps (user 2026-12-09: the right edge and the staff's right margin were scrolled off, so the staff looked
/// glued to the card border).
int ScoreView::pageWidthForViewport() const
{
    return static_cast<int>(std::max(1, viewport()->width() - (2 * m_gap)) / m_zoom);
}

double ScoreView::zoom() const
{
    return m_zoom;
}

void ScoreView::setBeatCursor(std::optional<BeatLocation> cursor)
{
    if (m_session.cursor == cursor) {
        return;
    }
    m_session.cursor = cursor;
    viewport()->update();
    emit cursorChanged();
}

std::optional<BeatLocation> ScoreView::beatCursor() const
{
    return m_session.cursor;
}

void ScoreView::setSelectedMeasures(std::optional<std::pair<std::size_t, std::size_t>> range)
{
    m_session.selectedMeasures = std::move(range);
    viewport()->update();
    emit selectionChanged();
}

std::optional<std::pair<std::size_t, std::size_t>> ScoreView::selectedMeasures() const
{
    return m_session.selectedMeasures;
}

void ScoreView::setSelectedTicks(std::optional<std::pair<model::Tick, model::Tick>> range)
{
    m_session.selectedTicks = std::move(range);
    viewport()->update();
    emit selectionChanged();
}

std::optional<std::pair<model::Tick, model::Tick>> ScoreView::selectedTicks() const
{
    return m_session.selectedTicks;
}

void ScoreView::setPredictedChords(std::vector<model::PredictedItem> chords)
{
    m_session.predictedChords = std::move(chords);
    viewport()->update();
}

void ScoreView::setPredictedNotes(std::vector<model::PredictedItem> notes)
{
    m_session.predictedNotes = std::move(notes);
    viewport()->update();
}

void ScoreView::setPlayheadTick(std::optional<model::Tick> tick)
{
    if (m_session.playheadTick == tick) {
        return;
    }
    m_session.playheadTick = tick;
    if (tick) {
        keepPlayheadVisible(*tick);
    }
    viewport()->update();
}

/// Scrolls so the system holding the playhead's measure is fully inside the viewport (top at the page gap).
void ScoreView::keepPlayheadVisible(model::Tick tick)
{
    const auto measure = model::measureAtTick(m_score, tick);
    if (!measure) {
        return;
    }
    const auto box = rectFor("m-" + m_score.measures[*measure].id);
    if (!box || (box->top() >= 0.0 && box->bottom() <= viewport()->height())) {
        return;
    }
    verticalScrollBar()->setValue(verticalScrollBar()->value() + static_cast<int>(box->top()) - m_gap);
}

const ScoreSession &ScoreView::session() const
{
    return m_session;
}

ScoreDocument &ScoreView::document()
{
    return m_document;
}

double ScoreView::pageTop(int page)
{
    double top = m_gap;
    for (int i = 0; i < page; ++i) {
        top += (m_document.page(i).sizePx.height() * m_zoom) + m_gap;
    }
    return top;
}

std::optional<QRectF> ScoreView::rectFor(const std::string &id)
{
    for (int page = 0; page < m_document.pageCount(); ++page) {
        if (const auto rect = m_document.page(page).geometry.rectFor(id)) {
            const QRectF zoomed(rect->topLeft() * m_zoom, rect->size() * m_zoom);
            return zoomed.translated(-horizontalScrollBar()->value() + m_gap,
                                     pageTop(page) - verticalScrollBar()->value());
        }
    }
    return std::nullopt;
}

std::string ScoreView::elementAt(QPoint viewportPoint, const QString &className)
{
    const double docY = viewportPoint.y() + verticalScrollBar()->value();
    for (int page = 0; page < m_document.pageCount(); ++page) {
        const double top = pageTop(page);
        const double height = m_document.page(page).sizePx.height() * m_zoom;
        if (docY < top || docY >= top + height) {
            continue;
        }
        const QPointF pagePoint((viewportPoint.x() + horizontalScrollBar()->value() - m_gap) / m_zoom,
                                (docY - top) / m_zoom);
        return m_document.page(page).geometry.elementAt(pagePoint, className);
    }
    return {};
}

std::optional<std::size_t> ScoreView::measureAt(QPoint viewportPoint)
{
    const std::string id = elementAt(viewportPoint, QStringLiteral("measure"));
    for (std::size_t m = 0; m < m_score.measures.size(); ++m) {
        if (id == "m-" + m_score.measures[m].id) {
            return m;
        }
    }
    return std::nullopt;
}

/// The beat under a point on either staff: the tabGrp, or the notation side's chord, note or rest.
std::optional<BeatLocation> ScoreView::beatAt(QPoint viewportPoint)
{
    for (const char *className : {"tabGrp", "chord", "note", "rest"}) {
        const auto it = m_beatsById.find(elementAt(viewportPoint, QString::fromLatin1(className)));
        if (it != m_beatsById.end()) {
            return it->second;
        }
    }
    return std::nullopt;
}

std::optional<BeatLocation> ScoreView::nearestBeatIn(std::size_t measure, QPoint viewportPoint)
{
    std::optional<BeatLocation> nearest;
    double best = 0.0;
    for (const auto &[id, where] : m_beatsById) {
        if (where.measure != measure) {
            continue;
        }
        const auto box = rectFor(id);
        if (!box) {
            continue;
        }
        const double distance = std::abs(box->center().x() - viewportPoint.x());
        if (!nearest || distance < best) {
            nearest = where;
            best = distance;
        }
    }
    return nearest;
}

void ScoreView::relayout()
{
    double height = m_gap;
    double width = 0.0;
    for (int page = 0; page < m_document.pageCount(); ++page) {
        const QSizeF size = m_document.page(page).sizePx * m_zoom;
        height += size.height() + m_gap;
        width = std::max(width, size.width());
    }
    verticalScrollBar()->setRange(0, std::max(0, static_cast<int>(std::ceil(height)) - viewport()->height()));
    verticalScrollBar()->setPageStep(viewport()->height());
    horizontalScrollBar()->setRange(
        0,
        std::max(0, static_cast<int>(std::ceil(width)) + (2 * m_gap) - viewport()->width()));
    horizontalScrollBar()->setPageStep(viewport()->width());
    viewport()->update();
    emit laidOut();
}

void ScoreView::resizeEvent(QResizeEvent *event)
{
    QAbstractScrollArea::resizeEvent(event);
    if (m_document.hasScore()) {
        // the page is the viewport less the gap on each side, as when the score is set: at the full width the
        // paper's right edge fell outside after any resize (2026-12-16)
        m_document.setPageWidth(pageWidthForViewport());
    }
    relayout();
}

/// The beat at the point as its start and end ticks: the note or rest under it, else the nearest one of the bar
/// the point is in.
std::optional<std::pair<model::Tick, model::Tick>> ScoreView::beatSpanAt(QPoint viewportPoint)
{
    std::optional<BeatLocation> at = beatAt(viewportPoint);
    if (const auto measure = at ? std::nullopt : measureAt(viewportPoint)) {
        at = nearestBeatIn(*measure, viewportPoint);
    }
    if (!at) {
        return std::nullopt;
    }
    const model::Tick start = m_score.measureStartTick(at->measure) + at->tick;
    const auto located = model::locateBeat(m_score, start, at->track, at->voice);
    return located ? std::optional(std::pair{located->startTick, located->nextTick}) : std::nullopt;
}

/// The block from the beat a press landed on to this one, whichever comes first.
void ScoreView::blockTo(const std::pair<model::Tick, model::Tick> &beat)
{
    if (!m_blockAnchor) {
        return;
    }
    const std::pair range{std::min(m_blockAnchor->first, beat.first), std::max(m_blockAnchor->second, beat.second)};
    if (m_session.selectedTicks != std::optional(range)) {
        setSelectedTicks(range);
    }
}

/// Strip mode. On the head of a section's line: that section is clicked. On a note: a block of beats like Guitar
/// Pro's (user 2026-12-16) with Shift, from the beat clicked before to this one; plainly, the block is dropped
/// and the line goes to the clicked note, or the nearest one of the bar (user 2026-12-06). A drag makes the block
/// (mouseMoveEvent).
void ScoreView::pressInStrip(const QMouseEvent *event)
{
    const bool shift = (event->modifiers() & Qt::ShiftModifier) != 0;
    if (const auto head = m_sectionPicking ? sectionHeadAt(event->pos()) : std::nullopt) {
        emit sectionClicked(*head, shift);
        return;
    }
    const auto span = beatSpanAt(event->pos());
    if (shift && m_blockAnchor && span) {
        blockTo(*span);
        return;
    }
    m_blockAnchor = span;
    if (m_session.selectedTicks) {
        setSelectedTicks(std::nullopt);
    }
    const auto beat = beatAt(event->pos());
    const auto measure = beat ? std::optional(beat->measure) : measureAt(event->pos());
    const auto target = beat || !measure ? beat : nearestBeatIn(*measure, event->pos());
    if (target) {
        emit beatClicked(target->measure, m_score.measureStartTick(target->measure) + target->tick);
    } else if (measure) {
        emit measureClicked(*measure);
    }
}

/// Click puts the cursor on the beat; with Shift the measure selection grows from the cursor's measure.
void ScoreView::mousePressEvent(QMouseEvent *event)
{
    if (m_strip) {
        pressInStrip(event);
        return;
    }
    const auto beat = beatAt(event->pos());
    setFocus(Qt::MouseFocusReason);
    if (!beat) {
        return;
    }
    if ((event->modifiers() & Qt::ShiftModifier) != 0 && m_session.cursor) {
        const std::size_t anchor = m_session.cursor->measure;
        setSelectedMeasures(std::pair{std::min(anchor, beat->measure), std::max(anchor, beat->measure)});
        return;
    }
    setSelectedMeasures(std::nullopt);
    setBeatCursor(beat);
}

/// Strip mode: with the button held, the beats from the one pressed to the one under the pointer are the block.
void ScoreView::mouseMoveEvent(QMouseEvent *event)
{
    const bool held = m_strip && m_blockAnchor && (event->buttons() & Qt::LeftButton) != 0;
    const auto span = held ? beatSpanAt(event->pos()) : std::nullopt;
    if (!span || (*span == m_blockAnchor && !m_session.selectedTicks)) {
        QAbstractScrollArea::mouseMoveEvent(event);
        return; // not a drag, or still on the beat it started on
    }
    blockTo(*span);
}

void ScoreView::mouseDoubleClickEvent(QMouseEvent *event)
{
    const auto beat = beatAt(event->pos());
    if (m_strip) {
        if (const auto measure = beat ? std::optional(beat->measure) : measureAt(event->pos())) {
            emit measureDoubleClicked(*measure);
        }
        return;
    }
    if (!beat) {
        return;
    }
    setBeatCursor(beat);
    emit seekRequested(m_score.measureStartTick(beat->measure) + beat->tick);
}

void ScoreView::focusInEvent(QFocusEvent *event)
{
    QAbstractScrollArea::focusInEvent(event);
    emit focusChanged(true);
}

void ScoreView::focusOutEvent(QFocusEvent *event)
{
    QAbstractScrollArea::focusOutEvent(event);
    emit focusChanged(false);
}

void ScoreView::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(viewport());
    if (!m_document.hasScore()) {
        paintEmptyState(painter);
        return;
    }
    paintPages(painter);
    paintPickedSections(painter);
    paintOverlays(painter);
}

/// states.md section 3: the copy centre with no project.
void ScoreView::paintEmptyState(QPainter &painter)
{
    painter.setPen(m_theme->color(theme::Token::ContentColorSecondary));
    painter.setFont(m_theme->font(theme::TypeStyle::BodyStrong));
    const QRect area = viewport()->rect();
    painter.drawText(area,
                     Qt::AlignCenter,
                     tr("아직 곡이 없습니다\n음원이나 MusicXML 악보를 여기에 끌어놓거나 파일 › 불러오기로 여세요"));
}

/// The sheets first, then the colour behind the chord names, then the ink: a band lies on the paper and under
/// the letters.
void ScoreView::paintPages(QPainter &painter)
{
    const int scrollY = verticalScrollBar()->value();
    const int scrollX = horizontalScrollBar()->value();
    std::vector<int> visible;
    for (int page = 0; page < m_document.pageCount(); ++page) {
        const double top = pageTop(page) - scrollY;
        const QSizeF size = m_document.page(page).sizePx * m_zoom;
        if (top + size.height() >= 0 && top <= viewport()->height()) {
            visible.push_back(page);
            paintPaper(painter, QRectF(m_gap - scrollX, top, size.width(), size.height()));
        }
    }
    paintChordBands(painter);
    for (const int page : visible) {
        painter.save();
        painter.translate(m_gap - scrollX, pageTop(page) - scrollY);
        painter.scale(m_zoom, m_zoom);
        painter.drawPicture(0, 0, m_document.page(page).picture);
        painter.restore();
    }
}

void ScoreView::setChordColors(ChordColors colors)
{
    m_chordColors = std::move(colors);
    viewport()->update();
}

void ScoreView::setPickedSections(std::set<std::string> ids)
{
    m_pickedSections = std::move(ids);
    viewport()->update();
}

void ScoreView::setSectionPicking(bool on)
{
    m_sectionPicking = on;
    viewport()->update();
}

std::optional<QRectF> ScoreView::sectionHeadRect(std::size_t section)
{
    const std::size_t first = section < m_score.sections.size() ? m_score.sections[section].startMeasure : 0;
    if (section >= m_score.sections.size() || first >= m_score.measures.size()) {
        return std::nullopt;
    }
    const std::optional<QRectF> bar = rectFor("m-" + m_score.measures[first].id);
    if (!bar) {
        return std::nullopt;
    }
    return QRectF(bar->left() - handleZonePx,
                  bar->top() - handleReachYPx,
                  handleZonePx,
                  bar->height() + (2 * handleReachYPx));
}

std::optional<std::size_t> ScoreView::sectionHeadAt(QPoint viewportPoint)
{
    for (std::size_t i = 0; i < m_score.sections.size(); ++i) {
        const std::optional<QRectF> head = sectionHeadRect(i);
        if (head && head->contains(viewportPoint)) {
            return i;
        }
    }
    return std::nullopt;
}

/// The box round a section's bars: from its first bar to the bar before the next section.
std::optional<QRectF> ScoreView::sectionBarsRect(std::size_t section)
{
    const std::size_t first = m_score.sections[section].startMeasure;
    const std::size_t end =
        section + 1 < m_score.sections.size() ? m_score.sections[section + 1].startMeasure : m_score.measures.size();
    std::optional<QRectF> box;
    for (std::size_t m = first; m < end && m < m_score.measures.size(); ++m) {
        if (const std::optional<QRectF> bar = rectFor("m-" + m_score.measures[m].id)) {
            box = box ? box->united(*bar) : *bar;
        }
    }
    return box;
}

/// A section's handle: a small box, with a check in it when the section is picked (user 2026-12-17: a check, not
/// an oval drawn on the score).
void ScoreView::paintSectionCheck(QPainter &painter, QPointF centre, bool picked) const
{
    QColor ink = m_theme->color(theme::Token::ScoreNotationColor);
    ink.setAlphaF(picked ? 1.0F : handleIdleAlpha);
    const QRectF box(centre.x() - handleHalfPx, centre.y() - handleHalfPx, 2 * handleHalfPx, 2 * handleHalfPx);
    painter.setPen(QPen(ink, handleBoxPenPx));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(box, handleCornerPx, handleCornerPx);
    if (!picked) {
        return;
    }
    QPainterPath check;
    check.moveTo(centre.x() - 3.2, centre.y() + 0.2);
    check.lineTo(centre.x() - 0.9, centre.y() + 2.6);
    check.lineTo(centre.x() + 3.4, centre.y() - 2.8);
    painter.setPen(QPen(ink, handleCheckPenPx, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPath(check);
}

/// With picking on, every section's line has its handle before it: a check box. Once something is picked, the bars
/// of the others go pale under a veil of paper.
void ScoreView::paintPickedSections(QPainter &painter)
{
    if (!m_sectionPicking) {
        return;
    }
    QColor veil = m_theme->color(theme::Token::ScorePaperColor);
    veil.setAlphaF(unpickedVeilAlpha);
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    for (std::size_t i = 0; i < m_score.sections.size(); ++i) {
        const bool picked = m_pickedSections.contains(m_score.sections[i].id);
        const std::optional<QRectF> bars = sectionBarsRect(i);
        if (bars && !picked && !m_pickedSections.empty()) {
            painter.fillRect(bars->adjusted(0.0, -veilReachYPx, 0.0, veilReachYPx), veil);
        }
        if (const std::optional<QRectF> head = sectionHeadRect(i)) {
            paintSectionCheck(painter, QPointF(head->right() - handleGapPx, head->center().y()), picked);
        }
    }
    painter.restore();
}

std::vector<ChordBand> ScoreView::chordBands()
{
    return layoutChordBands(m_score, m_chordColors, [this](const std::string &id) {
        return rectFor(id);
    });
}

/// Thin enough for the chord name to read on it in its usual ink (chordBandAlpha), with the corners of a marker
/// stroke.
void ScoreView::paintChordBands(QPainter &painter)
{
    if (m_chordColors.empty()) {
        return;
    }
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    for (const ChordBand &band : chordBands()) {
        QColor tint = band.color;
        tint.setAlphaF(chordBandAlpha);
        painter.setBrush(tint);
        painter.drawRoundedRect(band.rect, chordBandRadiusPx, chordBandRadiusPx);
    }
    painter.restore();
}

/// The page is a sheet of paper (concept A 2026-12-02): cream in the light theme, black in the dark one, with
/// an edge; the ink (score-notation-color) is chosen against it.
void ScoreView::paintPaper(QPainter &painter, const QRectF &page) const
{
    const double radius = m_theme->shape(theme::Shape::ControlRadius).value_or(paperRadiusPx);
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(m_theme->color(theme::Token::ScorePaperEdgeColor), 1.0));
    painter.setBrush(m_theme->color(theme::Token::ScorePaperColor));
    painter.drawRoundedRect(page.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    painter.restore();
}

void ScoreView::paintOverlays(QPainter &painter)
{
    painter.setRenderHint(QPainter::Antialiasing);
    const OverlayContext context{&m_score, &m_session, m_theme, [this](const std::string &id) {
                                     return rectFor(id);
                                 }};
    for (const auto &overlay : m_overlays) {
        painter.save();
        overlay->paint(painter, context);
        painter.restore();
    }
}

} // namespace cc::ui
