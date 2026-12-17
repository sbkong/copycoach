// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/pickbar.h"

#include "ui/routine/routinesession.h"
#include "ui/theme/ink.h"
#include "ui/theme/segmentframe.h"
#include "ui/theme/theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QToolButton>

namespace cc::ui
{

PickBar::PickBar(const Theme &theme, RoutineSession &session, QWidget *parent)
    : QWidget(parent)
    , m_session(&session)
    , m_views(new SegmentFrame(theme, this))
    , m_page(m_views->addButton(tr("쪽"), tr("쪽 보기")))
    , m_pickedView(m_views->addButton(tr("고른 것"), tr("고른 패턴 보기")))
    , m_note(new QLabel(this))
    , m_clear(new QToolButton(this))
{
    setAccessibleName(tr("고른 패턴"));
    auto *layout = new QHBoxLayout(this);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    layout->setContentsMargins(edge, 0, edge, 0);
    layout->setSpacing(theme.spacing(theme::Spacing::Control));
    m_note->setFont(theme.font(theme::TypeStyle::Body));
    bindInk(m_note, QPalette::WindowText, theme::Token::ContentColorSecondary, theme);
    m_clear->setText(tr("비우기"));
    m_clear->setToolButtonStyle(Qt::ToolButtonTextOnly);
    layout->addWidget(m_views);
    layout->addStretch();
    layout->addWidget(m_note);
    layout->addWidget(m_clear);
    connect(m_page, &QToolButton::clicked, this, [this] {
        m_session->setShowingPicked(false);
    });
    connect(m_pickedView, &QToolButton::clicked, this, [this] {
        if (m_session->pickedPatterns().empty()) {
            emit nothingPicked(); // a button that does nothing explains itself (user 2026-12-16 "안된다")
            sync(); // back on 쪽
            return;
        }
        m_session->setShowingPicked(true);
    });
    connect(m_clear, &QToolButton::clicked, m_session, &RoutineSession::clearPickedPatterns);
    connect(m_session, &RoutineSession::pickedPatternsChanged, this, &PickBar::sync);
    connect(m_session, &RoutineSession::slotsChanged, this, &PickBar::sync); // the module on screen
    sync();
}

void PickBar::sync()
{
    setVisible(m_session->onRhythm());
    const auto count = static_cast<int>(m_session->pickedPatterns().size());
    const QSignalBlocker blockPage(m_page);
    const QSignalBlocker blockPicked(m_pickedView);
    (m_session->showingPicked() ? m_pickedView : m_page)->setChecked(true);
    m_note->setText(count > 0 ? tr("고른 패턴 %1개").arg(count)
                              : tr("줄 앞의 동그라미 클릭 시 해당 패턴만, 음표를 끌면 해당 구간만 반복합니다."));
    m_clear->setVisible(count > 0);
    m_views->update(); // the oval follows the checked button
}

QToolButton *PickBar::pageButton() const
{
    return m_page;
}

QToolButton *PickBar::pickedButton() const
{
    return m_pickedView;
}

QToolButton *PickBar::clearButton() const
{
    return m_clear;
}

QLabel *PickBar::note() const
{
    return m_note;
}

} // namespace cc::ui
