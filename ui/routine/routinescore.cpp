// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/routinescore.h"

#include "core/score/meiwriter.h"
#include "generated/settingkeys.h"
#include "ui/routine/routinesession.h"
#include "ui/score/scoredocument.h"
#include "ui/score/scoreview.h"
#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <QResizeEvent>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace cc::ui
{

namespace
{

constexpr int emptyHeightPx = 60; // before the first score (a module without slots)
// Verovio scale (concept A 2026-12-02, mockup #flow7: staff space 10 px): the copy view's 40 at the 1280 px
// minimum window, where eight bars just fill one system, growing with the strip's width to 57 at a maximized
// 1080p window. A fixed 57 wrapped the bars into two systems at the minimum.
constexpr int minFontScale = 40;
constexpr int maxFontScale = 57;
constexpr int fontScaleWidthPx = 1000; // the strip width that gets scale 40

} // namespace

RoutineScoreStrip::RoutineScoreStrip(const Theme &theme,
                                     Settings &settings,
                                     RoutineSession &session,
                                     const std::filesystem::path &verovioResources,
                                     QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_settings(&settings)
    , m_session(&session)
    , m_view(new ScoreView(theme, verovioResources, this))
{
    setAccessibleName(tr("루틴 악보"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_view);
    m_view->setStripMode(true);
    m_view->setAccessibleName(tr("루틴 악보")); // the copy workspace's view keeps "악보"
    m_view->document().setJustifyLast(true);
    m_view->document().setFontScale(fontScaleFor(width()));
    connect(m_view, &ScoreView::laidOut, this, &RoutineScoreStrip::fitHeight);
    connect(m_view, &ScoreView::measureClicked, this, [this](std::size_t measure) {
        m_session->setSelectedSlot(m_session->slotOfMeasure(static_cast<int>(measure)));
    });
    connect(m_view, &ScoreView::measureDoubleClicked, this, [this](std::size_t measure) {
        emit seekRequested(m_session->slotOfMeasure(static_cast<int>(measure)));
    });
    connect(m_session, &RoutineSession::slotsChanged, this, &RoutineScoreStrip::rebuild);
    connect(m_session, &RoutineSession::playbackStyleChanged, this, [this](routine::PlaybackStyle) {
        rebuild();
    });
    connect(m_session, &RoutineSession::selectionChanged, this, [this](int) {
        showPosition();
    });
    connect(m_settings, &Settings::valueChanged, this, [this](setting::Key key) {
        if (key == setting::Key::ViewRoutineStaff) {
            rebuild();
        }
    });
    rebuild();
}

void RoutineScoreStrip::setPlayheadTick(std::optional<model::Tick> tick)
{
    m_playhead = tick;
    showPosition();
}

ScoreView *RoutineScoreStrip::view() const
{
    return m_view;
}

bool RoutineScoreStrip::tabShown() const
{
    return m_settings->stringValue(setting::Key::ViewRoutineStaff) == QStringLiteral("tab");
}

/// The engine's score again (RoutineSession::buildScore carries the chord symbols), on the staff the setting
/// names; the strip then takes the engraved height.
void RoutineScoreStrip::rebuild()
{
    const model::Score score = m_session->buildScore();
    if (score.measures.empty()) {
        m_view->clear();
        setFixedHeight(emptyHeightPx);
        return;
    }
    const bool tab = tabShown();
    m_view->setMeiOptions(score::MeiOptions{.tabOnly = tab, .notationOnly = !tab});
    m_view->setScore(score);
    fitHeight();
    showPosition();
}

/// Stopped: the line at the start of the selected slot's first bar (no fill on the bar, user 2026-11-29).
void RoutineScoreStrip::showPosition()
{
    if (!m_view->hasScore()) {
        return;
    }
    if (m_playhead) {
        m_view->setPlayheadTick(m_playhead);
        return;
    }
    const int slot = m_session->selectedSlot();
    if (slot < 0) {
        m_view->setPlayheadTick(std::nullopt);
        return;
    }
    const auto measure = static_cast<std::size_t>(m_session->measureOfSlot(slot));
    m_view->setPlayheadTick(m_view->score().measureStartTick(measure));
}

int RoutineScoreStrip::fontScaleFor(int widthPx)
{
    return std::clamp(minFontScale * widthPx / fontScaleWidthPx, minFontScale, maxFontScale);
}

void RoutineScoreStrip::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    m_view->document().setFontScale(fontScaleFor(width())); // re-engraves only when the scale changes
}

/// One strip, no scrolling: as tall as the engraved pages (one system normally; a narrow window wraps).
void RoutineScoreStrip::fitHeight()
{
    if (!m_view->hasScore()) {
        return;
    }
    const int gap = m_theme->spacing(theme::Spacing::ContentArea);
    double height = gap;
    ScoreDocument &document = m_view->document();
    for (int page = 0; page < document.pageCount(); ++page) {
        height += (document.page(page).sizePx.height() * m_view->zoom()) + gap;
    }
    setFixedHeight(static_cast<int>(std::ceil(height)));
}

} // namespace cc::ui
