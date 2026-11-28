// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/timelineview.h"

#include "ui/routine/routinesession.h"
#include "ui/theme/theme.h"

#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QToolButton>
#include <QVBoxLayout>

namespace cc::ui
{

namespace
{

using theme::Token;

constexpr int barWidth = 5;
constexpr int playheadWidth = 3;

/// "I (Cmaj7)"; a scale run has no numeral, so just its name (user 2026-11-27: the circled numbers went).
QString cellText(const Slot &slot)
{
    return slot.roman.isEmpty() ? slot.name : slot.roman + QStringLiteral(" (") + slot.name + QLatin1Char(')');
}

} // namespace

TimelineView::TimelineView(const Theme &theme, RoutineSession &session, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_session(&session)
{
    setFixedHeight(cellHeight + (2 * theme.spacing(theme::Spacing::Unit)));
    setAccessibleName(tr("타임라인"));
    connect(m_session, &RoutineSession::slotsChanged, this, [this] {
        update();
    });
    connect(m_session, &RoutineSession::selectionChanged, this, [this](int) {
        update();
    });
    connect(m_session, &RoutineSession::playingSlotChanged, this, [this](int) {
        update();
    });
}

void TimelineView::setProgress(double fraction)
{
    m_progress = fraction;
    update();
}

QSize TimelineView::sizeHint() const
{
    return {RoutineSession::maxSlots * 96, height()};
}

int TimelineView::slotAt(int x) const
{
    const int count = static_cast<int>(m_session->slotList().size());
    if (count == 0) {
        return -1;
    }
    const int cell = width() / count;
    return std::clamp(x / std::max(1, cell), 0, count - 1);
}

void TimelineView::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const std::vector<Slot> &slotList = m_session->slotList();
    const int count = static_cast<int>(slotList.size());
    if (count == 0) {
        return;
    }
    const qreal cell = static_cast<qreal>(width()) / count;
    const int gap = m_theme->spacing(theme::Spacing::Unit);
    const qreal radius = m_theme->shape(theme::Shape::ControlRadius).value_or(0.0) / 2.0;
    for (int i = 0; i < count; ++i) {
        const Slot &slot = slotList[static_cast<std::size_t>(i)];
        const QRectF box((i * cell) + (gap / 2.0), gap, cell - gap, cellHeight);
        const bool current = i == m_session->playingSlot();
        const bool selected = i == m_session->selectedSlot();
        painter.setPen(QPen(m_theme->color(current || selected ? Token::AccentColorDefault : Token::BorderColorDefault),
                            current ? 2.0 : 1.0));
        painter.setBrush(m_theme->color(Token::BackgroundLayer3Color));
        painter.drawRoundedRect(box, radius, radius);
        painter.fillRect(QRectF(box.left() + 1, box.top() + 1, barWidth, box.height() - 2),
                         m_theme->color(slot.chordColor));
        painter.setPen(m_theme->color(Token::ContentColorDefault));
        painter.setFont(m_theme->font(theme::TypeStyle::Caption));
        painter.drawText(box.adjusted(barWidth + (gap * 2), 0, -gap, 0),
                         Qt::AlignVCenter | Qt::AlignLeft,
                         cellText(slot));
        painter.setPen(m_theme->color(Token::ContentColorSecondary));
        painter.drawText(box.adjusted(0, 0, -gap * 2, 0), Qt::AlignVCenter | Qt::AlignRight, slot.rootString);
    }
    if (m_progress >= 0.0) {
        const qreal x = m_progress * width();
        painter.fillRect(QRectF(x - (playheadWidth / 2.0), 0, playheadWidth, height()),
                         m_theme->color(Token::PlayheadColor));
    }
}

void TimelineView::mousePressEvent(QMouseEvent *event)
{
    const int slot = slotAt(event->pos().x());
    if (slot >= 0) {
        m_session->setSelectedSlot(slot);
    }
}

void TimelineView::mouseDoubleClickEvent(QMouseEvent *event)
{
    const int slot = slotAt(event->pos().x());
    if (slot >= 0) {
        emit seekRequested(slot);
    }
}

TimelineDock::TimelineDock(const Theme &theme, RoutineSession &session, QWidget *parent)
    : QWidget(parent)
    , m_session(&session)
    , m_arp(new QToolButton(this))
    , m_chord(new QToolButton(this))
    , m_view(new TimelineView(theme, session, this))
{
    auto *layout = new QHBoxLayout(this);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    layout->setContentsMargins(edge, 0, edge, 0);
    layout->setSpacing(theme.spacing(theme::Spacing::Control));
    auto *styles = new QVBoxLayout();
    styles->setSpacing(theme.spacing(theme::Spacing::Unit));
    for (auto *button : {m_arp, m_chord}) {
        button->setCheckable(true);
        button->setAutoExclusive(true);
        styles->addWidget(button);
    }
    m_arp->setText(tr("Arp"));
    m_chord->setText(tr("Chord"));
    m_arp->setAccessibleName(tr("재생 방식 Arp"));
    m_chord->setAccessibleName(tr("재생 방식 Chord"));
    layout->addLayout(styles);
    layout->addWidget(m_view, 1);
    setFixedHeight(m_view->height());
    connect(m_arp, &QToolButton::clicked, this, [this] {
        m_session->setPlaybackStyle(routine::PlaybackStyle::Arp);
    });
    connect(m_chord, &QToolButton::clicked, this, [this] {
        m_session->setPlaybackStyle(routine::PlaybackStyle::Chord);
    });
    connect(m_session, &RoutineSession::playbackStyleChanged, this, [this](routine::PlaybackStyle) {
        syncStyle();
    });
    syncStyle();
}

TimelineView *TimelineDock::view() const
{
    return m_view;
}

void TimelineDock::syncStyle()
{
    m_arp->setChecked(m_session->playbackStyle() == routine::PlaybackStyle::Arp);
    m_chord->setChecked(m_session->playbackStyle() == routine::PlaybackStyle::Chord);
}

} // namespace cc::ui
