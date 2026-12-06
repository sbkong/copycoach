// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/todaypanel.h"

#include "core/routine/definition.h"
#include "generated/settingkeys.h"
#include "ui/routine/routinehelp.h"
#include "ui/routine/routinesession.h"
#include "ui/routine/routinetimer.h"
#include "ui/routine/statsmodel.h"
#include "ui/shell/errortext.h"
#include "ui/shell/settings.h"
#include "ui/theme/divider.h"
#include "ui/theme/theme.h"

#include <QAction>
#include <QCheckBox>
#include <QDate>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

#include <chrono>

namespace cc::ui
{

namespace
{

constexpr int secondsPerMinute = 60;
constexpr int maxTimerMinutes = 120; // the same range as 환경설정 › 연습
constexpr int saveDelayMs = 600; // like the copy inspector's memo: one write per pause in typing
constexpr int memoLines = 3;
constexpr int daysInWeek = 7;

QLabel *inkLabel(const Theme &theme, theme::TypeStyle style, theme::Token ink, bool tabular, QWidget *parent)
{
    auto *label = new QLabel(parent);
    label->setFont(theme.font(style, tabular));
    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, theme.color(ink));
    label->setPalette(palette);
    return label;
}

QLabel *groupLabel(const QString &text, const Theme &theme, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setFont(theme.font(theme::TypeStyle::BodyStrong));
    return label;
}

QLabel *secondary(const QString &text, const Theme &theme, QWidget *parent)
{
    QLabel *label = inkLabel(theme, theme::TypeStyle::Body, theme::Token::ContentColorSecondary, false, parent);
    label->setText(text);
    return label;
}

QLabel *caption(const QString &text, const Theme &theme, QWidget *parent)
{
    QLabel *label = inkLabel(theme, theme::TypeStyle::Caption, theme::Token::ContentColorSecondary, false, parent);
    label->setText(text);
    label->setWordWrap(true);
    return label;
}

QString clock(int seconds)
{
    return QStringLiteral("%1:%2")
        .arg(seconds / secondsPerMinute, 2, 10, QLatin1Char('0'))
        .arg(seconds % secondsPerMinute, 2, 10, QLatin1Char('0'));
}

/// A group: its rows inside the dock's gutter, a rule under it unless it is the last.
QVBoxLayout *group(QVBoxLayout *into, const Theme &theme, QWidget *parent, bool ruled)
{
    auto *host = new QWidget(parent);
    auto *layout = new QVBoxLayout(host);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    layout->setContentsMargins(edge, edge, edge, theme.spacing(theme::Spacing::SurfaceEdge));
    layout->setSpacing(theme.spacing(theme::Spacing::Control));
    into->addWidget(host);
    if (ruled) {
        into->addWidget(makeDivider(theme, parent));
    }
    return layout;
}

stats::LocalDay localDayOf(const QDate &date)
{
    return std::chrono::local_days{std::chrono::year{date.year()} / date.month() / date.day()};
}

/// ✓ a day that counts (stats.min-day-minutes), ◐ some practice, — none.
QString dayMark(int seconds, int minSeconds)
{
    if (seconds >= minSeconds) {
        return QStringLiteral("✓");
    }
    return seconds > 0 ? QStringLiteral("◐") : QStringLiteral("—");
}

} // namespace

TodayPanel::TodayPanel(const Theme &theme, const TodaySources &sources, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_settings(sources.settings)
    , m_session(sources.session)
    , m_timer(sources.timer)
    , m_stats(sources.stats)
    , m_journalPath(routine::journalPath(sources.userDir, QDate::currentDate().toString(Qt::ISODate).toStdString()))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0); // the groups carry the gutter; the rule runs edge to edge
    layout->setSpacing(0);
    buildList(layout);
    QVBoxLayout *journal = group(layout, theme, this, false);
    buildJournal(journal, sources.statsFull);
    buildWeekRow(journal);
    layout->addStretch();
    connectSources();
    loadJournal();
    syncRows();
    syncWeek();
}

void TodayPanel::connectSources()
{
    m_save.setSingleShot(true);
    m_save.setInterval(saveDelayMs);
    connect(&m_save, &QTimer::timeout, this, &TodayPanel::saveNow);
    connect(m_session, &RoutineSession::slotsChanged, this, &TodayPanel::syncRows);
    connect(m_timer, &RoutineTimerController::changed, this, &TodayPanel::syncRows);
    connect(m_settings, &Settings::valueChanged, this, [this](setting::Key key) {
        if (key == setting::Key::PracticeTimerMinutes || key == setting::Key::PracticeModuleEnabled
            || key == setting::Key::StatsMinDayMinutes) {
            syncRows();
            syncWeek();
        }
    });
    connect(m_stats, &StatsModel::changed, this, &TodayPanel::syncWeek);
}

/// "이번 주  월✓ 화✓ 수— 목◐" under the journal.
void TodayPanel::buildWeekRow(QVBoxLayout *into)
{
    auto *week = new QHBoxLayout();
    week->setSpacing(m_theme->spacing(theme::Spacing::Control));
    week->addWidget(secondary(tr("이번 주"), *m_theme, this));
    m_week = inkLabel(*m_theme, theme::TypeStyle::Body, theme::Token::ContentColorDefault, true, this);
    m_week->setAccessibleName(tr("이번 주 연습한 날"));
    week->addWidget(m_week);
    week->addStretch();
    into->addLayout(week);
}

/// 오늘 할 것: the three module rows and the hint under them.
void TodayPanel::buildList(QVBoxLayout *into)
{
    QVBoxLayout *list = group(into, *m_theme, this, true);
    list->addWidget(groupLabel(tr("오늘 할 것"), *m_theme, this));
    for (int module = 0; module < moduleCount; ++module) {
        m_rows[static_cast<std::size_t>(module)] = buildRow(list, module);
    }
    list->addWidget(caption(tr("체크 = 오늘 포함 · 분 = 환경설정 › 연습과 같은 값"), *m_theme, this));
}

/// [✓] 02 쉘 + 드랍 2 ............ 03:20 / [10분]
///       다이어토닉 루프
///     ? 3도와 7도만 잡으면 ...
TodayPanel::Row TodayPanel::buildRow(QVBoxLayout *into, int module)
{
    const auto &modules = m_session->definition().modules;
    const auto at = static_cast<std::size_t>(module);
    const QString id = at < modules.size() ? QString::fromStdString(modules[at].id) : QString();
    const QString name = at < modules.size() ? QString::fromStdString(modules[at].name) : QString();
    Row row;
    auto *line = new QHBoxLayout();
    line->setSpacing(m_theme->spacing(theme::Spacing::Control));
    row.include = new QCheckBox(this);
    row.include->setAccessibleName(tr("오늘 포함 %1").arg(id));
    row.include->setToolTip(tr("오늘 할 것에 넣습니다"));
    connect(row.include, &QCheckBox::toggled, this, [this](bool) {
        writeEnabled();
    });
    line->addWidget(row.include, 0, Qt::AlignTop);
    buildNameColumn(row, line, id, name);
    row.elapsed = inkLabel(*m_theme, theme::TypeStyle::Body, theme::Token::ContentColorSecondary, true, this);
    row.elapsed->setAccessibleName(tr("진행 %1").arg(id));
    line->addWidget(row.elapsed, 0, Qt::AlignTop);
    line->addSpacing(-m_theme->spacing(theme::Spacing::Unit)); // "03:20 / 10분" reads as one
    buildMinutesBox(row, id);
    line->addWidget(row.minutes, 0, Qt::AlignTop);
    into->addLayout(line);
    buildTipRow(row, into, id);
    return row;
}

/// The name (a click enters the module) with the current mode under it.
void TodayPanel::buildNameColumn(Row &row, QHBoxLayout *line, const QString &id, const QString &name)
{
    auto *column = new QVBoxLayout();
    column->setSpacing(0);
    row.name = new QToolButton(this);
    row.name->setText(QStringLiteral("%1 %2").arg(id, name));
    row.name->setAccessibleName(tr("모듈 %1 %2").arg(id, name));
    row.name->setAutoRaise(true);
    connect(row.name, &QToolButton::clicked, this, [this, moduleId = id.toStdString()] {
        m_session->setModule(moduleId);
    });
    column->addWidget(row.name, 0, Qt::AlignLeft);
    row.mode = inkLabel(*m_theme, theme::TypeStyle::Caption, theme::Token::ContentColorSecondary, false, this);
    row.mode->setContentsMargins(m_theme->spacing(theme::Spacing::Control), 0, 0, 0);
    column->addWidget(row.mode);
    line->addLayout(column, 1);
}

/// "10분": typed or scrolled, no arrow buttons (the dock is narrow); the same value as 환경설정 › 연습.
void TodayPanel::buildMinutesBox(Row &row, const QString &id)
{
    row.minutes = new QSpinBox(this);
    row.minutes->setRange(1, maxTimerMinutes);
    row.minutes->setSuffix(tr("분"));
    row.minutes->setButtonSymbols(QAbstractSpinBox::NoButtons);
    row.minutes->setFixedWidth(QFontMetrics(row.minutes->font()).horizontalAdvance(QStringLiteral("120분"))
                               + (2 * m_theme->spacing(theme::Spacing::Control)));
    row.minutes->setAccessibleName(tr("분 %1").arg(id));
    row.minutes->setToolTip(tr("이 모듈의 타이머 길이"));
    connect(row.minutes, &QSpinBox::valueChanged, this, [this](int) {
        writeMinutes();
    });
}

/// The module's one sentence with its "?" (the whole text), shown under the current module only.
void TodayPanel::buildTipRow(Row &row, QVBoxLayout *into, const QString &id)
{
    row.tip = new QWidget(this);
    auto *tip = new QHBoxLayout(row.tip);
    tip->setContentsMargins(m_theme->spacing(theme::Spacing::SurfaceEdge), 0, 0, 0);
    tip->setSpacing(m_theme->spacing(theme::Spacing::Unit));
    row.tipMore = helpButton(tr("모듈 설명"), moduleHelp(id.toStdString()), *m_theme, this);
    tip->addWidget(row.tipMore, 0, Qt::AlignTop);
    row.tipText = secondary(QString(), *m_theme, this);
    row.tipText->setWordWrap(true);
    row.tipText->setAccessibleName(tr("모듈 설명"));
    tip->addWidget(row.tipText, 1);
    into->addWidget(row.tip);
}

/// 연습 일지: the memo while practising and the review afterwards (the forms cited in design-review section 3i:
/// when and what, the problem and what was done, what went well / not / next time).
void TodayPanel::buildJournal(QVBoxLayout *into, QAction *statsFull)
{
    auto *title = new QHBoxLayout();
    title->addWidget(groupLabel(tr("연습 일지"), *m_theme, this));
    title->addStretch();
    if (statsFull != nullptr) { // "30일 그래프는 기록" (the mockup's link): the full stats view
        auto *more = new QToolButton(this);
        more->setDefaultAction(statsFull);
        more->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        more->setAutoRaise(true);
        title->addWidget(more);
    }
    into->addLayout(title);
    buildMemo(into);
    buildReview(into);
}

/// 메모 · 연습 중: the problem and what was done about it, with the tempo (the forms' "practice log").
void TodayPanel::buildMemo(QVBoxLayout *into)
{
    auto *memoTitle = new QHBoxLayout();
    memoTitle->setSpacing(m_theme->spacing(theme::Spacing::Unit));
    memoTitle->addWidget(secondary(tr("메모 · 연습 중"), *m_theme, this));
    memoTitle->addWidget(helpButton(tr("메모"),
                                    tr("연습하면서 막힌 자리와 해 본 조치를 적습니다. 어느 코드에서 어느 "
                                       "손가락이 늦었는지, 템포를 몇에서 몇으로 올렸는지처럼 구체적으로 "
                                       "적으면 내일 이어서 할 수 있습니다."),
                                    *m_theme,
                                    this));
    memoTitle->addStretch();
    into->addLayout(memoTitle);
    m_memo = new QPlainTextEdit(this);
    m_memo->setPlaceholderText(tr("막힌 자리 · 해 본 조치 · ♩ 60 → 66"));
    m_memo->setAccessibleName(tr("연습 메모"));
    m_memo->setFixedHeight((QFontMetrics(m_memo->font()).lineSpacing() * memoLines)
                           + (2 * m_theme->spacing(theme::Spacing::Control)));
    connect(m_memo, &QPlainTextEdit::textChanged, this, &TodayPanel::scheduleSave);
    into->addWidget(m_memo);
}

/// 총평 · 끝나고: what went well, what did not, what to do next time (the forms' three reflection questions).
void TodayPanel::buildReview(QVBoxLayout *into)
{
    into->addWidget(secondary(tr("총평 · 끝나고"), *m_theme, this));
    const auto line = [this, into](const QString &placeholder, const QString &name) {
        auto *edit = new QLineEdit(this);
        edit->setPlaceholderText(placeholder);
        edit->setAccessibleName(name);
        connect(edit, &QLineEdit::textChanged, this, &TodayPanel::scheduleSave);
        into->addWidget(edit);
        return edit;
    };
    m_good = line(tr("잘된 것"), tr("총평 잘된 것"));
    m_bad = line(tr("아쉬운 것"), tr("총평 아쉬운 것"));
    m_next = line(tr("다음에"), tr("총평 다음에"));
}

QCheckBox *TodayPanel::includeBox(int module) const
{
    return m_rows[static_cast<std::size_t>(module)].include;
}

QSpinBox *TodayPanel::minutesBox(int module) const
{
    return m_rows[static_cast<std::size_t>(module)].minutes;
}

QToolButton *TodayPanel::nameButton(int module) const
{
    return m_rows[static_cast<std::size_t>(module)].name;
}

QString TodayPanel::timeText(int module) const
{
    return m_rows[static_cast<std::size_t>(module)].elapsed->text();
}

QString TodayPanel::tipText() const
{
    for (const Row &row : m_rows) {
        if (!row.tip->isHidden()) {
            return row.tipText->text();
        }
    }
    return {};
}

QString TodayPanel::weekText() const
{
    return m_week->text();
}

const std::filesystem::path &TodayPanel::journalPath() const
{
    return m_journalPath;
}

routine::PracticeJournal TodayPanel::journal() const
{
    return {m_memo->toPlainText().toStdString(),
            m_good->text().toStdString(),
            m_bad->text().toStdString(),
            m_next->text().toStdString()};
}

void TodayPanel::syncRows()
{
    for (int module = 0; module < moduleCount; ++module) {
        syncRow(module);
    }
}

/// The row's checks and minutes follow the settings; "▶" and the elapsed time mark the current module, "✓" a
/// finished segment; an unchecked module reads in the secondary ink (proposal b: it is not today's).
void TodayPanel::syncRow(int module)
{
    const Row &row = m_rows[static_cast<std::size_t>(module)];
    const auto at = static_cast<std::size_t>(module);
    const nlohmann::json enabled = m_settings->value(setting::Key::PracticeModuleEnabled);
    const bool included = !enabled.is_array() || enabled.size() <= at || enabled[at].get<bool>();
    const QSignalBlocker blockCheck(row.include);
    row.include->setChecked(included);
    const QSignalBlocker blockMinutes(row.minutes);
    row.minutes->setValue(m_timer->lengthSeconds(module) / secondsPerMinute);
    const bool current = RoutineTimerController::moduleIndexOf(m_session->state().moduleId) == module;
    const auto &modules = m_session->definition().modules;
    const QString name = at < modules.size() ? QString::fromStdString(modules[at].name) : QString();
    const QString id = at < modules.size() ? QString::fromStdString(modules[at].id) : QString();
    row.name->setText((current ? QStringLiteral("▶ ") : QString()) + id + QLatin1Char(' ') + name);
    row.name->setFont(m_theme->font(current ? theme::TypeStyle::BodyStrong : theme::TypeStyle::Body));
    QPalette palette = row.name->palette();
    palette.setColor(
        QPalette::ButtonText,
        m_theme->color(included ? theme::Token::ContentColorDefault : theme::Token::ContentColorSecondary));
    row.name->setPalette(palette);
    const routine::ModeDefinition *mode = current ? m_session->mode() : nullptr;
    row.mode->setVisible(mode != nullptr);
    if (mode != nullptr) {
        QString text = QString::fromStdString(mode->name);
        const auto scaleMode = m_session->state().options.find("mode");
        if (scaleMode != m_session->state().options.end()) {
            text += tr(" · 선법 %1").arg(QString::fromStdString(scaleMode->second));
        }
        row.mode->setText(text);
    }
    syncRowTime(row, module, current, id);
}

/// "03:20 /" on the current module, "10:00 ✓" once its segment is done, and the help sentence under the current
/// one.
void TodayPanel::syncRowTime(const Row &row, int module, bool current, const QString &id)
{
    const int elapsed = m_timer->timer().elapsedSeconds(module);
    const int length = m_timer->lengthSeconds(module);
    const bool done = length > 0 && elapsed >= length;
    if (done) {
        row.elapsed->setText(clock(elapsed) + QStringLiteral(" ✓"));
    } else if (current) {
        row.elapsed->setText(clock(elapsed) + QStringLiteral(" /"));
    } else {
        row.elapsed->clear();
    }
    row.elapsed->setVisible(done || current);
    row.tip->setVisible(current);
    if (current) {
        row.tipText->setText(firstSentence(moduleHelp(id.toStdString())));
    }
}

/// "월 ✓ 화 ✓ 수 — 목 ◐": each day of this week up to today, ✓ from stats.min-day-minutes, ◐ for less, — for
/// nothing (the 30-day graph is the full stats view).
void TodayPanel::syncWeek()
{
    const QDate today = QDate::currentDate();
    const QDate monday = today.addDays(1 - today.dayOfWeek());
    const int minSeconds = m_settings->intValue(setting::Key::StatsMinDayMinutes) * secondsPerMinute;
    const QLocale korean(QLocale::Korean);
    QStringList days;
    for (int i = 0; i < daysInWeek; ++i) {
        const QDate day = monday.addDays(i);
        if (day > today) {
            break;
        }
        const int seconds = m_stats->secondsOn(localDayOf(day));
        days << korean.dayName(day.dayOfWeek(), QLocale::NarrowFormat) + dayMark(seconds, minSeconds);
    }
    m_week->setText(days.join(QLatin1Char(' ')));
}

void TodayPanel::writeEnabled()
{
    nlohmann::json enabled = nlohmann::json::array();
    for (const Row &row : m_rows) {
        enabled.push_back(row.include->isChecked());
    }
    m_settings->setValue(setting::Key::PracticeModuleEnabled, enabled);
}

void TodayPanel::writeMinutes()
{
    nlohmann::json minutes = nlohmann::json::array();
    for (const Row &row : m_rows) {
        minutes.push_back(row.minutes->value());
    }
    m_settings->setValue(setting::Key::PracticeTimerMinutes, minutes);
}

void TodayPanel::loadJournal()
{
    const auto loaded = routine::loadJournal(m_journalPath);
    if (!loaded) {
        emit journalError(errorText(loaded.error()));
        return;
    }
    m_loading = true;
    m_memo->setPlainText(QString::fromStdString(loaded->memo));
    m_good->setText(QString::fromStdString(loaded->good));
    m_bad->setText(QString::fromStdString(loaded->bad));
    m_next->setText(QString::fromStdString(loaded->next));
    m_loading = false;
}

void TodayPanel::scheduleSave()
{
    if (!m_loading) {
        m_save.start();
    }
}

void TodayPanel::saveNow()
{
    m_save.stop();
    if (const auto saved = routine::saveJournal(m_journalPath, journal()); !saved) {
        emit journalError(errorText(saved.error()));
    }
}

} // namespace cc::ui
