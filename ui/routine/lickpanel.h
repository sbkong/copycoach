// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QStringList>
#include <QWidget>

class QAction;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;

namespace cc::routine
{
struct Lick;
}

// The lick module's group in the inspector (docs/features/lick.md section 3): the genre to list, the licks, the
// [등록…] and [삭제] buttons, and the current lick's name, genre and key. An empty library shows one sentence and
// the register button. Everything it does goes through LickLibrary; the two actions are the shell's
// (routine.lick.import opens the file dialog, routine.lick.remove asks first).
namespace cc::ui
{

class LickLibrary;
class Theme;

class LickPanel final : public QWidget
{
    Q_OBJECT
public:
    struct Actions {
        QAction *import = nullptr;
        QAction *remove = nullptr;
        QAction *unpick = nullptr; // rhythm only: forget the picked patterns (routine.rhythm.unpick); null = no row
        QAction *pickedView = nullptr; // rhythm only: the picked together, or back to the page
    };

    LickPanel(const Theme &theme, LickLibrary &library, Actions actions, QWidget *parent = nullptr);

    /// Rhythm: the pattern numbers picked on the score to be played alone (rhythm.md section 19); the row under the
    /// list names them and ends in 비우기, or says how to pick when there are none.
    void setPickedPatterns(const QStringList &numbers, bool shownTogether = false);
    [[nodiscard]] QStringList pickedPatterns() const;
    [[nodiscard]] QLabel *pickedNote() const;

    [[nodiscard]] QListWidget *list() const;
    [[nodiscard]] QComboBox *genreFilter() const;
    [[nodiscard]] QLineEdit *nameEdit() const;
    [[nodiscard]] QLineEdit *genreEdit() const;
    [[nodiscard]] QComboBox *keyBox() const;
    [[nodiscard]] QLabel *emptyNote() const;
    [[nodiscard]] QLabel *inferredNote() const;

private:
    [[nodiscard]] bool rhythm() const; // the library holds rhythm patterns: other words, no key
    void buildList(const Actions &actions);
    void buildPicked(const Actions &actions);
    void buildDetails();
    void sync();
    void syncFilter();
    void syncList();
    void syncDetails();
    [[nodiscard]] QString rowText(const routine::Lick &lick) const;

    const Theme *m_theme;
    LickLibrary *m_library;
    QAction *m_remove;
    QLabel *m_empty = nullptr;
    QComboBox *m_filter = nullptr;
    QListWidget *m_list = nullptr;
    QLabel *m_picked = nullptr; // rhythm: the picked patterns, or how to pick
    QStringList m_pickedNumbers;
    QWidget *m_details = nullptr; // the three fields: only with a current lick
    QLineEdit *m_name = nullptr;
    QLineEdit *m_genre = nullptr;
    QComboBox *m_key = nullptr;
    QLabel *m_inferred = nullptr; // "추정": the key came from the notes, not from the file or the user
};

} // namespace cc::ui
