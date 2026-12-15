// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "generated/settingkeys.h"
#include "ui/routine/routinehelp.h"

#include <QWidget>

#include <map>
#include <string>
#include <vector>

class QLabel;
class QToolButton;
class QHBoxLayout;
class QVBoxLayout;

// Routine inspector dock (components.md section 2.4), the left column of the chalkboard (design review 10, user
// 2026-12-05 N 칠판), top to bottom in the order a practice goes: today's title and its two keys, the module's
// mode, its steps (root display, upper structure, drop 2, order ...), how the loop sounds (Arp / Chord), the
// practice keys (today's two strong, the rest faded), and what to show (board 현재/전체 진행, labels 도수/음이름/
// 사용자 with the per-note rows, colour, keyboard, score 음표/타브/숨기기).
namespace cc::ui
{

class RoutineSession;
class SegmentFrame;
class Settings;
class Theme;

class InspectorPanel final : public QWidget
{
    Q_OBJECT
public:
    InspectorPanel(const Theme &theme, Settings &settings, RoutineSession &session, QWidget *parent = nullptr);

    /// A module's own group (the lick list, the rhythm list), put first; shown only while that module is on screen.
    void addModulePanel(const std::string &moduleId, QWidget *panel);

signals:
    /// A "?" was clicked: the shell shows the topic in the help window (2026-12-07).
    void helpRequested(const QString &topic);

private:
    struct Segment {
        std::vector<QToolButton *> buttons;
        std::vector<std::string> values;
    };

    void refresh();
    void buildModeGroup();
    void buildStepGroup();
    void buildRootSegment(QVBoxLayout *into);
    void addOptionSegment(const std::string &name, const std::vector<std::string> &values);
    void addDrop2Segment();
    void setDrop2(bool on);
    void syncDrop2();
    void buildPlayGroup();
    void syncPlay();
    void buildKeyGrid();
    void buildViewGroup();
    void addLabelRows(QVBoxLayout *into);
    void addScoreRow(QVBoxLayout *into);
    void syncView();
    void syncScaleRows();
    void syncMode();
    void syncRoot();
    void syncOptions();
    void syncKeys();
    struct Choices {
        std::vector<std::string> values;
        std::vector<QString> labels;
        int columns = 0; // 0 = the usual four
    };
    Segment addSegment(QVBoxLayout *into, const QString &title, const std::string &helpTopic, const Choices &choices);
    [[nodiscard]] HelpOpener helpOpener(); // emits helpRequested

    const Theme *m_theme;
    Settings *m_settings;
    RoutineSession *m_session;
    QVBoxLayout *m_layout;
    QWidget *m_modeHost; // rebuilt with the module: its modes (hidden with fewer than two)
    QWidget *m_stepsHost; // rebuilt with the mode: root display + the mode's options + drop 2
    QWidget *m_playHost; // Arp / Chord
    QToolButton *m_modeHelp = nullptr; // the 모드 group's "?": its text follows the mode
    std::string m_builtModule; // what the groups were built for: until these change a sync is enough
    std::string m_builtMode;
    Segment m_modes;
    Segment m_root;
    std::map<std::string, Segment> m_options;
    Segment m_drop2; // module 02 only: root hidden + upper on, as one switch (empty elsewhere)
    QToolButton *m_arp = nullptr;
    QToolButton *m_chord = nullptr;
    std::vector<QToolButton *> m_keyButtons;
    QWidget *m_labelRows = nullptr; // 루트 · 3·5·7 · 어퍼, shown while the label setting is 사용자 지정
    QHBoxLayout *m_scoreColorRow = nullptr; // 코드 역할 표시 켬/끔: where the score has chord colours (2026-12-15)
    QHBoxLayout *m_lickBoardRow = nullptr; // 지판 지금 마디/전체: the lick module only (2026-12-12)
    QHBoxLayout *m_fretboardRow = nullptr; // 지판 현재 코드/전체 진행 and 색: hidden for the scale (user 2026-12-07)
    QHBoxLayout *m_colorRow = nullptr;
    QHBoxLayout *m_avoidRow = nullptr; // 어보이드/특성음: shown only for the scale (module 01)
    QHBoxLayout *m_droneRow = nullptr; // 반주(드론): shown only for the scale
    QToolButton *m_scoreNotation = nullptr; // 음표 / 타브 / 숨기기: view.routine-staff + view.score-strip
    struct ModulePanel {
        std::string moduleId;
        QWidget *panel = nullptr;
        QWidget *rule = nullptr; // the rule under it
    };
    std::vector<ModulePanel> m_modulePanels;
    QToolButton *m_scoreBoth = nullptr; // the notation staff over the TAB staff
    QToolButton *m_scoreTab = nullptr;
    QToolButton *m_scoreHidden = nullptr;
};

} // namespace cc::ui
