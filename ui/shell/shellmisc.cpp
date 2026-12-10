// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/shell/shell.h"

#include "core/score/musicxmlexport.h"
#include "core/stats/event.h"
#include "core/stats/reader.h"
#include "core/theory/weekdayplan.h"
#include "core/version.h"
#include "ui/audio/audioservice.h"
#include "ui/copy/copystatsmodel.h"
#include "ui/copy/projectsession.h"
#include "ui/prefs/inlinemessage.h"
#include "ui/prefs/preferencesdialog.h"
#include "ui/routine/adjustdialog.h"
#include "ui/routine/helpoverlay.h"
#include "ui/routine/optionnames.h"
#include "ui/routine/routinesession.h"
#include "ui/routine/statsfullview.h"
#include "ui/routine/statsmodel.h"
#include "ui/score/scoreeditor.h"
#include "ui/score/scoreview.h"
#include "ui/shell/actionregistry.h"
#include "ui/shell/commandpalette.h"
#include "ui/shell/errortext.h"

#include <QCoreApplication>
#include <QDate>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <string>

// The small window-level actions (ia.md section 2 menus): full screen, select all / go to measure in the
// copy score, the help menu (manual = the repository README, shortcuts = the preferences page, about = an
// inline line with the licence folder), the stats export (the file dialog, one of the three allowed kinds)
// and "오늘 루틴 다시 배정" (the weekday plan's mode and keys back onto the routine session).
namespace cc::ui
{

using action::Id;

namespace
{

constexpr const char *manualUrl = "https://github.com/sbkong/copycoach#readme";
constexpr int statsDialogWidthPercent = 80; // of the shell window; the view scrolls when it is smaller
constexpr int statsDialogHeightPercent = 90;

QString fromView(std::string_view text)
{
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

} // namespace

void Shell::wireMiscActions()
{
    m_actions->action(Id::ViewFullscreen)->setCheckable(true);
    connect(m_actions->action(Id::ViewFullscreen), &QAction::toggled, this, [this](bool on) {
        if (on) {
            showFullScreen();
        } else {
            showNormal();
        }
    });
    connect(m_actions->action(Id::EditSelectAll), &QAction::triggered, this, &Shell::selectAllMeasures);
    connect(m_actions->action(Id::EditGoTo), &QAction::triggered, this, [this] {
        m_palette->openWithQuery(tr("마디 "));
    });
    connect(m_actions->action(Id::HelpManual), &QAction::triggered, this, [] {
        QDesktopServices::openUrl(QUrl(QString::fromUtf8(manualUrl)));
    });
    connect(m_actions->action(Id::HelpShortcuts), &QAction::triggered, this, [this] {
        showPreferences(static_cast<int>(PreferencesPage::Shortcuts));
    });
    connect(m_actions->action(Id::HelpAbout), &QAction::triggered, this, &Shell::showAbout);
    connect(m_actions->action(Id::FileExportStats), &QAction::triggered, this, &Shell::exportStats);
    connect(m_actions->action(Id::FileExportScore), &QAction::triggered, this, &Shell::exportScore);
    connect(m_actions->action(Id::RoutineTodayReassign), &QAction::triggered, this, &Shell::reassignToday);
    connect(m_actions->action(Id::RoutineTodayAdjust), &QAction::triggered, this, &Shell::showAdjustDialog);
}

void Shell::selectAllMeasures()
{
    if (m_active != workspace::Id::Copy || !m_scoreView->hasScore() || m_scoreView->score().measures.empty()) {
        return;
    }
    m_scoreView->setSelectedMeasures(std::pair{std::size_t{0}, m_scoreView->score().measures.size() - 1});
}

/// edit.go-to: the measure becomes the cursor's and the selection (1-based from the palette).
void Shell::goToMeasure(int measure)
{
    if (m_active != workspace::Id::Copy || !m_scoreView->hasScore() || measure < 1) {
        return;
    }
    const auto index = static_cast<std::size_t>(measure - 1);
    if (index >= m_scoreView->score().measures.size()) {
        showStatus(tr("마디 %1이 없습니다. 전체 %2마디").arg(measure).arg(m_scoreView->score().measures.size()));
        return;
    }
    m_editor->setCursor(BeatLocation{index, 0, 1, 0});
    m_scoreView->setSelectedMeasures(std::pair{index, index});
    showStatus(tr("마디 %1").arg(measure));
}

/// help.about: version and licences in one inline line; the folder next to the executable holds the
/// third-party texts the build copies there.
void Shell::showAbout()
{
    const QString text = tr("CopyCoach %1 · 자체 코드 MIT · 서드파티 라이선스는 실행 파일 옆 licenses/ 폴더")
                             .arg(fromView(appVersion()));
    m_shellMessage->show(MessageKind::Info,
                         text,
                         {MessageAction{tr("라이선스 폴더 열기"),
                                        [] {
                                            QDesktopServices::openUrl(QUrl::fromLocalFile(
                                                QCoreApplication::applicationDirPath() + QStringLiteral("/licenses")));
                                        }},
                          MessageAction{tr("닫기"), [this] {
                                            m_shellMessage->clear();
                                        }}});
}

/// file.export-stats: every event of stats.db as CSV (stats.md section 7).
void Shell::exportStats()
{
    if (m_statsReader == nullptr) {
        showStatus(tr("기록이 꺼져 있어 내보낼 것이 없습니다"));
        return;
    }
    const QString file = QFileDialog::getSaveFileName(this,
                                                      tr("기록 내보내기"),
                                                      QDir::homePath() + QStringLiteral("/copycoach-stats.csv"),
                                                      tr("CSV (*.csv)"));
    if (file.isEmpty()) {
        return;
    }
    exportStatsTo(std::filesystem::path(file.toStdWString()));
}

void Shell::exportStatsTo(const std::filesystem::path &path)
{
    if (const Result<void> r = m_statsReader->exportCsv(path); !r) {
        showStatus(errorText(r.error()));
        return;
    }
    showStatus(tr("기록을 내보냈습니다: %1").arg(QString::fromStdWString(path.wstring())));
}

/// file.export-score: the copy score as MusicXML 4.0 (score-data-path.md section 8), named after the project.
void Shell::exportScore()
{
    if (m_active != workspace::Id::Copy || !m_scoreView->hasScore()) {
        showStatus(tr("내보낼 악보가 없습니다"));
        return;
    }
    const QString file = QFileDialog::getSaveFileName(this,
                                                      tr("악보 내보내기"),
                                                      QDir::homePath() + QStringLiteral("/") + m_project->title()
                                                          + QStringLiteral(".musicxml"),
                                                      tr("MusicXML (*.musicxml *.xml)"));
    if (file.isEmpty()) {
        return;
    }
    exportScoreTo(std::filesystem::path(file.toStdWString()));
}

void Shell::exportScoreTo(const std::filesystem::path &path)
{
    if (const Result<void> r = score::writeMusicXml(path, m_editor->score(), m_project->title().toStdString()); !r) {
        showStatus(errorText(r.error()));
        return;
    }
    showStatus(tr("악보를 내보냈습니다: %1").arg(QString::fromStdWString(path.wstring())));
}

/// routine.today.reassign: today's weekday plan (routine-spec.md section 6) back onto the session, after the
/// user changed keys or mode by hand. A review day only resets the keys.
/// The loss dialog (one of the three allowed): how much goes, no undo; then the store empties and the models
/// read again.
/// routine.today.adjust: the 오늘 조정 dialog (user 2026-12-06; the fourth dialog kind, by the user's request).
void Shell::showAdjustDialog()
{
    AdjustDialog dialog(*m_theme, *m_settings, *m_session, *m_timer, this);
    dialog.exec();
}

void Shell::showStatsFull()
{
    if (m_statsDialog == nullptr) {
        m_statsDialog = new QDialog(this);
        m_statsDialog->setWindowTitle(tr("통계"));
        auto *view =
            new StatsFullView(*m_theme, *m_statsModel, m_session->definition(), m_paths->userDir, m_statsDialog);
        connect(view, &StatsFullView::clearRequested, this, &Shell::clearRecords);
        auto *layout = new QVBoxLayout(m_statsDialog);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(view);
        m_statsDialog->resize(width() * statsDialogWidthPercent / 100, height() * statsDialogHeightPercent / 100);
    }
    m_statsDialog->show();
    m_statsDialog->raise();
    m_statsDialog->activateWindow();
}

void Shell::showHelp(const QString &topic)
{
    if (m_helpOverlay == nullptr) {
        m_helpOverlay = new HelpOverlay(*m_theme, *m_settings, *m_session, m_paths->dataDir / "help", this);
        connect(m_helpOverlay, &HelpOverlay::listenRequested, this, &Shell::listenHelpExample);
        connect(m_helpOverlay, &HelpOverlay::showOnBoardRequested, this, &Shell::showHelpExampleOnBoard);
    }
    if (!m_helpOverlay->showTopic(topic.toStdString())) {
        return;
    }
    m_helpOverlay->popUpOver(this);
}

namespace
{

/// The MIDI notes of a slot that the root display leaves on.
std::vector<int> midisOf(const Slot &slot, RootDisplay display, const theory::Tuning &tuning)
{
    std::vector<int> midis;
    midis.reserve(std::max(slot.pattern.size(), slot.notes.size()));
    for (const theory::StringFret &position : slot.pattern) { // a rudiment: the pass as it is played (repeats too)
        midis.push_back(tuning.pitchAt(position));
    }
    if (!midis.empty()) {
        return midis;
    }
    for (const SlotNote &note : slot.notes) {
        if (noteShown(note, display)) {
            midis.push_back(tuning.pitchAt(note.position));
        }
    }
    return midis;
}

/// One slot's preview steps: a scale run is one note per step, a chord is one step of all its notes.
void appendSteps(std::vector<std::vector<int>> &steps,
                 const Slot &slot,
                 RootDisplay display,
                 const theory::Tuning &tuning)
{
    const std::vector<int> midis = midisOf(slot, display, tuning);
    if (!slot.isScaleRun) {
        steps.push_back(midis);
        return;
    }
    for (const int midi : midis) {
        steps.push_back({midi});
    }
}

/// The preview steps for the whole example, slot after slot.
std::vector<std::vector<int>>
previewSteps(const std::vector<Slot> &run, RootDisplay display, const theory::Tuning &tuning)
{
    std::vector<std::vector<int>> steps;
    for (const Slot &slot : run) {
        appendSteps(steps, slot, display, tuning);
    }
    return steps;
}

bool anyRun(const std::vector<Slot> &run)
{
    return std::ranges::any_of(run, [](const Slot &slot) {
        return slot.isScaleRun;
    });
}

} // namespace

/// [들어보기]: a scale run note by note, chords one after another; the dots that are on (the root display of the
/// example), on the guitar.
void Shell::listenHelpExample()
{
    constexpr int runStepMs = 250;
    constexpr int chordStepMs = 900;
    const auto &example = m_helpOverlay->topic().example;
    const RootDisplay display = example && example->rootHidden ? RootDisplay::Hide : RootDisplay::Show;
    const std::vector<Slot> &shown = m_helpOverlay->exampleSlots();
    m_audio->preview(previewSteps(shown, display, m_session->tuning()), anyRun(shown) ? runStepMs : chordStepMs);
}

/// [지판에서 보기]: the example's module, mode and options onto the session, its first slot selected.
void Shell::showHelpExampleOnBoard()
{
    const auto &example = m_helpOverlay->topic().example;
    if (!example) {
        return;
    }
    m_session->setModule(example->moduleId);
    m_session->setMode(example->modeId);
    for (const auto &[name, value] : example->options) {
        m_session->setOption(name, value);
    }
    m_session->setSelectedSlot(example->firstSlot);
}

void Shell::clearRecords()
{
    if (m_stats == nullptr || m_statsModel == nullptr) {
        return;
    }
    QMessageBox box(m_statsDialog != nullptr ? static_cast<QWidget *>(m_statsDialog) : this);
    box.setIcon(QMessageBox::Warning);
    box.setText(tr("연습 기록을 모두 지울까요?"));
    box.setInformativeText(tr("%1회 · %2분의 기록이 사라집니다. 되돌릴 수 없습니다.")
                               .arg(m_statsModel->runs().size())
                               .arg(m_statsModel->totalSeconds() / 60));
    const QPushButton *erase = box.addButton(tr("지우기"), QMessageBox::DestructiveRole);
    box.addButton(tr("취소"), QMessageBox::RejectRole);
    box.setDefaultButton(QMessageBox::NoButton);
    box.exec();
    if (box.clickedButton() != erase) {
        return;
    }
    if (const auto r = m_stats->clearAll(); !r) {
        showStatus(errorText(r.error()));
        return;
    }
    m_statsModel->refresh();
    if (m_copyStatsModel != nullptr) {
        m_copyStatsModel->refresh();
    }
    showStatus(tr("연습 기록을 모두 지웠습니다"));
}

void Shell::reassignToday()
{
    m_session->applyTodayPlan();
    const theory::WeekdayPlan &plan = m_session->todayPlan();
    const QString keys = keyLabel(plan.keys[0]) + QStringLiteral(" · ") + keyLabel(plan.keys[1]);
    showStatus(plan.review ? tr("복습일: 키 %1").arg(keys)
                           : tr("요일 루틴으로: 선법 %1 · 키 %2").arg(plan.mode).arg(keys));
}

} // namespace cc::ui
