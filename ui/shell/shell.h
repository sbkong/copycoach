// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/audio/command.h"
#include "core/edit/commands.h"
#include "core/jobs/job.h"
#include "core/model/id.h"
#include "core/predict/basicpitch.h"
#include "core/predict/beatthis.h"
#include "core/predict/beatthismodel.h"
#include "core/predict/chordmini.h"
#include "core/predict/keycents.h"
#include "core/separation/stems.h"
#include "generated/actionids.h"
#include "generated/panelids.h"
#include "generated/settingkeys.h"
#include "generated/workspaceids.h"
#include "ui/shell/apppaths.h"

#include <QMainWindow>
#include <QUrl>

class QPrinter;

#include <filesystem>
#include <functional>
#include <span>

#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace cc::stats
{
class IStatsSink;
class IStatsReader;
} // namespace cc::stats

class QBoxLayout;
class QDialog;
class QMenu;
class QDockWidget;
class QLabel;
class QSpinBox;
class QStackedWidget;
class QToolBar;
class QToolButton;

// The application window (ia.md section 1): menu bar and toolbar built from the action registry, one dock per
// panel id whose content switches with the workspace, status bar, and the layout
// saved per workspace. The shell is a workspace list (naming.md section 4): no routine / copy branches.
namespace cc::ui
{

class ActionRegistry;
class AudioService;
class CommandPalette;
class CopyBottomDock;
class CopyRecorder;
class CopyInspector;
class CopyStatsModel;
class VideoPanel;
class StemMixerPanel;
class Keymap;
class Icons;
class InlineMessage;
class InstrumentPanel;
class ModuleHead;
class TodayPanel;
class RoutinePanes;
class LickLibrary;
class HelpOverlay;
class JobService;
class JobsChip;
class RoutineSession;
class ProjectSession;
class RoutineTimerController;
class ScoreEditor;
class ScoreView;
class Settings;
class StatsModel;
class Theme;
class RoutineScoreStrip;
/// Everything the shell talks to; owned by the composition root (app/main.cpp), outlives the window.
struct ShellContext {
    const AppPaths *paths = nullptr;
    Theme *theme = nullptr;
    Settings *settings = nullptr;
    ActionRegistry *actions = nullptr;
    AudioService *audio = nullptr;
    RoutineSession *session = nullptr;
    Keymap *keymap = nullptr;
    stats::IStatsSink *stats = nullptr; // optional: no recorder without it (tests)
    const stats::IStatsReader *statsReader = nullptr; // optional: the stats dock shows its empty state without it
    JobService *jobs = nullptr; // optional: no jobs chip without it
};

struct Workspace {
    workspace::Id id;
    action::Id switchAction;
    QWidget *central = nullptr;
    std::map<panel::Id, QWidget *> panels; // content shown in that panel while the workspace is active
};

class Shell final : public QMainWindow
{
    Q_OBJECT
public:
    explicit Shell(const ShellContext &context, QWidget *parent = nullptr);
    ~Shell() override;
    Q_DISABLE_COPY_MOVE(Shell)

    void switchTo(workspace::Id id);
    [[nodiscard]] workspace::Id activeWorkspace() const;
    void showStatus(const QString &message);
    /// Opens the preferences dialog (modal) on a page; the status bar device chip opens the audio page.
    void showPreferences(int page);
    /// The export actions without their file dialog (tests, scripts).
    void exportStatsTo(const std::filesystem::path &path);
    void exportScoreTo(const std::filesystem::path &path);
    void printScoreTo(QPrinter &printer); // the pages onto any printer, PDF included (tests)
    [[nodiscard]] RoutineTimerController *timer() const;

protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    // shellmenus.cpp
    void buildMenus();
    void buildToolbar();
    [[nodiscard]] QWidget *buildPlaybackRow(); // the chalk tray: transport · timer · tempo under the score
    void buildTempo(QBoxLayout *into, QWidget *parent);
    void buildLoopButton(QBoxLayout *into, QWidget *parent); // 루프 N× / ∞ — the routine loop count
    void wireLoopCount(); // the loop count follows its setting into the engine, both ways
    void showLoopCount(int count); // set the loop button's label from a count
    [[nodiscard]] QWidget *buildRoutineCentral(); // module head · instrument · score · playback, ruled
    void buildStatusBar();
    void wireActions();
    void wireTransportToggles(); // loop, count-in, metronome persist as last set
    void wireRoutinePlaybackStyle(); // Arp/Chord persists as last set
    void wireScaleDrone(); // practice.scale-drone into the session
    void wireRoutineActions();
    void wireRoutineNavigation();
    void wireLicks(); // routine.lick.import / remove (shelllicks.cpp)
    void registerLicks(const std::vector<std::filesystem::path> &files);
    [[nodiscard]] bool takesLickDrop(const std::filesystem::path &file) const; // the lick or rhythm module is up
    void registerPhrases(LickLibrary &library, const std::vector<std::filesystem::path> &files);
    void removeCurrentPhrase(LickLibrary &library);
    void choosePhraseFiles(LickLibrary &library);
    void wireRoutineViewToggles(); // 음표/타브 and 현재/전체 진행 (user 2026-11-29)
    void followPosition(std::int64_t ticks); // the engine's position onto the score on screen
    void wireTempoAndKey();
    void wireTempo();
    void wireKey();
    void wireDockActions();
    void wireViewActions();
    void wireSettingActions();
    void wireTimerActions();
    void updateTodayMinutes();
    /// view.stats-full: the full stats view (stats.md section 3) in a modeless window over the shell; Esc closes
    /// it, triggering again brings it to the front (user 2026-11-29: a popup, not the central widget).
    void showStatsFull();
    /// A "?" (inspector or routine dock): the topic in the one help overlay over the routine screen (2026-12-07).
    void showHelp(const QString &topic);
    void listenHelpExample();
    void showHelpExampleOnBoard();
    void showAdjustDialog();
    /// 기록 모두 지우기: asks (the loss dialog), then clears the store and refreshes the models.
    void clearRecords();
    void showJobResult(const jobs::JobEvent &event);
    void importFile(); // file.import: MusicXML or a recording, told apart by the extension
    void importScore(const std::filesystem::path &file);
    // shelldrop.cpp
    [[nodiscard]] static bool isImportable(const std::filesystem::path &path);
    void importPath(const std::filesystem::path &path);
    void importAudio(const std::filesystem::path &file);
    // shellvideo.cpp
    void wireVideoActions();
    void importVideo(const std::filesystem::path &file);
    void extractVideoAudio();
    void chooseVideoAudioTrack(int track);
    void updateVideoDock();
    // shellpredictcache.cpp (D-3): the grey layers of the active version survive a reopen
    void wirePredictionCache();
    void savePredictionCache(const model::Id &sourceId);
    void loadPredictionCache();
    // shellmisc.cpp: full screen, select all / go to, help, stats export, today's routine plan
    void wireMiscActions();
    void selectAllMeasures();
    void goToMeasure(int measure);
    void showAbout();
    void exportStats();
    void exportScore();
    void reassignToday();
    // shellprint.cpp
    void wirePrintActions();
    void printScore();
    // shelleditorextras.cpp: the rest of the GP8 editor keys the model carries, typed palette rows
    void wireEditorExtras();
    void deleteSelection();
    void transposeSelection(int semitones);
    void checkBars();
    [[nodiscard]] std::size_t paletteTargetMeasure() const;
    void applyPaletteRequest(const QString &kind, const QString &payload);
    bool applyPaletteEdit(const QString &kind, const QString &payload, std::size_t measure);
    // shellclipboard.cpp: whole measures in memory
    void wireClipboardActions();
    [[nodiscard]] std::optional<edit::MeasureSpan> clipboardSpan() const; // the selection or the cursor's measure
    void copyMeasures(bool cut);
    void pasteMeasures();
    // shellstems.cpp
    void wireStemActions();
    [[nodiscard]] std::optional<separation::StemModel> stemModel() const;
    [[nodiscard]] std::optional<std::vector<std::filesystem::path>> cachedStems(const model::Id &sourceId) const;
    void runStemSeparation();
    void startStemSeparation(const separation::StemModel &model);
    void finishStemSeparation(separation::StemEngine engine, qint64 elapsedMs);
    void updateStemMixer();
    void stemJobDone(separation::StemEngine engine, qint64 elapsedMs, const std::optional<Error> &error);
    void revealStemMixer(); // visible, at the height of its rows
    void applyAcceleratorSetting(); // separation.accelerator -> predict::setDefaultAccelerator
    [[nodiscard]] static QString providerLabel(); // "WebGPU" / "CPU" of the last session, for status text
    void wireCopyTransport(); // copy.speed.*, source changes
    void wireCopyActions(); // import, transport, editor, project
    void updateSpeedLabel();
    void pushCopyScore(); // the loaded score, its tempo and meter into the engine (synth playback)
    void pushRoutineScore();
    // shellproject.cpp
    void wireProjectActions();
    [[nodiscard]] bool confirmLoss(); // the loss dialog; false = the user cancelled
    [[nodiscard]] std::filesystem::path defaultProjectDir() const;
    void newProject();
    void openProject();
    void openProjectFolder(const std::filesystem::path &folder);
    void openRecent(const std::filesystem::path &folder);
    void markCheckable();
    void fillMenu(QMenu *menu, std::span<const action::Id> items);
    bool saveProject();
    bool saveProjectAs();
    void offerRecovery(const QString &savedAt);
    void updateProjectTitle();
    void updateAutosaveChip();
    void rebuildRecentMenu();
    // shellcopyinspector.cpp
    void wireCopyInspector();
    void showRange(const model::Id &id);
    void addRangeFromSelection();
    void removeChosenRange();
    void loopSelection(std::optional<model::Id> rangeId = std::nullopt); // what the recorder names
    void setStage(int stage); // copy.stage.{n} and the inspector buttons
    // shellpredict.cpp
    void wirePredictActions();
    // shellnotepredict.cpp
    void wireNotePredictActions();
    void runNotePrediction();
    void
    showNotePrediction(const std::vector<predict::NoteEvent> &notes, const model::Id &sourceId, bool fromCache = false);
    void acceptNotePrediction();
    void clearNotePrediction();
    [[nodiscard]] model::Prediction notePredictionItems() const; // ticks through the active version's map
    void hideAcceptedNotes(edit::MeasureSpan span);
    [[nodiscard]] theory::FingeringPattern fingeringPattern() const; // the override, else the setting
    void cycleFingeringPattern(int step); // fingering.candidate.next/prev: re-arranges the shown layer
    void acceptShownPrediction(); // copy.predict.accept: whichever layer was shown last
    // shellkeypredict.cpp
    void wireKeyPredictActions();
    void runKeyPrediction();
    void showKeyPrediction(const predict::KeyCentsPrediction &prediction);
    void acceptKeyPrediction();
    // shellchordpredict.cpp
    void wireChordPredictActions();
    void runChordPrediction();
    void startChordPrediction();
    [[nodiscard]] model::Prediction chordPredictionItems() const;
    void showChordPrediction(const std::vector<predict::ChordSegment> &segments,
                             const model::Id &sourceId,
                             bool fromCache = false);
    void acceptChordPrediction();
    void hideAcceptedChords(edit::MeasureSpan span);
    void clearChordPrediction();
    /// What an engine asks for on first use (states.md section 2): the inline offer, then the download job,
    /// then `then` (the prediction) once the files are in.
    struct ModelDownload {
        QString offer;
        QUrl baseUrl;
        std::filesystem::path dir;
        std::vector<predict::ModelFile> missing;
        std::function<void()> then;
    };
    void offerModelDownload(const ModelDownload &download);
    void startModelDownload(const ModelDownload &download);
    void runBeatPrediction();
    void startBeatPrediction();
    void
    showBeatPrediction(const predict::BeatPrediction &prediction, const model::Id &sourceId, bool fromCache = false);
    void acceptBeatPrediction();
    QString adoptBarTempo(std::span<const model::SyncPoint> points);
    void clearBeatPrediction();
    void updatePredictActions();
    [[nodiscard]] predict::BeatThisVariant beatModelVariant() const;
    // shellcopydock.cpp
    void wireCopyDock();
    void refreshTrackTiming();
    void refreshWaveform();
    void zoomCopyView(bool in); // view.zoom-in/out: score if focused, else the audio track
    void addSyncPointAt(double seconds);
    [[nodiscard]] panel::Id bottomPanel() const; // the timeline (routine) or the audio track (copy)
    // shelleditor.cpp
    void wireEditorActions();
    void wireEditorToView();
    void updateEditorLabel();
    void showTransportState(audio::EngineState state);
    void markUnimplemented();
    // shell.cpp
    void build();
    void buildWorkspaces();
    void buildCopyWorkspace(); // the score, the project session and the copy docks
    void buildDocks();
    [[nodiscard]] QStackedWidget *stackFor(panel::Id id);
    void setDockVisible(panel::Id id, bool visible);
    void addDock(panel::Id id, QStackedWidget *stack);
    /// The workspace's default arrangement (routine: 오늘 할 것 left with the stats tab under it, inspector
    /// right; copy: inspector right with the stats tab); used when no layout is saved for it and on reset.
    void placeDocks(workspace::Id id);
    /// Bump when the default dock arrangement changes: Qt refuses a saved state with another version, so a
    /// layout.json from before the change falls back to placeDocks instead of pinning the old edges
    /// (2 = N 칠판, 3 = 오늘 할 것 left / inspector right, user 2026-12-06).
    static constexpr int dockLayoutVersion = 3;
    void showWorkspaceDocks(const Workspace &ws); // the docks it owns, in its saved or default arrangement
    void applyTheme();
    void colourCaption();
    void applyAppearanceSettings(setting::Key key);
    void reloadThemeFromSettings();
    void goToStart();
    void playFromStart();
    void saveLayout();
    [[nodiscard]] bool restoreLayout(workspace::Id id); // false = nothing saved, or saved by an older arrangement
    void syncDockActions();
    void resetLayout();
    [[nodiscard]] const Workspace &workspace(workspace::Id id) const;

    const AppPaths *m_paths;
    Theme *m_theme;
    Settings *m_settings;
    ActionRegistry *m_actions;
    AudioService *m_audio;
    RoutineSession *m_session;
    Keymap *m_keymap;
    stats::IStatsSink *m_stats;
    const stats::IStatsReader *m_statsReader;
    std::unique_ptr<Icons> m_icons;
    std::vector<Workspace> m_workspaces;
    workspace::Id m_active = workspace::Id::Routine;
    std::map<panel::Id, QDockWidget *> m_docks;
    std::map<panel::Id, QStackedWidget *> m_dockStacks;
    QStackedWidget *m_central = nullptr;
    InstrumentPanel *m_instrument = nullptr; // builds the board's and the keys' scenes; the widgets sit in m_panes
    RoutinePanes *m_panes = nullptr; // score, fretboard and keyboard, movable, one arrangement per module
    LickLibrary *m_licks = nullptr; // the lick folder and the lick being practised (module 06)
    LickLibrary *m_rhythms = nullptr; // the rhythm folder and the pattern being practised (module 07)
    TodayPanel *m_today = nullptr; // dock.today, routine only (N 칠판 2026-12-06)
    QToolBar *m_toolbar = nullptr; // hidden in the routine workspace: the chalkboard has no toolbar
    QMenu *m_modeMenu = nullptr; // "모드: 루틴" = the workspace switch (user 2026-11-29: two clicks, title shows it)
    RoutineTimerController *m_timer = nullptr;
    StatsModel *m_statsModel = nullptr;
    QDialog *m_statsDialog = nullptr;
    HelpOverlay *m_helpOverlay = nullptr;
    QLabel *m_todayLabel = nullptr;
    CommandPalette *m_palette = nullptr;
    RoutineScoreStrip *m_routineScore = nullptr;
    QSpinBox *m_tempo = nullptr;
    QToolButton *m_loopButton = nullptr; // routine loop count (∞ / N×)
    QToolButton *m_deviceChip = nullptr;
    JobsChip *m_jobsChip = nullptr;
    ScoreView *m_scoreView = nullptr;
    ScoreEditor *m_editor = nullptr;
    ProjectSession *m_project = nullptr;
    CopyBottomDock *m_copyDock = nullptr;
    CopyInspector *m_copyInspector = nullptr;
    model::IdGenerator m_rangeIds;
    InlineMessage *m_copyMessage = nullptr;
    InlineMessage *m_shellMessage = nullptr; // above both workspaces: about, window-level notices
    std::vector<model::Measure> m_measureClipboard;
    CopyRecorder *m_copyRecorder = nullptr; // null without a stats sink
    VideoPanel *m_videoPanel = nullptr;
    StemMixerPanel *m_stemMixer = nullptr;
    bool m_separating = false;
    CopyStatsModel *m_copyStatsModel = nullptr;
    model::Id m_videoSource; // the version the panel has open
    std::optional<predict::BeatPrediction> m_beatPrediction;
    std::optional<predict::KeyCentsPrediction> m_keyPrediction;
    std::optional<std::vector<predict::NoteEvent>> m_noteEvents;
    model::Id m_notePredictionSource;
    std::optional<theory::FingeringPattern> m_fingeringOverride; // this project only, until the setting changes
    std::optional<std::vector<predict::ChordSegment>> m_chordSegments;
    model::Id m_chordPredictionSource;
    enum class ShownPrediction : std::uint8_t {
        None,
        Beats,
        Notes,
        Chords
    };
    ShownPrediction m_shownPrediction = ShownPrediction::None;
    model::Id m_beatPredictionSource; // the version it was computed from
    bool m_predicting = false;
    QLabel *m_autosaveLabel = nullptr;
    QMenu *m_recentMenu = nullptr;
    JobService *m_jobs = nullptr;
    QLabel *m_contextLabel = nullptr;
};

} // namespace cc::ui
