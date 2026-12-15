// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/chordlegend.h"

#include "ui/theme/theme.h"

#include <QFontMetrics>
#include <QPainter>

#include <utility>

namespace cc::ui
{

namespace
{

constexpr int swatchPx = 9;
constexpr int swatchGapPx = 5; // swatch to its word
constexpr int entryGapPx = 14; // one entry to the next
constexpr int rowPadPx = 3; // above and below the words
constexpr qreal swatchRadiusPx = 2.0;

} // namespace

ChordLegend::ChordLegend(const Theme &theme, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
{
    setAccessibleName(tr("코드 색 범례"));
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

void ChordLegend::setEntries(std::vector<Entry> entries)
{
    m_entries = std::move(entries);
    update();
}

const std::vector<ChordLegend::Entry> &ChordLegend::entries() const
{
    return m_entries;
}

QSize ChordLegend::sizeHint() const
{
    const QFontMetrics metrics(m_theme->font(theme::TypeStyle::Caption));
    return {QWidget::sizeHint().width(), metrics.height() + (2 * rowPadPx)};
}

/// Right-aligned, so it ends where the staff ends: the entries are laid out from the right edge backwards.
void ChordLegend::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QFont font = m_theme->font(theme::TypeStyle::Caption);
    const QFontMetrics metrics(font);
    painter.setFont(font);
    int right = width();
    for (auto entry = m_entries.rbegin(); entry != m_entries.rend(); ++entry) {
        const int textWidth = metrics.horizontalAdvance(entry->name);
        const QRect text(right - textWidth, 0, textWidth, height());
        painter.setPen(m_theme->color(theme::Token::ContentColorSecondary));
        painter.drawText(text, Qt::AlignVCenter | Qt::AlignLeft, entry->name);
        const QRectF swatch(text.left() - swatchGapPx - swatchPx, (height() - swatchPx) / 2.0, swatchPx, swatchPx);
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_theme->color(entry->color));
        painter.drawRoundedRect(swatch, swatchRadiusPx, swatchRadiusPx);
        right = static_cast<int>(swatch.left()) - entryGapPx;
    }
}

} // namespace cc::ui
