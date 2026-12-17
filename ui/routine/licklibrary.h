// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/routine/lick.h"
#include "core/routine/lickfile.h"

#include <QObject>
#include <QString>
#include <QStringList>

#include <filesystem>
#include <string>
#include <vector>

// The user's licks (docs/features/lick.md): the lick folder in the app data folder as a list, the one being
// practised, and what the list's panel does to it — register files, rename, give a genre, correct the key, remove.
// The session plays whichever lick is current; this object keeps the two in step and the folder up to date.
namespace cc::ui
{

class RoutineSession;

class LickLibrary final : public QObject
{
    Q_OBJECT
public:
    /// `kind` says what the folder holds and which of the session's two contents it drives: licks (module 06) or
    /// rhythm patterns (module 07; a page is cut into numbered patterns instead of phrases).
    LickLibrary(std::filesystem::path folder,
                RoutineSession &session,
                routine::PhraseKind kind = routine::PhraseKind::Lick,
                QObject *parent = nullptr);
    /// The pages of patterns that come with the app (<data>/rhythms, rhythm.md section 16), listed with the user's
    /// own from then on: one page, one item (user 2026-12-16). They are not the user's to rename or remove. A page
    /// that does not parse is reported through failed(); the rest still come.
    void addBuiltIn(const std::filesystem::path &folder);
    [[nodiscard]] static bool isBuiltIn(const routine::Lick &lick);
    [[nodiscard]] routine::PhraseKind kind() const;

    [[nodiscard]] const std::vector<routine::Lick> &licks() const;
    [[nodiscard]] const routine::Lick *current() const;
    /// The genres in use, without the empty one: a lick's sorted by the alphabet, a rhythm's chapters in the order
    /// the list has them.
    [[nodiscard]] QStringList genres() const;
    [[nodiscard]] const std::filesystem::path &folder() const;

    void select(const std::string &id);
    /// Registers each file (copied into the folder, split into its licks) and makes the first lick that came in
    /// the current one. A file that is refused is reported through failed(); the others still come in. Returns the
    /// number of licks added.
    int registerFiles(const std::vector<std::filesystem::path> &files);
    void removeCurrent();
    void setName(const QString &name);
    void setGenre(const QString &genre);
    void setKey(theory::PitchClass tonic, bool minor); // the user's word: no longer "estimated"

signals:
    void changed(); // the list, the current lick or its details
    void failed(const QString &message);

private:
    void reload(const std::string &selectId);
    [[nodiscard]] std::string pageIdOf(const std::string &id) const;
    void store(routine::Lick lick); // saves the edited current lick and hands it to the session

    std::filesystem::path m_folder;
    RoutineSession *m_session;
    routine::PhraseKind m_kind;
    std::vector<routine::Lick> m_licks;
    std::vector<routine::Lick> m_builtIn; // the pages the app ships; never written to the folder
    std::string m_startId; // the one last practised, as the state had it before the first load cleared what it missed
};

} // namespace cc::ui
