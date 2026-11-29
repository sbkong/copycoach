// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// Shell: menu bar, toolbar, status bar and the action wiring (ia.md section 1 menu contents).
#include "ui/shell/shell.h"

#include "core/project/project.h"
#include "core/score/musicxmlimport.h"
#include "core/theory/pitch.h"
#include "ui/audio/audioservice.h"
#include "ui/copy/copyrecorder.h"
#include "ui/copy/projectsession.h"
#include "ui/jobs/jobservice.h"
#include "ui/prefs/preferencesdialog.h"
#include "ui/routine/instrumentpanel.h"
#include "ui/routine/modulebar.h"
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
#include "ui/theme/theme.h"

#include <QActionGroup>
#include <QApplication>
#include <QComboBox>
#include <QDockWidget>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QSpinBox>
#include <QStatusBar>
#include <QToolBar>
#include <QToolButton>

#include <array>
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
constexpr std::array routineMenu{Id::RoutineModuleN,
                                 separator,
                                 Id::RoutineTodayReassign,
                                 separator,
                                 Id::RoutineTimerToggle,
                                 Id::RoutineTimerReset};
constexpr std::array copyMenu{Id::CopyStageN,
                              separator,
                              Id::CopyStemSeparate,
                              Id::CopySectionAdd,
                              Id::CopySectionRemove,
                              Id::CopySyncPointAdd,
                              Id::CopyPredictBeats,
                              Id::CopyPredictToggle,
                              Id::CopyPredictAccept,
                              Id::CopyPredictKey,
                              Id::CopyPredictNotes,
                              Id::CopyPredictChords};
constexpr std::array settingsMenu{Id::AppPreferences, Id::AppKeymapEditor, separator, Id::ViewResetLayout};
constexpr std::array helpMenu{Id::HelpManual, Id::HelpShortcuts, separator, Id::HelpAbout};

struct MenuSpec {
    const char *title = nullptr;
    std::span<const Id> items;
};

constexpr std::array<MenuSpec, 9> menus{{
    {"파일(&F)", fileMenu},
    {"모드(&M)", modeMenu},
    {"편집(&E)", editMenu},
    {"보기(&V)", viewMenu},
    {"재생(&P)", playMenu},
    {"루틴(&R)", routineMenu},
    {"카피(&C)", copyMenu},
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

constexpr std::array toolbarTransport{Id::TransportPlayFromStart,
                                      Id::TransportPlayPause,
                                      Id::TransportStop,
                                      Id::TransportLoop,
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
    {Id::ViewStatsFull, "연습 기록"},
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
    for (int n = 1; n <= 4; ++n) {
        m_actions->action(Id::RoutineModuleN, n)->setCheckable(true);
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
    // The module segment takes the left end (user 2026-11-29, 흐름 2); the workspace switch is the 모드 menu.
    m_moduleBar = new ModuleBar(*m_theme, *m_session, *m_timer, bar);
    m_moduleBarAction = bar->addWidget(m_moduleBar);
    // Transport, tempo, key and the timer left the toolbar 2026-11-28: they sit with what they act on
    // (the playback row under the timeline, the today row above the card).
    auto *spacer = new QWidget(bar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    bar->addWidget(spacer);
    bar->addAction(m_actions->action(Id::ViewStatsFull)); // 연습 기록 (user 2026-11-29)
    bar->addAction(m_actions->action(Id::AppCommandPalette));
}

/// Under the timeline (user 2026-11-28, mockup G): everything about playing the loop in one row, next to
/// the chords it plays.
QWidget *Shell::buildPlaybackRow()
{
    auto *row = new QWidget(this);
    auto *layout = new QHBoxLayout(row);
    const int edge = m_theme->spacing(theme::Spacing::ContentArea);
    const int unit = m_theme->spacing(theme::Spacing::Unit);
    layout->setContentsMargins(edge, unit, edge, unit);
    layout->setSpacing(unit);
    const QSize iconSize(m_theme->spacing(theme::Spacing::Icon), m_theme->spacing(theme::Spacing::Icon));
    for (const Id id : toolbarTransport) {
        auto *button = new QToolButton(row);
        button->setDefaultAction(m_actions->action(id));
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setIconSize(iconSize);
        button->setAutoRaise(true);
        layout->addWidget(button);
    }
    layout->addSpacing(edge);
    buildTempoAndKey(layout, row);
    layout->addSpacing(edge);
    buildPlaybackStyle(layout, row);
    layout->addStretch();
    return row;
}

/// Above the score strip (user 2026-11-29): the "악보" caption and the 음표/타브 switch at the right, where the
/// board has its own switches.
QWidget *Shell::buildScoreHead()
{
    auto *row = new QWidget(this);
    auto *layout = new QHBoxLayout(row);
    const int edge = m_theme->spacing(theme::Spacing::ContentArea);
    const int unit = m_theme->spacing(theme::Spacing::Unit);
    layout->setContentsMargins(edge, unit, edge, unit);
    layout->setSpacing(unit);
    auto *caption = new QLabel(tr("악보"), row);
    caption->setFont(m_theme->font(theme::TypeStyle::Caption));
    QPalette palette = caption->palette();
    palette.setColor(QPalette::WindowText, m_theme->color(theme::Token::ContentColorSecondary));
    caption->setPalette(palette);
    layout->addWidget(caption);
    layout->addStretch();
    buildStaffToggle(layout, row);
    return row;
}

/// 음표 / 타브: the routine strip's staff (view.routine-staff), one exclusive pair like Arp / Chord.
void Shell::buildStaffToggle(QBoxLayout *into, QWidget *parent)
{
    auto *host = new QWidget(parent);
    auto *layout = new QHBoxLayout(host);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(m_theme->spacing(theme::Spacing::Unit));
    m_staffNotation = new QToolButton(host);
    m_staffTab = new QToolButton(host);
    for (auto *button : {m_staffNotation, m_staffTab}) {
        button->setCheckable(true);
        button->setAutoExclusive(true);
        layout->addWidget(button);
    }
    m_staffNotation->setText(tr("음표"));
    m_staffTab->setText(tr("타브"));
    m_staffNotation->setAccessibleName(tr("악보 음표"));
    m_staffTab->setAccessibleName(tr("악보 타브"));
    connect(m_staffNotation, &QToolButton::clicked, this, [this] {
        m_settings->setValue(setting::Key::ViewRoutineStaff, QStringLiteral("notation"));
    });
    connect(m_staffTab, &QToolButton::clicked, this, [this] {
        m_settings->setValue(setting::Key::ViewRoutineStaff, QStringLiteral("tab"));
    });
    connect(m_settings, &Settings::valueChanged, this, [this](setting::Key key) {
        if (key == setting::Key::ViewRoutineStaff) {
            syncStaffToggle();
        }
    });
    syncStaffToggle();
    into->addWidget(host);
}

void Shell::syncStaffToggle()
{
    const bool tab = m_settings->stringValue(setting::Key::ViewRoutineStaff) == QStringLiteral("tab");
    m_staffNotation->setChecked(!tab);
    m_staffTab->setChecked(tab);
}

/// Arp / Chord: one parent widget = one exclusive pair (was in front of the timeline dock until 2026-11-28).
void Shell::buildPlaybackStyle(QBoxLayout *into, QWidget *parent)
{
    auto *host = new QWidget(parent);
    auto *layout = new QHBoxLayout(host);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(m_theme->spacing(theme::Spacing::Unit));
    m_arp = new QToolButton(host);
    m_chord = new QToolButton(host);
    for (auto *button : {m_arp, m_chord}) {
        button->setCheckable(true);
        button->setAutoExclusive(true);
        layout->addWidget(button);
    }
    m_arp->setText(tr("Arp"));
    m_chord->setText(tr("Chord"));
    m_arp->setAccessibleName(tr("재생 방식 Arp"));
    m_chord->setAccessibleName(tr("재생 방식 Chord"));
    connect(m_arp, &QToolButton::clicked, this, [this] {
        m_session->setPlaybackStyle(routine::PlaybackStyle::Arp);
    });
    connect(m_chord, &QToolButton::clicked, this, [this] {
        m_session->setPlaybackStyle(routine::PlaybackStyle::Chord);
    });
    connect(m_session, &RoutineSession::playbackStyleChanged, this, [this](routine::PlaybackStyle) {
        syncPlaybackStyle();
    });
    syncPlaybackStyle();
    into->addWidget(host);
}

void Shell::syncPlaybackStyle()
{
    m_arp->setChecked(m_session->playbackStyle() == routine::PlaybackStyle::Arp);
    m_chord->setChecked(m_session->playbackStyle() == routine::PlaybackStyle::Chord);
}

void Shell::buildTempoAndKey(QBoxLayout *into, QWidget *parent)
{
    m_tempo = new QSpinBox(parent);
    m_tempo->setRange(static_cast<int>(theory::tempoMinBpm), static_cast<int>(theory::tempoMaxBpm));
    m_tempo->setPrefix(QStringLiteral("♩ "));
    m_tempo->setFont(m_theme->font(theme::TypeStyle::Body, true));
    m_tempo->setAccessibleName(tr("템포 BPM"));
    m_tempo->setValue(static_cast<int>(m_session->state().tempoBpm));
    into->addWidget(m_tempo);
    m_key = new QComboBox(parent);
    for (const int key : circleOfFourths) {
        m_key->addItem(tr("키 %1").arg(fromView(theory::flatName(key))), key);
    }
    m_key->setAccessibleName(tr("현재 키"));
    into->addWidget(m_key);
}

void Shell::buildStatusBar()
{
    m_deviceChip = new QToolButton(this);
    m_deviceChip->setText(m_audio->deviceDescription());
    m_deviceChip->setToolTip(tr("클릭 → 환경설정 › 오디오 장치"));
    m_deviceChip->setAccessibleName(tr("오디오 장치 (환경설정 열기)"));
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
        action->setToolTip(tr("다음 조각에서 구현됩니다"));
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
    connect(m_actions->action(Id::TransportLoop), &QAction::toggled, m_audio, &AudioService::setLoopEnabled);
    connect(m_actions->action(Id::TransportMetronome), &QAction::toggled, m_audio, &AudioService::setMetronomeEnabled);
    connect(m_actions->action(Id::TransportPanic), &QAction::triggered, m_audio, &AudioService::panic);
    m_actions->action(Id::TransportLoop)->setChecked(true);
    m_actions->action(Id::TransportCountIn)->setChecked(m_settings->intValue(setting::Key::PracticeCountInBars) > 0);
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
    connect(m_routineScore, &RoutineScoreStrip::seekRequested, this, [this](int slot) {
        m_audio->seekToSlot(m_session->measureOfSlot(slot)); // the engine seeks by measure
    });
    wireRoutineActions();
    wireRoutineViewToggles();
    wireRoutineNavigation();
    wireViewActions();
    wireSettingActions();
    wireTimerActions();
    wireCopyActions();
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
        tr("음원·악보 (*.wav *.flac *.mp3 *.ogg *.musicxml *.xml);;음원 (*.wav *.flac *.mp3 *.ogg);;MusicXML "
           "(*.musicxml *.xml);;모든 파일 (*)"));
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
    Result<score::ScoreImport> imported = score::importMusicXml(file, ids);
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
        m_copyRecorder->recordScoreImport("musicxml");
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
    m_audio->seekToTick(0);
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
    m_audio->setScore(score);
}

void Shell::wireRoutineActions()
{
    const auto pushScore = [this] {
        if (m_active == workspace::Id::Copy) {
            return; // the routine's score goes in again when its workspace comes back
        }
        m_audio->setScore(m_session->buildScore());
    };
    connect(m_session, &RoutineSession::slotsChanged, this, pushScore);
    const auto pushRootDisplay = [this] {
        m_session->setRootDisplay(rootDisplayOf(m_settings->stringValue(setting::Key::ViewFretboardRoot)));
    };
    connect(m_settings, &Settings::valueChanged, this, [pushRootDisplay](setting::Key key) {
        if (key == setting::Key::ViewFretboardRoot) {
            pushRootDisplay();
        }
    });
    pushRootDisplay();
    connect(m_session, &RoutineSession::playbackStyleChanged, this, [pushScore](routine::PlaybackStyle) {
        pushScore();
    });
    // Play starts at the selected chord (user 2026-11-27): selecting while stopped moves the playhead there.
    connect(m_session, &RoutineSession::selectionChanged, this, [this](int slot) {
        if (m_active == workspace::Id::Routine && !m_audio->isPlaying()) {
            m_audio->seekToSlot(m_session->measureOfSlot(slot));
        }
    });
    connect(m_actions->action(Id::RoutinePlaybackStyle), &QAction::triggered, this, [this] {
        const bool arp = m_session->playbackStyle() == routine::PlaybackStyle::Arp;
        m_session->setPlaybackStyle(arp ? routine::PlaybackStyle::Chord : routine::PlaybackStyle::Arp);
    });
    wireTempoAndKey();
    pushScore();
    m_audio->setTempo(m_session->state().tempoBpm);
}

/// The engine's position onto the playhead of whichever score is on screen: the routine strip or the copy view.
void Shell::followPosition(std::int64_t ticks)
{
    const std::int64_t length = m_audio->lengthTicks();
    const bool show = length > 0 && m_audio->isPlaying();
    const bool routine = m_active == workspace::Id::Routine;
    m_routineScore->setPlayheadTick(routine && show ? std::optional<std::int64_t>(ticks) : std::nullopt);
    const bool copy = m_active == workspace::Id::Copy && m_scoreView->hasScore();
    m_scoreView->setPlayheadTick(copy && show ? std::optional<std::int64_t>(ticks) : std::nullopt);
}

/// The two view toggles flip their settings; the buttons (playback row, fretboard header) follow the settings.
void Shell::wireRoutineViewToggles()
{
    connect(m_actions->action(Id::RoutineScoreStaff), &QAction::triggered, this, [this] {
        const bool tab = m_settings->stringValue(setting::Key::ViewRoutineStaff) == QStringLiteral("tab");
        m_settings->setValue(setting::Key::ViewRoutineStaff, tab ? QStringLiteral("notation") : QStringLiteral("tab"));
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

void Shell::wireKey()
{
    connect(m_key, &QComboBox::currentIndexChanged, this, [this](int index) {
        m_session->setCurrentKey(m_key->itemData(index).toInt());
    });
    connect(m_session, &RoutineSession::slotsChanged, this, [this] {
        const QSignalBlocker blocker(m_key);
        m_key->setCurrentIndex(m_key->findData(m_session->state().currentKey));
    });
    m_key->setCurrentIndex(m_key->findData(m_session->state().currentKey));
    const auto keyStep = [this](int delta) {
        m_key->setCurrentIndex(wrapIndex(m_key->currentIndex() + delta, m_key->count()));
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
    for (int n = 1; n <= 4; ++n) {
        connect(m_actions->action(Id::RoutineModuleN, n), &QAction::triggered, this, [this, n] {
            m_session->setModule(QStringLiteral("0%1").arg(n).toStdString());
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
        m_instrument->setVisible(!m_instrument->isVisible());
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
    connect(m_actions->action(Id::InstrumentKeyboardStrip), &QAction::triggered, this, [this] {
        const bool on = m_settings->boolValue(setting::Key::ViewKeyboardStrip);
        m_settings->setValue(setting::Key::ViewKeyboardStrip, nlohmann::json(!on));
    });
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
