// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/navigatorpanel.h"

#include "core/theory/weekdayplan.h"
#include "ui/routine/routinehelp.h"
#include "ui/routine/routinesession.h"
#include "ui/routine/routinetimer.h"
#include "ui/theme/theme.h"

#include <QDate>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QRadioButton>
#include <QToolButton>
#include <QVBoxLayout>

namespace cc::ui
{

namespace
{

QString fromStd(const std::string &text)
{
    return QString::fromStdString(text);
}

QString fromView(std::string_view view)
{
    return QString::fromUtf8(view.data(), static_cast<qsizetype>(view.size()));
}

QLabel *groupLabel(const QString &text, const Theme &theme, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setFont(theme.font(theme::TypeStyle::Caption));
    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, theme.color(theme::Token::ContentColorSecondary));
    label->setPalette(palette);
    return label;
}

} // namespace

NavigatorPanel::NavigatorPanel(const Theme &theme,
                               RoutineSession &session,
                               RoutineTimerController &timer,
                               QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_session(&session)
    , m_modes(new QWidget(this))
    , m_today(new QLabel(this))
    , m_timer(&timer)
{
    auto *layout = new QVBoxLayout(this);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    layout->setContentsMargins(edge, edge, edge, edge);
    layout->setSpacing(theme.spacing(theme::Spacing::Control));
    layout->addLayout(moduleTitleRow());
    // Sections + radios instead of a tree (user 2026-11-28): the tree had no expand marks, its module rows were
    // selectable but only moved the highlight, and its box took the whole dock.
    auto *modes = new QVBoxLayout(m_modes);
    modes->setContentsMargins(0, 0, 0, 0);
    modes->setSpacing(theme.spacing(theme::Spacing::Control));
    m_modes->setAccessibleName(tr("루틴 모듈"));
    for (const routine::ModuleDefinition &module : m_session->definition().modules) {
        addModule(modes, module);
    }
    layout->addWidget(m_modes);
    layout->addWidget(groupLabel(tr("오늘 루틴"), theme, this));
    m_today->setWordWrap(true);
    layout->addWidget(m_today);
    buildProgress();
    layout->addStretch(); // content-sized sections; the empty space goes last
    syncSelection();
    updateToday();
    updateProgress();
    connect(m_timer, &RoutineTimerController::changed, this, &NavigatorPanel::updateProgress);
    connect(m_session, &RoutineSession::slotsChanged, this, &NavigatorPanel::syncSelection);
}

/// "모듈" with a "?" whose balloon lists every module's line (user 2026-11-27).
QHBoxLayout *NavigatorPanel::moduleTitleRow()
{
    auto *row = new QHBoxLayout();
    row->addWidget(groupLabel(tr("모듈"), *m_theme, this));
    QString all;
    for (const routine::ModuleDefinition &module : m_session->definition().modules) {
        all += fromStd(module.name) + QStringLiteral(": ") + moduleHelp(module.id) + QLatin1Char('\n');
    }
    row->addWidget(helpButton(tr("모듈"), all.trimmed(), *m_theme, this));
    row->addStretch();
    return row;
}

/// One section: the module name as a heading (not clickable), then a radio per mode. A module without modes
/// says why instead ("운지 미정": 04 waits for the user's Wes fingerings).
void NavigatorPanel::addModule(QVBoxLayout *into, const routine::ModuleDefinition &module)
{
    auto *title = new QHBoxLayout();
    auto *name = new QLabel(fromStd(module.name), m_modes);
    name->setFont(m_theme->font(theme::TypeStyle::BodyStrong));
    title->addWidget(name);
    if (module.modes.empty()) {
        title->addWidget(groupLabel(tr("운지 미정"), *m_theme, m_modes));
    }
    title->addStretch();
    into->addLayout(title);
    for (const routine::ModeDefinition &mode : module.modes) {
        auto *radio = new QRadioButton(fromStd(mode.name), m_modes); // one parent = one exclusive group
        radio->setAccessibleName(fromStd(mode.name));
        connect(radio, &QRadioButton::clicked, this, [this, moduleId = module.id, modeId = mode.id] {
            m_session->setModule(moduleId);
            m_session->setMode(modeId);
        });
        auto *row = new QHBoxLayout();
        row->addSpacing(m_theme->spacing(theme::Spacing::ContentArea));
        row->addWidget(radio);
        into->addLayout(row);
        m_modeButtons[module.id + "/" + mode.id] = radio;
    }
}

/// The checked radio follows the session; a module without modes (04) leaves every radio unchecked.
void NavigatorPanel::syncSelection()
{
    const std::string key = m_session->state().moduleId + "/" + m_session->state().modeId;
    for (auto &[id, radio] : m_modeButtons) {
        const bool checked = id == key;
        if (radio->isChecked() == checked) {
            continue;
        }
        // an auto-exclusive radio refuses setChecked(false); lift the exclusivity for that one call
        radio->setAutoExclusive(checked);
        radio->setChecked(checked);
        radio->setAutoExclusive(true);
    }
}

/// "진행": one row per module, mm:ss practised this session against the segment length, a check when done.
void NavigatorPanel::buildProgress()
{
    auto *layout = qobject_cast<QVBoxLayout *>(this->layout());
    layout->addWidget(groupLabel(tr("진행"), *m_theme, this));
    auto *form = new QFormLayout();
    form->setContentsMargins(0, 0, 0, 0);
    for (std::size_t i = 0; i < m_progress.size(); ++i) {
        m_progress[i] = new QLabel(this);
        m_progress[i]->setFont(m_theme->font(theme::TypeStyle::Caption, true));
        form->addRow(m_timer->moduleLabel(static_cast<int>(i)), m_progress[i]);
    }
    layout->addLayout(form);
}

void NavigatorPanel::updateProgress()
{
    const routine::RoutineTimer &timer = m_timer->timer();
    for (std::size_t i = 0; i < m_progress.size(); ++i) {
        const auto module = static_cast<int>(i);
        const int elapsed = timer.elapsedSeconds(module);
        const int length = m_timer->lengthSeconds(module);
        QString text = QStringLiteral("%1:%2 / %3분")
                           .arg(elapsed / 60, 2, 10, QLatin1Char('0'))
                           .arg(elapsed % 60, 2, 10, QLatin1Char('0'))
                           .arg(length / 60);
        if (length > 0 && elapsed >= length) {
            text += QStringLiteral(" ✔");
        }
        m_progress[i]->setText(text);
        const bool active = module == timer.module() && timer.state() == routine::TimerState::Running;
        QPalette palette = m_progress[i]->palette();
        palette.setColor(QPalette::WindowText,
                         m_theme->color(active ? theme::Token::AccentColorDefault : theme::Token::ContentColorDefault));
        m_progress[i]->setPalette(palette);
    }
}

void NavigatorPanel::updateToday()
{
    const int qtDay = QDate::currentDate().dayOfWeek(); // 1 = Monday .. 7 = Sunday
    const auto weekday = static_cast<theory::Weekday>(qtDay % 7);
    const theory::WeekdayPlan &plan = m_session->definition().weekdayPlan[static_cast<std::size_t>(weekday)];
    const QString keys =
        fromView(theory::flatName(plan.keys[0])) + QStringLiteral(" · ") + fromView(theory::flatName(plan.keys[1]));
    const QString mode = tr("선법 %1").arg(plan.mode);
    m_today->setText(plan.review ? tr("복습 · %1 (기본값, 직접 고르세요)").arg(keys)
                                 : mode + QStringLiteral(" · ") + keys);
}

} // namespace cc::ui
