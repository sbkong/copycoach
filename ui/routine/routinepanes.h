// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "generated/panelids.h"

#include <QList>
#include <QMainWindow>
#include <QSize>

#include <map>
#include <string>

class QDockWidget;

// The routine centre between the module head and the playback tray (user 2026-12-11): three panes, the score,
// the fretboard and the keyboard, each moved by the grip on its left edge and sized by the rules between them.
// A main window of its own so that Qt's docking does the moving: above, below or beside one another, never
// tabbed, never floating. A one-line score keeps the height of its engraving while the panes stand in a column (a
// lick's score is as tall as the user makes it). Every module keeps its own arrangement (Settings::paneState,
// layout.json); a module without one gets the default: the board over the keys over the score line, and for the lick
// module the score on top with the rest of the height, since a phrase is read from the page.
namespace cc::ui
{

class FretboardView;
class KeyboardStrip;
class RoutineScoreStrip;
class RoutineSession;
class Settings;
class Theme;

class RoutinePanes final : public QMainWindow
{
    Q_OBJECT
public:
    /// Written into each saved arrangement; raise it when the default arrangement changes.
    static constexpr int layoutVersion = 2; // 2: the rhythm module's score first (2026-12-16)

    struct Content {
        RoutineScoreStrip *score = nullptr;
        FretboardView *fretboard = nullptr;
        KeyboardStrip *keyboard = nullptr;
    };

    RoutinePanes(const Theme &theme,
                 Settings &settings,
                 RoutineSession &session,
                 Content content,
                 QWidget *parent = nullptr);

    [[nodiscard]] QDockWidget *pane(panel::Id id) const;
    /// The arrangement on screen into the settings, under the module on screen (the shell calls it on the way out).
    void saveLayout();
    /// Every module back to its default arrangement (view.reset-layout).
    void resetLayouts();
    /// The board and the keys shown or put away together (view.dock.instrument); the score stays.
    void setInstrumentShown(bool shown);
    [[nodiscard]] bool instrumentShown() const;

    bool eventFilter(QObject *watched, QEvent *event) override;

protected:
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    bool event(QEvent *event) override;

private:
    QDockWidget *addPane(panel::Id id, QWidget *content, int verticalMargin);
    void showModule(const std::string &moduleId);
    void placeDefault();
    void sizeDefault();
    void applyVisibility();
    void keepSidePanes();
    void setHeights(const QList<QDockWidget *> &docks, const QList<int> &heights);
    [[nodiscard]] QDockWidget *mainPane() const;
    [[nodiscard]] bool inColumn() const;
    [[nodiscard]] int ruleHeight() const;
    void fitScorePane();
    void fitScorePaneSoon();

    const Theme *m_theme;
    Settings *m_settings;
    RoutineSession *m_session;
    Content m_content;
    std::map<panel::Id, QDockWidget *> m_panes;
    std::string m_module; // whose arrangement is on screen
    std::map<QDockWidget *, int> m_keptHeights; // each pane's height as the user or the arrangement left it
    QSize m_lastSize; // this window's size at the last resize event
    // the last try to give the one-line score its engraving's height: what was wanted and what the strip had, so
    // a height the layout will not give is asked for once, not for ever
    int m_fitWanted = -1;
    int m_fitHad = -1;
    bool m_fitQueued = false;
    bool m_instrumentShown = true;
    bool m_sizePending = false; // the default sizes wait for the first real size
};

} // namespace cc::ui
