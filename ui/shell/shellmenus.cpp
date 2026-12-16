// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// Shell: menu bar, toolbar, status bar and the action wiring (ia.md section 1 menu contents).
#include "ui/shell/shell.h"

#include "core/project/project.h"
#include "core/score/gpimport.h"
#include "core/score/musicxmlimport.h"
#include "core/theory/pitch.h"
#include "ui/audio/audioservice.h"
#include "ui/copy/copyrecorder.h"
#include "ui/copy/projectsession.h"
#include "ui/copy/stages.h"
#include "ui/jobs/jobservice.h"
#include "ui/prefs/preferencesdialog.h"
#include "ui/routine/instrumentpanel.h"
#include "ui/routine/pickbar.h"
#include "ui/routine/routinepanes.h"
#include "ui/routine/routinescore.h"
#include "ui/routine/routinesession.h"
#include "ui/routine/routinetimer.h"
#include "ui/routine/statsmodel.h"
#include "ui/score/scoreeditor.h"
#include "ui/score/scoreview.h"
#include "ui/shell/actionregistry.h"
#include "ui/shell/commandpalette.h"
#include "ui/shell/errortext.h"
#include "ui/shell/jobschip.h"
#include "ui/shell/settings.h"
#include "ui/theme/icons.h"
#include "ui/theme/ink.h"
#include "ui/theme/theme.h"

#include <QActionGroup>
#include <QApplication>
#include <QDockWidget>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QSpinBox>
#include <QStatusBar>
#include <QToolBar>
#include <QToolButton>

#include <algorithm>
#include <array>
#include <cctype>
#include <span>

namespace cc::ui
{

namespace
{

using action::Id;

constexpr Id separator = Id::Count;

// Menu contents (ia.md section 1). Template ids expand to all their instances.
constexpr std::array fileMenu{Id::FileNew,
                              Id::FileOpen,
                              Id::FileImport,
                              separator,
                              Id::FileSave,
                              Id::FileSaveAs,
                              separator,
                              Id::FileExportScore,
                              Id::FilePrint,
                              Id::FileExportStats};
constexpr std::array editMenu{Id::EditUndo,
                              Id::EditRedo,
                              Id::EditCut,
                              Id::EditCopy,
                              Id::EditPaste,
                              Id::EditSelectAll,
                              separator,
                              Id::EditGoTo};
// 모드: the workspace switch (user 2026-11-29): off the toolbar, two clicks away, the menu title names the
// current one ("모드: 루틴").
constexpr std::array modeMenu{Id::WorkspaceRoutine, Id::WorkspaceCopy};
constexpr std::array viewMenu{Id::ViewDockNavigator,
                              Id::ViewDockInspector,
                              Id::ViewDockBottom,
                              Id::ViewDockInstrument,
                              Id::ViewDockStats,
                              Id::ViewDockVideo,
                              Id::ViewDockStemMixer,
                              Id::ViewStatsFull,
                              separator,
                              Id::InstrumentKeyboardStrip,
                              Id::InstrumentScoreStrip,
                              Id::FretboardLabel,
                              Id::FretboardColor,
                              separator,
                              Id::ViewFullscreen,
                              Id::ViewRestore,
                              separator,
                              Id::ViewThemeDark,
                              Id::ViewThemeLight,
                              Id::ViewThemeSystem,
                              separator,
                              Id::AppCommandPalette};
constexpr std::array playMenu{Id::TransportPlayPause,
                              Id::TransportPlayFromStart,
                              Id::TransportStop,
                              Id::TransportLoop,
                              Id::TransportCountIn,
                              Id::TransportMetronome,
                              Id::TransportRecord,
                              separator,
                              Id::TransportPanic};
// No 루틴 / 카피 menus (user 2026-12-07): every routine and copy action is on the screen, and the command palette
// lists them all with their shortcuts, so a menu that only repeats them earns no space in the bar.
constexpr std::array settingsMenu{Id::AppPreferences, Id::AppKeymapEditor, separator, Id::ViewResetLayout};
constexpr std::array helpMenu{Id::HelpManual, Id::HelpShortcuts, separator, Id::HelpAbout};

struct MenuSpec {
    const char *title = nullptr;
    std::span<const Id> items;
};

constexpr std::array<MenuSpec, 7> menus{{
    {"파일(&F)", fileMenu},
    {"모드(&M)", modeMenu},
    {"편집(&E)", editMenu},
    {"보기(&V)", viewMenu},
    {"재생(&P)", playMenu},
    {"설정(&S)", settingsMenu},
    {"도움말(&H)", helpMenu},
}};

constexpr std::array checkableActions{Id::TransportLoop,
                                      Id::TransportCountIn,
                                      Id::TransportMetronome,
                                      Id::ViewDockNavigator,
                                      Id::ViewDockInspector,
                                      Id::ViewDockBottom,
                                      Id::ViewDockStats,
                                      Id::ViewDockVideo,
                                      Id::ViewDockStemMixer,
                                      Id::WorkspaceRoutine,
                                      Id::WorkspaceCopy};

// The routine tray: the loop count button is inserted after Stop (buildPlaybackRow), where the loop toggle was.
constexpr std::array toolbarTransport{Id::TransportPlayFromStart,
                                      Id::TransportPlayPause,
                                      Id::TransportStop,
                                      Id::TransportCountIn,
                                      Id::TransportMetronome,
                                      Id::TransportRecord};

constexpr std::array<std::pair<Id, const char *>, 11> toolbarIcons{{
    {Id::TransportPlayFromStart, "skip-back"},
    {Id::TransportStop, "square"},
    {Id::TransportPlayPause, "play"},
    {Id::TransportLoop, "repeat"},
    {Id::TransportCountIn, "list-ordered"},
    {Id::TransportMetronome, "metronome"},
    {Id::TransportRecord, "mic"},
    {Id::AppCommandPalette, "command"},
    {Id::ViewStatsFull, "chart-column"},
    {Id::InstrumentKeyboardStrip, "piano"},
    {Id::RoutineTimerToggle, "timer"},
}};

/// Actions that have no behaviour yet: disabled with the reason in the tooltip (states.md section 6).
constexpr std::array notYetImplemented{
    Id::TransportRecord, // stage 6 (PLAN section 6)
    Id::FingeringPin, // needs a per-note selection in the grey layer (fingering.md section 3)
    // editor keys the model has no field for (repeats, articulations, accidentals of a TAB-first score) or
    // that mean nothing on one TAB staff (staff switch, step by beat length, voice moves, multi-voice view)
    Id::EditorStaffPrev,
    Id::EditorStaffNext,
    Id::EditorStepBack,
    Id::EditorStepForward,
    Id::EditorTripletFeel,
    Id::EditorMultivoice,
    Id::EditorAccidentalFlat,
    Id::EditorAccidentalNatural,
    Id::EditorAccidentalSharp,
    Id::EditorAccidentalDoubleFlat,
    Id::EditorAccidentalDoubleSharp,
    Id::EditorAccidentalToggle,
    Id::EditorRepeatOpen,
    Id::EditorRepeatClose,
    Id::EditorRepeatOneBar,
    Id::EditorRepeatTwoBar,
    Id::EditorMultirest,
    Id::EditorScaleDiagram,
    Id::EditorArtBend,
    Id::EditorArtSlideLegato,
    Id::EditorArtHammerPull,
    Id::EditorArtLegato,
    Id::EditorArtVibrato,
    Id::EditorArtPalmMuteNote,
    Id::EditorArtPalmMuteBeat,
    Id::EditorArtLetRing,
    Id::EditorArtDeadNote,
    Id::EditorArtGhostNote,
    Id::EditorArtStaccato,
    Id::EditorArtAccent,
    Id::EditorArtHeavyAccent,
    Id::EditorArtHarmonicNatural,
    Id::EditorArtHarmonicArtificial,
    Id::EditorArtGraceBefore,
    Id::EditorArtGraceOn,
    Id::EditorArtTrill,
    Id::EditorArtTremoloPicking,
    Id::EditorArtTapping,
    Id::EditorArtTappingLeft,
    Id::EditorArtSlap,
    Id::EditorArtBrushUp,
    Id::EditorArtBrushDown,
    Id::EditorArtArpeggioUp,
    Id::EditorArtArpeggioDown,
    Id::EditorArtPickUp,
    Id::EditorArtPickDown,
    Id::EditorArtRasgueado,
    Id::EditorArtBarre,
    Id::EditorArtFadeIn,
    Id::EditorArtFadeOut,
    Id::EditorArtSwellIn,
    Id::EditorArtSwellOut,
    Id::EditorArtWhammy,
    Id::EditorArtBarVibrato,
    Id::EditorArtBarVibratoWide,
    Id::EditorArtWahOpen,
    Id::EditorArtWahClose,
};

constexpr std::array<std::pair<Id, const char *>, 10> toolbarShortLabels{{
    {Id::TransportPlayFromStart, "처음부터"},
    {Id::TransportStop, "정지"},
    {Id::TransportPlayPause, "재생"},
    {Id::TransportLoop, "루프"},
    {Id::TransportCountIn, "카운트인"},
    {Id::TransportMetronome, "메트로놈"},
    {Id::TransportRecord, "녹음"},
    {Id::AppCommandPalette, "팔레트"},
    {Id::ViewStatsFull, "통계"},
    {Id::WorkspaceRoutine, "루틴"},
}};

constexpr std::array<int, 12> circleOfFourths{0, 5, 10, 3, 8, 1, 6, 11, 4, 9, 2, 7};

QString fromView(std::string_view view)
{
    return QString::fromUtf8(view.data(), static_cast<qsizetype>(view.size()));
}

int wrapIndex(int index, int count)
{
    return ((index % count) + count) % count;
}

void addMenuEntry(QMenu *menu, const ActionRegistry &actions, Id id)
{
    if (id == separator) {
        menu->addSeparator();
        return;
    }
    const action::Info &info = action::info(id);
    if (info.rangeMax == 0) {
        menu->addAction(actions.action(id));
        return;
    }
    for (int n = info.rangeMin; n <= info.rangeMax; ++n) {
        menu->addAction(actions.action(id, n));
    }
}

} // namespace

void Shell::markCheckable()
{
    for (const Id id : checkableActions) {
        m_actions->action(id)->setCheckable(true);
    }
    const auto &modules = m_session->definition().modules;
    for (int n = 1; n <= routine::RoutineTimer::moduleCount; ++n) { // 스케일 · 쉘 + 드롭 2 · 트라이어드, not "모듈 1"
        m_actions->action(Id::RoutineModuleN, n)->setCheckable(true);
        if (static_cast<std::size_t>(n) <= modules.size()) {
            m_actions->action(Id::RoutineModuleN, n)
                ->setText(QString::fromStdString(modules[static_cast<std::size_t>(n) - 1].name));
        }
    }
    for (int n = project::stageMin; n <= project::stageMax; ++n) { // 재료 · 멜로디 ..., not "단계 1"
        m_actions->action(Id::CopyStageN, n)->setText(stageName(n));
    }
    auto *themes = new QActionGroup(this);
    for (const Id id : {Id::ViewThemeDark, Id::ViewThemeLight, Id::ViewThemeSystem}) {
        m_actions->action(id)->setCheckable(true);
        themes->addAction(m_actions->action(id));
    }
}

void Shell::buildMenus()
{
    markCheckable();
    for (const MenuSpec &spec : menus) {
        QMenu *menu = menuBar()->addMenu(tr(spec.title));
        fillMenu(menu, spec.items);
        if (spec.items.data() == modeMenu.data()) {
            m_modeMenu = menu;
        }
    }
}

void Shell::fillMenu(QMenu *menu, std::span<const Id> items)
{
    for (const Id id : items) {
        addMenuEntry(menu, *m_actions, id);
        if (id == Id::FileOpen) {
            m_recentMenu = menu->addMenu(tr("최근")); // entries come from the project session
        }
    }
}

void Shell::buildToolbar()
{
    auto *bar = addToolBar(fromView(panel::info(panel::Id::ToolbarMain).label));
    bar->setObjectName(fromView(panel::idOf(panel::Id::ToolbarMain)));
    bar->setMovable(false);
    bar->setIconSize(QSize(m_theme->spacing(theme::Spacing::Icon), m_theme->spacing(theme::Spacing::Icon)));
    bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    for (const auto &[id, icon] : toolbarIcons) {
        m_actions->action(id)->setIcon(m_icons->icon(QString::fromLatin1(icon)));
    }
    for (const auto &[id, text] : toolbarShortLabels) {
        m_actions->action(id)->setIconText(tr(text)); // toolbar shows the short form, menus keep the full label
    }
    // The workspace switch is the 모드 menu (user 2026-11-29); the routine's module choice is the 오늘 할 것 dock
    // and this bar is hidden there (N 칠판 2026-12-06), so it serves the copy workspace.
    m_toolbar = bar;
    const int edge = m_theme->spacing(theme::Spacing::ContentArea);
    const int unit = m_theme->spacing(theme::Spacing::Unit);
    bar->layout()->setContentsMargins(edge, unit, edge, unit); // the same gutter as the rows below
    // Transport, tempo, key and the timer left the toolbar 2026-11-28: they sit with what they act on
    // (the playback row under the timeline, the today row above the card).
    auto *spacer = new QWidget(bar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    bar->addWidget(spacer);
    bar->addAction(m_actions->action(Id::ViewStatsFull)); // 연습 기록 (user 2026-11-29)
    bar->addAction(m_actions->action(Id::AppCommandPalette));
}

/// The chalk tray under the score (user 2026-11-28 mockup G, then routine-chalk.html): transport, the timer
/// chip, loop · count-in · metronome · record, tempo, reset. Arp / Chord and the key left for the inspector.
QWidget *Shell::buildPlaybackRow()
{
    auto *row = new QWidget(this);
    auto *layout = new QHBoxLayout(row);
    const int edge = m_theme->spacing(theme::Spacing::ContentArea);
    const int control = m_theme->spacing(theme::Spacing::Control);
    layout->setContentsMargins(edge, control, edge, control); // its own gutter: the rule above it runs full width
    layout->setSpacing(control);
    const QSize iconSize(m_theme->spacing(theme::Spacing::Icon), m_theme->spacing(theme::Spacing::Icon));
    for (const Id id : toolbarTransport) {
        auto *button = new QToolButton(row);
        button->setDefaultAction(m_actions->action(id));
        // the transport is icons (⏮ ▶ ■ ●), the three toggles keep their words (routine-chalk.html's tray)
        const bool toggle = id == Id::TransportLoop || id == Id::TransportCountIn || id == Id::TransportMetronome;
        button->setToolButtonStyle(toggle ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
        button->setIconSize(iconSize);
        // auto-raise buttons draw no panel at rest; the accent one must, so it is the exception
        button->setAutoRaise(id != Id::TransportPlayPause);
        if (id == Id::TransportPlayPause) { // the one accent control (routine-chalk.html: a wide amber ▶)
            button->setProperty("accent", true); // CopyCoachStyle fills it with the accent colour
            const int target = m_theme->spacing(theme::Spacing::TargetMin);
            button->setFixedSize(target + (2 * control), target);
        }
        layout->addWidget(button);
        if (id == Id::TransportStop) {
            buildLoopButton(layout, row); // the loop count sits where the old loop toggle did
        }
    }
    layout->addSpacing(edge);
    buildTempo(layout, row);
    layout->addStretch();
    return row;
}

/// 루프 N× / ∞ — a word-and-number button whose menu holds the counts (0 shows ∞, "loop forever").
void Shell::buildLoopButton(QBoxLayout *into, QWidget *parent)
{
    m_loopButton = new QToolButton(parent);
    m_loopButton->setAutoRaise(true);
    m_loopButton->setPopupMode(QToolButton::InstantPopup);
    m_loopButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_loopButton->setAccessibleName(tr("루프 횟수"));
    auto *menu = new QMenu(m_loopButton);
    menu->addAction(tr("루프 ∞"))->setData(0);
    for (const int choice : {1, 2, 3, 4, 8}) {
        menu->addAction(tr("루프 %1×").arg(choice))->setData(choice);
    }
    connect(menu, &QMenu::triggered, this, [this](const QAction *item) {
        m_settings->setValue(setting::Key::TransportLoopCount, nlohmann::json(item->data().toInt()));
    });
    m_loopButton->setMenu(menu);
    into->addWidget(m_loopButton);
}

void Shell::showLoopCount(int count)
{
    m_loopButton->setText(count == 0 ? tr("루프 ∞") : tr("루프 %1×").arg(count));
}

/// The loop count is one value in settings; the button writes it, and both startup and later changes push it to
/// the engine and relabel the button.
void Shell::wireLoopCount()
{
    const auto apply = [this] {
        const int count = m_settings->intValue(setting::Key::TransportLoopCount);
        showLoopCount(count);
        m_audio->setLoopCount(count);
    };
    connect(m_settings, &Settings::valueChanged, this, [apply](setting::Key key) {
        if (key == setting::Key::TransportLoopCount) {
            apply();
        }
    });
    apply();
}

void Shell::buildTempo(QBoxLayout *into, QWidget *parent)
{
    m_tempo = new QSpinBox(parent);
    m_tempo->setRange(static_cast<int>(theory::tempoMinBpm), static_cast<int>(theory::tempoMaxBpm));
    m_tempo->setPrefix(QStringLiteral("♩ "));
    m_tempo->setFont(m_theme->font(theme::TypeStyle::Body, true));
    m_tempo->setAccessibleName(tr("템포 BPM"));
    m_tempo->setValue(static_cast<int>(m_session->state().tempoBpm));
    into->addWidget(m_tempo);
}

void Shell::buildStatusBar()
{
    m_deviceChip = new QToolButton(this);
    m_deviceChip->setText(m_audio->deviceDescription());
    m_deviceChip->setToolTip(tr("환경설정 › 오디오 장치"));
    m_deviceChip->setAccessibleName(tr("오디오 장치"));
    m_deviceChip->setFont(m_theme->font(theme::TypeStyle::Caption));
    m_deviceChip->setAutoRaise(true);
    connect(m_deviceChip, &QToolButton::clicked, this, [this] {
        showPreferences(static_cast<int>(PreferencesPage::AudioDevice));
    });
    statusBar()->addWidget(m_deviceChip);
    m_todayLabel = new QLabel(this);
    m_todayLabel->setFont(m_theme->font(theme::TypeStyle::Caption, true));
    m_todayLabel->setAccessibleName(tr("오늘 연습 시간"));
    statusBar()->addWidget(m_todayLabel);
    connect(m_statsModel, &StatsModel::changed, this, &Shell::updateTodayMinutes);
    updateTodayMinutes();
    if (m_jobs != nullptr) {
        m_jobsChip = new JobsChip(*m_theme, *m_jobs, this);
        statusBar()->addWidget(m_jobsChip);
        connect(m_jobs, &JobService::finished, this, &Shell::showJobResult);
    }
    m_contextLabel = new QLabel(this);
    m_contextLabel->setFont(m_theme->font(theme::TypeStyle::Caption, true));
    statusBar()->addPermanentWidget(m_contextLabel);
    m_autosaveLabel = new QLabel(this);
    m_autosaveLabel->setFont(m_theme->font(theme::TypeStyle::Caption, true));
    m_autosaveLabel->setAccessibleName(tr("자동 저장 시각"));
    statusBar()->addPermanentWidget(m_autosaveLabel);
    connect(m_audio, &AudioService::deviceChanged, m_deviceChip, &QToolButton::setText);
    for (const QString &message : m_audio->startupMessages()) {
        statusBar()->showMessage(message);
    }
}

/// "오늘 N분" (stats.md section 3): 0 rather than hidden when nothing is recorded, so the slot never jumps.
void Shell::updateTodayMinutes()
{
    m_todayLabel->setText(tr("오늘 %1분").arg(m_statsModel->todayMinutes()));
}

/// "스템 분리 완료 · 18 s" is a status, not a record (states.md section 2); a cancel says so in one word.
void Shell::showJobResult(const jobs::JobEvent &event)
{
    const QString name = JobService::kindLabel(event.kind);
    if (!event.error) {
        showStatus(tr("%1 완료 · %2 s").arg(name).arg(event.progress.elapsed.count() / 1000));
    } else if (event.error->code == ErrorCode::Cancelled) {
        showStatus(tr("%1 취소됨").arg(name));
    } else {
        showStatus(tr("%1: %2").arg(name, errorText(*event.error)));
    }
}

void Shell::markUnimplemented()
{
    for (const Id id : notYetImplemented) {
        QAction *action = m_actions->action(id);
        action->setEnabled(false);
        action->setToolTip(tr("아직 없습니다"));
    }
}

void Shell::wireActions()
{
    const auto countIn = [this] {
        return m_actions->action(Id::TransportCountIn)->isChecked();
    };
    connect(m_actions->action(Id::TransportPlayPause), &QAction::triggered, this, [this, countIn] {
        m_audio->togglePlay(countIn());
    });
    connect(m_actions->action(Id::TransportPlayFromStart), &QAction::triggered, this, &Shell::playFromStart);
    connect(m_actions->action(Id::TransportStop), &QAction::triggered, this, &Shell::goToStart);
    connect(m_actions->action(Id::TransportPanic), &QAction::triggered, m_audio, &AudioService::panic);
    wireTransportToggles();
    for (const Workspace &ws : m_workspaces) {
        connect(m_actions->action(ws.switchAction), &QAction::triggered, this, [this, id = ws.id] {
            switchTo(id);
        });
    }
    connect(m_audio, &AudioService::stateChanged, this, &Shell::showTransportState);
    connect(m_audio, &AudioService::slotChanged, m_session, &RoutineSession::setPlayingMeasure);
    connect(m_audio, &AudioService::positionChanged, this, &Shell::followPosition);
    connect(m_scoreView, &ScoreView::seekRequested, m_audio, &AudioService::seekToTick);
    connect(m_instrument, &InstrumentPanel::noteClicked, m_audio, &AudioService::clickNote);
    connect(m_instrument, &InstrumentPanel::pianoNoteClicked, m_audio, &AudioService::clickPianoNote);
    connect(m_routineScore, &RoutineScoreStrip::seekRequested, this, [this](std::int64_t tick) {
        m_audio->seekToTick(m_session->playTick(tick)); // the strip speaks in the page's ticks
    });
    wireRoutineActions();
    wireRoutineViewToggles();
    wireLicks();
    wireRoutineNavigation();
    wireViewActions();
    wireSettingActions();
    wireTimerActions();
    wireCopyActions();
}

/// Count-in and metronome persist as last set, like the view toggles (user 2026-12-08). Read each from settings at
/// startup before connecting the write-back so no spurious toggle fires, and push metronome to the engine (setChecked
/// alone skips the signal when the stored value equals the action's default unchecked state). The loop is a count, not
/// a toggle, wired separately in wireLoopCount.
void Shell::wireTransportToggles()
{
    using setting::Key;
    m_actions->action(Id::TransportCountIn)->setChecked(m_settings->boolValue(Key::TransportCountIn));
    m_actions->action(Id::TransportMetronome)->setChecked(m_settings->boolValue(Key::TransportMetronome));
    connect(m_actions->action(Id::TransportMetronome), &QAction::toggled, m_audio, &AudioService::setMetronomeEnabled);
    const auto persist = [this](Id id, Key key) {
        connect(m_actions->action(id), &QAction::toggled, this, [this, key](bool on) {
            m_settings->setValue(key, nlohmann::json(on));
        });
    };
    persist(Id::TransportCountIn, Key::TransportCountIn);
    persist(Id::TransportMetronome, Key::TransportMetronome);
    m_audio->setMetronomeEnabled(m_actions->action(Id::TransportMetronome)->isChecked());
    wireLoopCount();
}

void Shell::wireCopyActions()
{
    connect(m_actions->action(Id::FileImport), &QAction::triggered, this, &Shell::importFile);
    wireCopyTransport();
    wireEditorActions();
    wireProjectActions();
    wireCopyDock();
    wireCopyInspector();
    wirePredictActions();
    wireKeyPredictActions();
    wireNotePredictActions();
    wireChordPredictActions();
    wirePredictionCache();
    wireVideoActions();
    wireStemActions();
    wireMiscActions();
    wireClipboardActions();
    wirePrintActions();
    wireEditorExtras();
    if (m_stats != nullptr) {
        m_copyRecorder = new CopyRecorder(*m_stats, *m_project, *m_audio, this); // owned by this
    }
}

/// The file dialog is one of the three dialogs the app has (CLAUDE.md). Warnings are counted in the status
/// line and kept in the log; the score itself replaces whatever the view showed.
void Shell::importFile()
{
    const QString file = QFileDialog::getOpenFileName(
        this,
        tr("불러오기"),
        QString(),
        tr("음원·악보 (*.wav *.flac *.mp3 *.ogg *.musicxml *.xml *.gp);;음원 (*.wav *.flac *.mp3 *.ogg);;악보 "
           "(*.musicxml *.xml *.gp);;모든 파일 (*)"));
    if (file.isEmpty()) {
        return;
    }
    importPath(std::filesystem::path(file.toStdWString()));
}

/// A recording becomes a source version of the project and the player's clock master (audio-engine.md
/// section 15); without sync points the tick grid follows the score's tempo.
void Shell::importAudio(const std::filesystem::path &file)
{
    const Result<model::Id> id = m_project->importAudio(file);
    if (!id) {
        showStatus(errorText(id.error()));
        return;
    }
    if (m_active == workspace::Id::Copy) {
        pushCopyScore();
    } else {
        switchTo(workspace::Id::Copy);
    }
    showStatus(tr("음원 불러옴: %1").arg(QString::fromStdWString(file.filename().wstring())));
}

void Shell::importScore(const std::filesystem::path &file)
{
    model::IdGenerator ids;
    // a Guitar Pro 7 / 8 file by its extension (lick.md section 14, user 2026-12-11), everything else as MusicXML
    std::string extension = file.extension().string();
    std::ranges::transform(extension, extension.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    const bool guitarPro = extension == ".gp";
    Result<score::ScoreImport> imported = guitarPro ? score::importGp(file, ids) : score::importMusicXml(file, ids);
    if (!imported) {
        showStatus(errorText(imported.error()));
        return;
    }
    m_project->importScore(imported->score);
    m_scoreView->setScore(m_editor->score());
    if (m_active == workspace::Id::Copy) {
        pushCopyScore();
    } else {
        switchTo(workspace::Id::Copy);
    }
    if (m_copyRecorder != nullptr) {
        m_copyRecorder->recordScoreImport(guitarPro ? "gp" : "musicxml");
    }
    showStatus(tr("악보 불러옴 · 마디 %1 · 트랙 %2 · 경고 %3")
                   .arg(imported->score.measures.size())
                   .arg(imported->score.tracks.size())
                   .arg(imported->warnings.size()));
}

/// The stop button (user 2026-11-27): stop and put the playhead at the first bar.
void Shell::goToStart()
{
    m_audio->stop();
    m_audio->seekToTick(m_audio->loopStartTick()); // a block's start, else the first bar
    if (m_active == workspace::Id::Routine) {
        m_session->setSelectedSlot(0);
    }
}

/// Ctrl+Space: from the first bar, with the count-in if it is on.
void Shell::playFromStart()
{
    goToStart();
    m_audio->play(m_actions->action(Id::TransportCountIn)->isChecked());
}

void Shell::showTransportState(audio::EngineState state)
{
    const bool playing = state == audio::EngineState::Playing || state == audio::EngineState::CountIn;
    QAction *play = m_actions->action(Id::TransportPlayPause);
    play->setIcon(m_icons->icon(playing ? QStringLiteral("pause") : QStringLiteral("play")));
    play->setIconText(playing ? tr("일시정지") : tr("재생")); // the toolbar word follows the state (user 2026-11-27)
    m_contextLabel->setText(playing ? tr("재생 중 · %1 BPM").arg(m_tempo->value()) : QString());
}

/// Copy playback: with a recording, the file is the clock (copy mode, tick grid = score tempos + sync points);
/// without one, the synth plays the score at its first tempo. Without a score the engine keeps silence.
void Shell::pushCopyScore()
{
    if (!m_scoreView->hasScore()) {
        return;
    }
    const model::Score &score = m_scoreView->score();
    m_audio->stop();
    m_audio->setTimeSignature(score.initialTimeSig.count, score.initialTimeSig.unit);
    m_audio->setTempo(score.measures.empty() ? score.initialTempoBpm : score.tempoAt(0));
    m_audio->setScore(score);
    const auto sourcePath = m_project->activeSourcePath();
    const auto sourceId = m_project->activeSourceId();
    if (!sourcePath || !sourceId) {
        m_audio->setCopyMode(false);
        updateStemMixer();
        return;
    }
    const auto stems = cachedStems(*sourceId); // separated earlier: the stems play instead of the recording
    if (const Result<void> r = m_audio->loadSources(stems ? *stems : std::vector{*sourcePath}); !r) {
        showStatus(errorText(r.error()));
        m_audio->setCopyMode(false);
        updateStemMixer();
        return;
    }
    m_audio->setCopyTiming(score, project::syncPointsFor(m_project->project(), *sourceId));
    m_audio->setCopyMode(true);
    updateSpeedLabel();
    updateStemMixer();
}

void Shell::pushRoutineScore()
{
    const model::Score score = m_session->buildScore();
    m_audio->stop();
    m_audio->setCopyMode(false);
    m_audio->setTimeSignature(score.initialTimeSig.count, score.initialTimeSig.unit);
    m_audio->setTempo(m_session->state().tempoBpm);
    m_audio->setScore(m_session->playScore());
}

/// 재생 방식 Arp/Chord persists like the view toggles (user 2026-12-08). Restore the stored choice before the score
/// first builds (called ahead of the playbackStyleChanged -> rebuild connect so it does not build twice), then write
/// it back whenever it changes, from the inspector or the toolbar.
/// The scale drone follows its setting into the session (practice.scale-drone), which rebuilds the score with or
/// without the drone voice.
void Shell::wireScaleDrone()
{
    const auto apply = [this] {
        m_session->setScaleDrone(m_settings->boolValue(setting::Key::PracticeScaleDrone));
    };
    connect(m_settings, &Settings::valueChanged, this, [apply](setting::Key key) {
        if (key == setting::Key::PracticeScaleDrone) {
            apply();
        }
    });
    apply();
}

void Shell::wireRoutinePlaybackStyle()
{
    const bool arp = m_settings->stringValue(setting::Key::ViewPlaybackStyle) == QStringLiteral("arp");
    m_session->setPlaybackStyle(arp ? routine::PlaybackStyle::Arp : routine::PlaybackStyle::Chord);
    connect(m_session, &RoutineSession::playbackStyleChanged, this, [this](routine::PlaybackStyle style) {
        const char *value = style == routine::PlaybackStyle::Arp ? "arp" : "chord";
        m_settings->setValue(setting::Key::ViewPlaybackStyle, QString(QLatin1String(value)));
    });
    connect(m_actions->action(Id::RoutinePlaybackStyle), &QAction::triggered, this, [this] {
        const bool on = m_session->playbackStyle() == routine::PlaybackStyle::Arp;
        m_session->setPlaybackStyle(on ? routine::PlaybackStyle::Chord : routine::PlaybackStyle::Arp);
    });
}

void Shell::wireRoutineActions()
{
    const auto pushScore = [this] {
        if (m_active == workspace::Id::Copy) {
            return; // the routine's score goes in again when its workspace comes back
        }
        m_audio->setScore(m_session->playScore());
        if (m_audio->isPlaying()) {
            // the score changed under a running transport (a module switch): stop and rest at the new score's start
            // rather than keep playing it, and so the playhead sits at the start instead of past the old end, where
            // it vanished (user 2026-12-08: moving to another screen should stop)
            m_audio->stop();
            m_audio->seekToTick(0);
        }
    };
    connect(m_session, &RoutineSession::slotsChanged, this, pushScore);
    // rhythm: the picked patterns are what is played (rhythm.md section 19). The unpick action stays available
    // like the rest of its context (the registry re-enables a context's actions whenever the context changes);
    // with nothing picked it does nothing, and its button in the panel is only there while something is.
    // a new stretch to play: the engine takes it and stands at its start (it stood wherever the old one left it,
    // which may lie past the new one's end; user 2026-12-16 "안된다")
    const auto pushStretch = [this, pushScore] {
        pushScore();
        const auto block = m_session->playBlockSounding(); // a block: the engine loops that stretch of the score
        m_audio->setLoopRange(block ? block->first : 0, block ? block->second : 0);
        if (m_active == workspace::Id::Routine) {
            m_audio->seekToTick(m_audio->loopStartTick());
        }
    };
    connect(m_session, &RoutineSession::pickedPatternsChanged, this, pushStretch);
    connect(m_session, &RoutineSession::playBlockChanged, this, pushStretch);
    connect(m_routineScore->pickBar(), &PickBar::nothingPicked, this, [this] {
        showStatus(tr("고른 패턴이 없습니다. 줄 머리의 음자리표를 눌러 패턴을 고릅니다."));
    });
    connect(m_actions->action(action::Id::RoutineRhythmUnpick), &QAction::triggered, m_session, [this] {
        m_session->clearPickedPatterns();
    });
    connect(m_actions->action(action::Id::RoutineRhythmPickedView), &QAction::triggered, m_session, [this] {
        m_session->setShowingPicked(!m_session->showingPicked());
    });
    connect(m_session, &RoutineSession::pickRefused, this, [this] {
        showStatus(tr("박자가 다른 패턴은 함께 고를 수 없습니다."));
    });
    const auto pushRootDisplay = [this] {
        m_session->setRootDisplay(rootDisplayOf(m_settings->stringValue(setting::Key::ViewFretboardRoot)));
    };
    connect(m_settings, &Settings::valueChanged, this, [pushRootDisplay](setting::Key key) {
        if (key == setting::Key::ViewFretboardRoot) {
            pushRootDisplay();
        }
    });
    pushRootDisplay();
    wireScaleDrone();
    wireRoutinePlaybackStyle();
    connect(m_session, &RoutineSession::playbackStyleChanged, this, [pushScore](routine::PlaybackStyle) {
        pushScore();
    });
    // Play starts at the selected chord (user 2026-11-27): selecting while stopped moves the playhead there.
    connect(m_session, &RoutineSession::selectionChanged, this, [this](int slot) {
        if (m_active == workspace::Id::Routine && !m_audio->isPlaying()) {
            if (const std::optional<model::Tick> tick = m_session->playTickOfSlot(slot)) {
                m_audio->seekToTick(*tick); // patterns picked: the engine's bars are not the page's
            } else {
                m_audio->seekToSlot(m_session->measureOfSlot(slot));
            }
        }
    });
    wireTempoAndKey();
    pushScore();
    m_audio->setTempo(m_session->state().tempoBpm);
}

/// The engine's position onto the playhead of whichever score is on screen: the routine strip or the copy view.
void Shell::followPosition(std::int64_t ticks)
{
    if (m_audio->state() == audio::EngineState::CountIn) {
        return; // the clock runs before the start point: the line waits where play was pressed (user 2026-12-06)
    }
    const std::int64_t length = m_audio->lengthTicks();
    const bool routine = m_active == workspace::Id::Routine;
    // the routine line also stands where play stopped, since play resumes there (user 2026-12-06: it jumped
    // back to the slot's start on pause); the copy view keeps its cursor while stopped
    const std::int64_t shown = routine ? m_session->shownTick(ticks) : ticks; // picked patterns: the page's tick
    m_routineScore->setPlayheadTick(routine && length > 0 ? std::optional<std::int64_t>(shown) : std::nullopt);
    // the scale lights the note the playhead points at, stopped or playing (user 2026-12-08), so the dashed form
    // shows from the first launch too
    m_session->setPlayingTick(routine && length > 0 ? std::optional<std::int64_t>(shown) : std::nullopt);
    const bool copy = m_active == workspace::Id::Copy && m_scoreView->hasScore() && m_audio->isPlaying();
    m_scoreView->setPlayheadTick(copy && length > 0 ? std::optional<std::int64_t>(ticks) : std::nullopt);
}

/// The two view toggles flip their settings; the buttons (playback row, fretboard header) follow the settings.
void Shell::wireRoutineViewToggles()
{
    connect(m_actions->action(Id::RoutineScoreStaff), &QAction::triggered, this, [this] {
        // notation -> TAB -> both -> notation
        const QString staff = m_settings->stringValue(setting::Key::ViewRoutineStaff);
        QString next = QStringLiteral("tab");
        if (staff == QStringLiteral("tab")) {
            next = QStringLiteral("both");
        } else if (staff == QStringLiteral("both")) {
            next = QStringLiteral("notation");
        }
        m_settings->setValue(setting::Key::ViewRoutineStaff, next);
    });
    connect(m_actions->action(Id::RoutineBoardWhole), &QAction::triggered, this, [this] {
        const bool whole = m_settings->boolValue(setting::Key::ViewFretboardWhole);
        m_settings->setValue(setting::Key::ViewFretboardWhole, nlohmann::json(!whole));
    });
}

void Shell::wireTempoAndKey()
{
    wireTempo();
    wireKey();
}

void Shell::wireTempo()
{
    connect(m_session, &RoutineSession::tempoChanged, this, [this](double bpm) {
        m_audio->setTempo(bpm);
        const QSignalBlocker blocker(m_tempo);
        m_tempo->setValue(static_cast<int>(bpm));
    });
    connect(m_tempo, &QSpinBox::valueChanged, this, [this](int bpm) {
        m_session->setTempo(bpm);
    });
    const auto step = [this](double delta) {
        m_session->setTempo(m_session->state().tempoBpm + delta);
    };
    connect(m_actions->action(Id::RoutineTempoUp), &QAction::triggered, this, [step] {
        step(1.0);
    });
    connect(m_actions->action(Id::RoutineTempoDown), &QAction::triggered, this, [step] {
        step(-1.0);
    });
    connect(m_actions->action(Id::RoutineTempoUp5), &QAction::triggered, this, [step] {
        step(5.0);
    });
    connect(m_actions->action(Id::RoutineTempoDown5), &QAction::triggered, this, [step] {
        step(-5.0);
    });
}

/// 키 올림 / 내림 walk the circle of fourths like the inspector's grid (the key combo left the tray 2026-12-06).
void Shell::wireKey()
{
    const auto keyStep = [this](int delta) {
        const auto at = std::ranges::find(circleOfFourths, m_session->state().currentKey);
        const int index = at == circleOfFourths.end() ? 0 : static_cast<int>(at - circleOfFourths.begin());
        const int count = static_cast<int>(circleOfFourths.size());
        m_session->setCurrentKey(circleOfFourths[static_cast<std::size_t>(wrapIndex(index + delta, count))]);
    };
    connect(m_actions->action(Id::RoutineKeyUp), &QAction::triggered, this, [keyStep] {
        keyStep(1);
    });
    connect(m_actions->action(Id::RoutineKeyDown), &QAction::triggered, this, [keyStep] {
        keyStep(-1);
    });
}

void Shell::wireRoutineNavigation()
{
    const auto select = [this](int delta) {
        const int count = static_cast<int>(m_session->slotList().size());
        if (count > 0) {
            m_session->setSelectedSlot(wrapIndex(m_session->selectedSlot() + delta, count));
        }
    };
    connect(m_actions->action(Id::RoutineChordPrev), &QAction::triggered, this, [select] {
        select(-1);
    });
    connect(m_actions->action(Id::RoutineChordNext), &QAction::triggered, this, [select] {
        select(1);
    });
    for (int n = 1; n <= RoutineSession::maxSlots; ++n) {
        connect(m_actions->action(Id::RoutineChordSelectN, n), &QAction::triggered, this, [this, n] {
            m_session->setSelectedSlot(n - 1);
        });
    }
    for (int n = 1; n <= routine::RoutineTimer::moduleCount; ++n) {
        connect(m_actions->action(Id::RoutineModuleN, n), &QAction::triggered, this, [this, n] {
            m_session->setModule(std::string(routine::moduleIds.at(static_cast<std::size_t>(n) - 1)));
        });
    }
}

void Shell::wireViewActions()
{
    // Panel maximize left 2026-11-29 (user: a bigger board reads worse); Esc only leaves full screen now.
    connect(m_actions->action(Id::ViewRestore), &QAction::triggered, this, [this] {
        m_actions->action(Id::ViewFullscreen)->setChecked(false);
    });
    connect(m_actions->action(Id::ViewStatsFull), &QAction::triggered, this, &Shell::showStatsFull);
    connect(m_actions->action(Id::ViewDockInstrument), &QAction::triggered, this, [this] {
        m_panes->setInstrumentShown(!m_panes->instrumentShown());
    });
    connect(m_actions->action(Id::ViewResetLayout), &QAction::triggered, this, &Shell::resetLayout);
    connect(m_actions->action(Id::AppCommandPalette), &QAction::triggered, this, [this] {
        m_palette->open();
    });
    connect(m_actions->action(Id::AppPreferences), &QAction::triggered, this, [this] {
        showPreferences(static_cast<int>(PreferencesPage::Appearance));
    });
    connect(m_actions->action(Id::AppKeymapEditor), &QAction::triggered, this, [this] {
        showPreferences(static_cast<int>(PreferencesPage::Shortcuts));
    });
    wireDockActions();
}

void Shell::wireDockActions()
{
    const auto toggleDock = [this](Id actionId, panel::Id panelId) {
        connect(m_actions->action(actionId), &QAction::triggered, this, [this, panelId](bool on) {
            setDockVisible(panelId, on);
        });
    };
    toggleDock(Id::ViewDockNavigator, panel::Id::DockNavigator);
    toggleDock(Id::ViewDockInspector, panel::Id::DockInspector);
    connect(m_actions->action(Id::ViewDockBottom), &QAction::triggered, this, [this](bool on) {
        setDockVisible(bottomPanel(), on);
    });
    toggleDock(Id::ViewDockStats, panel::Id::DockStats);
    toggleDock(Id::ViewDockVideo, panel::Id::DockVideo);
    connect(m_actions->action(Id::ViewDockStemMixer), &QAction::triggered, this, [this](bool on) {
        if (on) {
            revealStemMixer(); // sized to its rows, not the sliver a restored layout may hold
        } else {
            setDockVisible(panel::Id::DockStemMixer, false);
        }
    });
}

void Shell::wireTimerActions()
{
    connect(m_actions->action(Id::RoutineTimerToggle), &QAction::triggered, m_timer, &RoutineTimerController::toggle);
    connect(m_actions->action(Id::RoutineTimerReset), &QAction::triggered, m_timer, &RoutineTimerController::reset);
    connect(m_timer, &RoutineTimerController::segmentFinished, this, [this](int module) {
        showStatus(tr("%1 · %2분 완료").arg(m_timer->moduleLabel(module)).arg(m_timer->lengthSeconds(module) / 60));
        if (!isActiveWindow()) {
            QApplication::alert(this); // states.md section 7: once, no sound; the notification-center toast is TODO
        }
    });
}

void Shell::wireSettingActions()
{
    const auto toggleBool = [this](Id actionId, setting::Key key) {
        connect(m_actions->action(actionId), &QAction::triggered, this, [this, key] {
            m_settings->setValue(key, nlohmann::json(!m_settings->boolValue(key)));
        });
    };
    toggleBool(Id::InstrumentKeyboardStrip, setting::Key::ViewKeyboardStrip);
    toggleBool(Id::InstrumentScoreStrip, setting::Key::ViewScoreStrip);
    const auto toggleSetting = [this](Id actionId, setting::Key key, const char *a, const char *b) {
        connect(m_actions->action(actionId), &QAction::triggered, this, [this, key, a, b] {
            const bool isA = m_settings->stringValue(key) == QLatin1String(a);
            m_settings->setValue(key, QString(QLatin1String(isA ? b : a)));
        });
    };
    toggleSetting(Id::FretboardLabel, setting::Key::ViewFretboardLabel, "degree", "name");
    toggleSetting(Id::FretboardColor, setting::Key::ViewFretboardColor, "chord", "degree");
    const auto themeAction = [this](Id actionId, const char *value) {
        connect(m_actions->action(actionId), &QAction::triggered, this, [this, value] {
            m_settings->setValue(setting::Key::AppearanceTheme, QString(QLatin1String(value)));
        });
    };
    themeAction(Id::ViewThemeDark, "dark");
    themeAction(Id::ViewThemeLight, "light");
    themeAction(Id::ViewThemeSystem, "system");
    const QString theme = m_settings->stringValue(setting::Key::AppearanceTheme);
    Id checked = Id::ViewThemeSystem;
    if (theme == QStringLiteral("light")) {
        checked = Id::ViewThemeLight;
    } else if (theme == QStringLiteral("dark")) {
        checked = Id::ViewThemeDark;
    }
    m_actions->action(checked)->setChecked(true);
}

} // namespace cc::ui
