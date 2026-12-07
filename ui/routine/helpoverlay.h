// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "ui/routine/routinehelp.h"
#include "ui/routine/slotbuilder.h"

#include <QFrame>

#include <filesystem>
#include <string>
#include <vector>

class QLabel;
class QToolButton;
class QHBoxLayout;
class QVBoxLayout;

// The help overlay (user 2026-12-07 "중앙 오버레이", mockup routine-help-2.html): a centred card that pops up over
// the routine screen, like the command palette (Qt::Popup: an outside click or Esc closes it, no title bar, no
// taskbar entry). Every "?" fills it with its topic: crumb and title, the routinehelp paragraphs, the example as
// a row of small chord diagrams (one board per chord of the progression, cropped to the frets it uses; a scale
// form is one board), a photo when data/help/<topic>.png exists, [들어보기] and [지판에서 보기], and the related
// topics as links. Nothing here is a rule of its own: the texts are routinehelp's, the examples slotbuilder's.
namespace cc::ui
{

class ChordDiagram;
class RoutineSession;
class Settings;
class Theme;

class HelpOverlay final : public QFrame
{
    Q_OBJECT
public:
    HelpOverlay(const Theme &theme,
                const Settings &settings,
                const RoutineSession &session,
                std::filesystem::path photoDir,
                QWidget *parent = nullptr);

    /// Fills the overlay with the topic (unknown ids leave it unchanged) and returns whether it was known.
    bool showTopic(const std::string &id);
    /// Centres the overlay over `host` and shows it (a popup: it closes itself on an outside click or Esc).
    void popUpOver(QWidget *host);

    [[nodiscard]] const std::string &topicId() const;
    [[nodiscard]] const std::vector<Slot> &exampleSlots() const; // empty for a topic without an example
    [[nodiscard]] const HelpTopic &topic() const;
    [[nodiscard]] const std::vector<ChordDiagram *> &diagrams() const; // one per example slot
    [[nodiscard]] QLabel *photo() const;
    [[nodiscard]] QToolButton *listenButton() const;
    [[nodiscard]] QToolButton *boardButton() const;

signals:
    void listenRequested(); // the shell sounds exampleSlots()
    void showOnBoardRequested(); // the shell puts topic().example on the central board

private:
    void buildFigure(QVBoxLayout *into);
    void buildButtons(QVBoxLayout *into);
    void fillParagraphs();
    void fillFigure();
    void fillPhoto();
    void fillRelated();
    [[nodiscard]] std::vector<Slot> buildExample() const;
    void addDiagram(const Slot &slot);

    const Theme *m_theme;
    const Settings *m_settings;
    const RoutineSession *m_session;
    std::filesystem::path m_photoDir;
    HelpTopic m_topic;
    std::vector<Slot> m_slots;
    std::vector<ChordDiagram *> m_diagrams;
    QLabel *m_crumb;
    QLabel *m_title;
    QVBoxLayout *m_paragraphs;
    QWidget *m_figure = nullptr;
    QHBoxLayout *m_strip = nullptr; // the row of chord diagrams and the arrows between them
    QLabel *m_photo = nullptr;
    QToolButton *m_listen = nullptr;
    QToolButton *m_onBoard = nullptr;
    QHBoxLayout *m_related = nullptr;
};

} // namespace cc::ui
