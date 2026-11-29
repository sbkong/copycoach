// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/statsfullview.h"

#include "core/routine/definition.h"
#include "core/theory/constants.h"
#include "core/theory/pitch.h"
#include "ui/routine/statscalendar.h"
#include "ui/routine/statsmodel.h"
#include "ui/theme/theme.h"

#include <QDateTime>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <chrono>
#include <map>

namespace cc::ui
{

namespace
{

using theme::Token;

constexpr int secondsPerMinute = 60;
constexpr int recentDays = 7; // the second tile
constexpr int staleDays = 7; // a module not run for this long is worth doing again
constexpr int recentRuns = 10; // rows of the "최근 연습" list
constexpr std::string_view emptyText = "아직 기록이 없습니다. 루틴 타이머를 시작하면 자동으로 쌓입니다.";

QString minutesText(int seconds)
{
    return QObject::tr("%1분").arg(seconds / secondsPerMinute);
}

QLabel *sectionTitle(const QString &text, const Theme &theme, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setFont(theme.font(theme::TypeStyle::BodyStrong));
    return label;
}

/// A rounded box in the second layer colour: the tiles and the list bodies.
QFrame *box(const Theme &theme, QWidget *parent)
{
    auto *frame = new QFrame(parent);
    frame->setAutoFillBackground(true);
    QPalette palette = frame->palette();
    palette.setColor(QPalette::Window, theme.color(Token::BackgroundLayer2Color));
    frame->setPalette(palette);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    frame->setContentsMargins(edge, edge, edge, edge);
    return frame;
}

QDateTime localTime(stats::TimePoint at)
{
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(at.time_since_epoch()).count();
    return QDateTime::fromSecsSinceEpoch(seconds).toLocalTime();
}

QString keysText(const std::vector<std::string> &keys)
{
    QStringList names;
    for (const std::string &key : keys) {
        names.push_back(QString::fromStdString(key));
    }
    return names.join(QStringLiteral(" · "));
}

} // namespace

StatsFullView::StatsFullView(const Theme &theme,
                             const StatsModel &model,
                             const routine::RoutineDefinition &definition,
                             QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_model(&model)
    , m_definition(&definition)
    , m_content(new QWidget(this))
    , m_layout(new QVBoxLayout(m_content))
{
    setAccessibleName(tr("연습 기록"));
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(m_content);
    outer->addWidget(scroll);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    m_layout->setContentsMargins(edge, edge, edge, edge);
    m_layout->setSpacing(theme.spacing(theme::Spacing::Control));
    buildTiles();
    buildCalendar();
    buildLists();
    connect(m_model, &StatsModel::changed, this, &StatsFullView::sync);
    connect(m_theme, &Theme::changed, this, &StatsFullView::applyTheme);
    applyTheme();
    sync();
}

CalendarView *StatsFullView::calendar() const
{
    return m_calendar;
}

DaysChartView *StatsFullView::chart() const
{
    return m_chart;
}

QString StatsFullView::listText(const QString &title) const
{
    const auto it = std::ranges::find(m_lists, title, &ListSection::title);
    return it == m_lists.end() ? QString() : it->body->text();
}

/// 오늘 · 최근 7일 · 연속 연습 · 전체, one row of four equal boxes.
void StatsFullView::buildTiles()
{
    auto *row = new QHBoxLayout();
    row->setSpacing(m_theme->spacing(theme::Spacing::Control));
    for (const QString &caption : {tr("오늘"), tr("최근 7일"), tr("연속 연습"), tr("전체")}) {
        QFrame *frame = box(*m_theme, m_content);
        auto *column = new QVBoxLayout(frame);
        auto *title = new QLabel(caption, frame);
        title->setFont(m_theme->font(theme::TypeStyle::Caption));
        column->addWidget(title);
        auto *value = new QLabel(frame);
        value->setFont(m_theme->font(theme::TypeStyle::BodyLargeStrong, true));
        value->setAccessibleName(caption);
        column->addWidget(value);
        row->addWidget(frame, 1);
        m_tiles.push_back(Tile{value});
    }
    m_layout->addLayout(row);
}

/// "연습 달력": the month header, the grid and, under its own title, the 14-day chart.
void StatsFullView::buildCalendar()
{
    QVBoxLayout *layout = m_layout;
    layout->addWidget(sectionTitle(tr("연습 달력"), *m_theme, m_content));
    m_calendar = new CalendarView(*m_theme, *m_model, m_content);
    layout->addLayout(buildMonthHeader());
    layout->addWidget(m_calendar);
    layout->addWidget(sectionTitle(tr("최근 14일 연습 시간"), *m_theme, m_content));
    m_chart = new DaysChartView(*m_theme, *m_model, m_content);
    layout->addWidget(m_chart);
}

/// Month buttons, the month, "이번 달", and the month's total at the right.
QLayout *StatsFullView::buildMonthHeader()
{
    auto *header = new QHBoxLayout();
    auto *previous = new QToolButton(m_content);
    previous->setText(tr("<"));
    previous->setAccessibleName(tr("이전 달"));
    header->addWidget(previous);
    m_monthLabel = new QLabel(m_content);
    m_monthLabel->setFont(m_theme->font(theme::TypeStyle::BodyStrong));
    m_monthLabel->setAccessibleName(tr("달력 월"));
    header->addWidget(m_monthLabel);
    auto *next = new QToolButton(m_content);
    next->setText(tr(">"));
    next->setAccessibleName(tr("다음 달"));
    header->addWidget(next);
    auto *thisMonth = new QToolButton(m_content);
    thisMonth->setText(tr("이번 달"));
    header->addWidget(thisMonth);
    header->addStretch();
    m_monthSummary = new QLabel(m_content);
    m_monthSummary->setFont(m_theme->font(theme::TypeStyle::Caption, true));
    m_monthSummary->setAccessibleName(tr("이번 달 요약"));
    header->addWidget(m_monthSummary);
    const auto show = [this](int monthsFromShown, bool today) {
        m_calendar->setMonth(today ? QDate::currentDate() : m_calendar->month().addMonths(monthsFromShown));
        syncCalendarHeader();
    };
    connect(previous, &QToolButton::clicked, this, [show] {
        show(-1, false);
    });
    connect(next, &QToolButton::clicked, this, [show] {
        show(1, false);
    });
    connect(thisMonth, &QToolButton::clicked, this, [show] {
        show(0, true);
    });
    return header;
}

void StatsFullView::buildLists()
{
    for (const QString &title : {tr("연습 종류별"), tr("다시 하면 좋을 연습"), tr("연습별 기록"), tr("최근 연습")}) {
        m_lists.push_back(ListSection{title, addList(title)});
    }
    QVBoxLayout *layout = m_layout;
    auto *footer = new QHBoxLayout();
    footer->addStretch();
    m_clear = new QPushButton(tr("기록 모두 지우기"), m_content);
    m_clear->setAccessibleName(tr("기록 모두 지우기"));
    connect(m_clear, &QPushButton::clicked, this, &StatsFullView::clearRequested);
    footer->addWidget(m_clear);
    layout->addLayout(footer);
    layout->addStretch();
}

QLabel *StatsFullView::addList(const QString &title)
{
    QVBoxLayout *layout = m_layout;
    layout->addWidget(sectionTitle(title, *m_theme, m_content));
    QFrame *frame = box(*m_theme, m_content);
    auto *column = new QVBoxLayout(frame);
    auto *body = new QLabel(frame);
    body->setWordWrap(true);
    body->setTextInteractionFlags(Qt::TextSelectableByMouse);
    body->setAccessibleName(title);
    column->addWidget(body);
    layout->addWidget(frame);
    return body;
}

void StatsFullView::sync()
{
    syncTiles();
    syncCalendarHeader();
    syncLists();
    m_clear->setEnabled(m_model->hasRecords());
}

void StatsFullView::syncTiles()
{
    m_tiles[0].value->setText(tr("%1분").arg(m_model->todayMinutes()));
    m_tiles[1].value->setText(minutesText(m_model->recentSeconds(recentDays)));
    m_tiles[2].value->setText(tr("%1일").arg(m_model->streakDays()));
    m_tiles[3].value->setText(tr("%1회 · %2").arg(m_model->runs().size()).arg(minutesText(m_model->totalSeconds())));
}

void StatsFullView::syncCalendarHeader()
{
    const QDate month = m_calendar->month();
    m_monthLabel->setText(tr("%1년 %2월").arg(month.year()).arg(month.month()));
    m_monthSummary->setText(tr("%1일 연습 · %2분").arg(m_calendar->practisedDays()).arg(m_calendar->monthMinutes()));
}

void StatsFullView::syncLists()
{
    if (!m_model->hasRecords()) {
        for (const ListSection &section : m_lists) {
            setList(section.title, {});
        }
        return;
    }
    setList(tr("연습 종류별"), perModuleLines());
    setList(tr("다시 하면 좋을 연습"), suggestionLines());
    setList(tr("연습별 기록"), perModeLines());
    setList(tr("최근 연습"), recentLines());
}

/// Empty lines show the empty-state sentence in the secondary colour (stats.md section 7).
void StatsFullView::setList(const QString &title, const QStringList &lines)
{
    const auto it = std::ranges::find(m_lists, title, &ListSection::title);
    if (it == m_lists.end()) {
        return;
    }
    const bool empty = lines.isEmpty();
    it->body->setText(empty ? QString::fromUtf8(emptyText.data(), static_cast<qsizetype>(emptyText.size()))
                            : lines.join(QLatin1Char('\n')));
    QPalette palette = it->body->palette();
    palette.setColor(QPalette::WindowText,
                     m_theme->color(empty ? Token::ContentColorSecondary : Token::ContentColorDefault));
    it->body->setPalette(palette);
}

/// "스케일 · 32분 · 3회 · 40 %" per module in definition order; modules never run are left out.
QStringList StatsFullView::perModuleLines() const
{
    std::map<std::string, std::pair<int, int>> totals; // module -> {seconds, runs}
    for (const stats::RoutineRun &run : m_model->runs()) {
        totals[run.module].first += run.seconds;
        totals[run.module].second += 1;
    }
    const int all = std::max(1, m_model->totalSeconds());
    QStringList lines;
    for (const routine::ModuleDefinition &module : m_definition->modules) {
        const auto it = totals.find(module.id);
        if (it == totals.end()) {
            continue;
        }
        const int share = ((100 * it->second.first) + (all / 2)) / all;
        lines.push_back(tr("%1 · %2 · %3회 · %4 %")
                            .arg(QString::fromStdString(module.name), minutesText(it->second.first))
                            .arg(it->second.second)
                            .arg(share));
    }
    return lines;
}

/// Modules with modes that were never run or not for a week, and keys no module start listed in 28 days.
QStringList StatsFullView::suggestionLines() const
{
    const QDate today = QDate::currentDate();
    QStringList lines;
    for (const routine::ModuleDefinition &module : m_definition->modules) {
        if (module.modes.empty()) {
            continue; // on hold (04): nothing to practise yet
        }
        const auto last = std::ranges::find(m_model->runs(), module.id, &stats::RoutineRun::module);
        const QString name = QString::fromStdString(module.name);
        if (last == m_model->runs().end()) {
            lines.push_back(tr("%1 · 아직 한 번도 안 함").arg(name));
            continue;
        }
        const qint64 ago = localTime(last->startedAt).date().daysTo(today);
        if (ago >= staleDays) {
            lines.push_back(tr("%1 · %2일 전이 마지막").arg(name).arg(ago));
        }
    }
    QStringList missing;
    for (theory::PitchClass pitchClass = 0; pitchClass < theory::pitchClassCount; ++pitchClass) {
        const std::string key(theory::flatName(pitchClass));
        const auto covered = [&key](const auto &perModule) {
            return perModule.second.contains(key);
        };
        if (!std::ranges::any_of(m_model->coverage(), covered)) {
            missing.push_back(QString::fromStdString(key));
        }
    }
    if (!missing.isEmpty()) {
        lines.push_back(tr("키 %1 · 최근 28일 동안 없음").arg(missing.join(QStringLiteral(" · "))));
    }
    return lines;
}

/// "쉘 + 드랍 2 · 세컨더리 도미넌트 · 12분 · 2회 · 마지막 11-28", most recent first.
QStringList StatsFullView::perModeLines() const
{
    struct Entry {
        int seconds = 0;
        int count = 0;
        stats::TimePoint last;
    };
    std::map<std::pair<std::string, std::string>, Entry> entries;
    for (const stats::RoutineRun &run : m_model->runs()) { // newest first: the first sighting is the latest
        Entry &entry = entries[{run.module, run.mode}];
        if (entry.count == 0) {
            entry.last = run.startedAt;
        }
        entry.seconds += run.seconds;
        entry.count += 1;
    }
    std::vector<std::pair<std::pair<std::string, std::string>, Entry>> sorted(entries.begin(), entries.end());
    std::ranges::sort(sorted, [](const auto &a, const auto &b) {
        return a.second.last > b.second.last;
    });
    QStringList lines;
    for (const auto &[key, entry] : sorted) {
        lines.push_back(tr("%1 · %2 · %3 · %4회 · 마지막 %5")
                            .arg(moduleName(key.first), modeName(key.first, key.second), minutesText(entry.seconds))
                            .arg(entry.count)
                            .arg(localTime(entry.last).toString(QStringLiteral("MM-dd"))));
    }
    return lines;
}

/// "11-29 (일) 10:13 · 쉘 + 드랍 2 · 다이어토닉 루프 · 키 C · F · 8분", the latest ten.
QStringList StatsFullView::recentLines() const
{
    const QLocale korean(QLocale::Korean);
    QStringList lines;
    for (const stats::RoutineRun &run : m_model->runs()) {
        if (lines.size() >= recentRuns) {
            break;
        }
        const QDateTime at = localTime(run.startedAt);
        lines.push_back(tr("%1 (%2) %3 · %4 · %5 · 키 %6 · %7")
                            .arg(at.toString(QStringLiteral("MM-dd")),
                                 korean.dayName(at.date().dayOfWeek(), QLocale::ShortFormat),
                                 at.toString(QStringLiteral("HH:mm")),
                                 moduleName(run.module),
                                 modeName(run.module, run.mode),
                                 keysText(run.keys),
                                 minutesText(run.seconds)));
    }
    return lines;
}

QString StatsFullView::moduleName(const std::string &id) const
{
    const auto it = std::ranges::find(m_definition->modules, id, &routine::ModuleDefinition::id);
    return it == m_definition->modules.end() ? QString::fromStdString(id) : QString::fromStdString(it->name);
}

QString StatsFullView::modeName(const std::string &moduleId, const std::string &modeId) const
{
    const auto module = std::ranges::find(m_definition->modules, moduleId, &routine::ModuleDefinition::id);
    if (module == m_definition->modules.end()) {
        return QString::fromStdString(modeId);
    }
    const auto mode = std::ranges::find(module->modes, modeId, &routine::ModeDefinition::id);
    return mode == module->modes.end() ? QString::fromStdString(modeId) : QString::fromStdString(mode->name);
}

void StatsFullView::applyTheme()
{
    for (QFrame *frame : m_content->findChildren<QFrame *>()) {
        if (frame->autoFillBackground()) {
            QPalette palette = frame->palette();
            palette.setColor(QPalette::Window, m_theme->color(Token::BackgroundLayer2Color));
            frame->setPalette(palette);
        }
    }
    syncLists();
    m_calendar->update();
    m_chart->update();
}

} // namespace cc::ui
