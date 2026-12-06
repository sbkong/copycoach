// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "generated/settingkeys.h"

#include <QWidget>

#include <map>
#include <string>
#include <vector>

class QLabel;
class QToolButton;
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

    /// "목요일 루틴" / "일요일 · 복습".
    [[nodiscard]] QString titleText() const;

signals:
    /// The "오늘 루틴대로" button: keys and mode back to today's plan (the shell runs the action).
    void reassignRequested();

private:
    struct Segment {
        std::vector<QToolButton *> buttons;
        std::vector<std::string> values;
    };

    void refresh();
    void buildHeadGroup();
    void syncHead();
    [[nodiscard]] bool followsPlan() const;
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
    void syncMode();
    void syncRoot();
    void syncOptions();
    void syncKeys();
    struct Choices {
        std::vector<std::string> values;
        std::vector<QString> labels;
    };
    Segment addSegment(QVBoxLayout *into, const QString &title, const QString &help, const Choices &choices);

    const Theme *m_theme;
    Settings *m_settings;
    RoutineSession *m_session;
    QVBoxLayout *m_layout;
    QWidget *m_headHost; // today: title, the two keys, the plan-back button
    QWidget *m_modeHost; // rebuilt with the module: its modes (hidden with fewer than two)
    QWidget *m_stepsHost; // rebuilt with the mode: root display + the mode's options + drop 2
    QWidget *m_playHost; // Arp / Chord
    QLabel *m_title = nullptr;
    std::vector<QLabel *> m_todayKeys; // the plan's two keys in Title Large; the current one underlined
    QLabel *m_keyCaption = nullptr; // "오늘 키 · 지금 G♭"
    QToolButton *m_reassign = nullptr;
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
    QWidget *m_labelRows = nullptr; // 루트 · 3·5·7 · 어퍼, shown while the label setting is 사용자
    QToolButton *m_scoreNotation = nullptr; // 음표 / 타브 / 숨기기: view.routine-staff + view.score-strip
    QToolButton *m_scoreTab = nullptr;
    QToolButton *m_scoreHidden = nullptr;
};

} // namespace cc::ui
