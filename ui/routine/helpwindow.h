// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "ui/routine/routinehelp.h"
#include "ui/routine/slotbuilder.h"

#include <QDialog>

#include <filesystem>
#include <string>
#include <vector>

class QLabel;
class QToolButton;
class QHBoxLayout;
class QVBoxLayout;

// The help window (user 2026-12-07 "사진 + 설명", mockup routine-help.html): one modeless window, like 통계, that
// every "?" fills with its topic. Crumb and title, the topic's paragraphs, then the example drawn live on a
// fretboard (the first slot solid, the next ones faint with their names: the dots follow the label and colour
// settings), a photo when data/help/<topic>.png exists, [들어보기] and [지판에서 보기], and the related topics as
// links. Nothing here is a rule of its own: the texts are routinehelp's, the examples are slotbuilder's.
namespace cc::ui
{

class FretboardView;
struct FretboardScene;
class RoutineSession;
class Settings;
class Theme;

class HelpWindow final : public QDialog
{
    Q_OBJECT
public:
    HelpWindow(const Theme &theme,
               const Settings &settings,
               const RoutineSession &session,
               std::filesystem::path photoDir,
               QWidget *parent = nullptr);

    /// Fills the window with the topic (unknown ids leave it as it is) and returns whether it was known.
    bool showTopic(const std::string &id);
    [[nodiscard]] const std::string &topicId() const;
    [[nodiscard]] const std::vector<Slot> &exampleSlots() const; // empty for a topic without an example
    [[nodiscard]] const HelpTopic &topic() const;
    [[nodiscard]] FretboardView *board() const;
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
    [[nodiscard]] FretboardScene sceneFor(const std::vector<Slot> &shownSlots) const; // not "slots": a Qt keyword macro
    void appendSlotDots(FretboardScene &scene, const Slot &slot, bool shown) const;
    [[nodiscard]] std::vector<Slot> buildExample() const;

    const Theme *m_theme;
    const Settings *m_settings;
    const RoutineSession *m_session;
    std::filesystem::path m_photoDir;
    HelpTopic m_topic;
    std::vector<Slot> m_slots;
    QLabel *m_crumb;
    QLabel *m_title;
    QVBoxLayout *m_paragraphs;
    QWidget *m_figure = nullptr;
    FretboardView *m_board = nullptr;
    QLabel *m_figureCaption = nullptr;
    QLabel *m_photo = nullptr;
    QToolButton *m_listen = nullptr;
    QToolButton *m_onBoard = nullptr;
    QHBoxLayout *m_related = nullptr;
};

} // namespace cc::ui
