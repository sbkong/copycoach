// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/licklibrary.h"

#include "core/routine/lickfile.h"
#include "ui/routine/routinesession.h"
#include "ui/shell/errortext.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace cc::ui
{

LickLibrary::LickLibrary(std::filesystem::path folder, RoutineSession &session, QObject *parent)
    : QObject(parent)
    , m_folder(std::move(folder))
    , m_session(&session)
{
    reload(m_session->state().lickId); // the lick last practised, when it is still there
}

const std::vector<routine::Lick> &LickLibrary::licks() const
{
    return m_licks;
}

const std::filesystem::path &LickLibrary::folder() const
{
    return m_folder;
}

const routine::Lick *LickLibrary::current() const
{
    const routine::Lick *playing = m_session->lick();
    if (playing == nullptr) {
        return nullptr;
    }
    const auto it = std::ranges::find(m_licks, playing->id, &routine::Lick::id);
    return it == m_licks.end() ? nullptr : &*it;
}

QStringList LickLibrary::genres() const
{
    QStringList genres;
    for (const routine::Lick &lick : m_licks) {
        const QString genre = QString::fromStdString(lick.genre);
        if (!genre.isEmpty() && !genres.contains(genre)) {
            genres.push_back(genre);
        }
    }
    genres.sort();
    return genres;
}

/// The folder again; the lick named `selectId` becomes the current one, else the first, else none.
void LickLibrary::reload(const std::string &selectId)
{
    routine::LickList list = routine::loadLicks(m_folder);
    m_licks = std::move(list.licks);
    for (const Error &error : list.errors) {
        emit failed(errorText(error));
    }
    auto chosen = std::ranges::find(m_licks, selectId, &routine::Lick::id);
    if (chosen == m_licks.end()) {
        chosen = m_licks.begin();
    }
    m_session->setLick(chosen == m_licks.end() ? std::nullopt : std::optional(*chosen));
    emit changed();
}

void LickLibrary::select(const std::string &id)
{
    const auto chosen = std::ranges::find(m_licks, id, &routine::Lick::id);
    if (chosen == m_licks.end() || (m_session->lick() != nullptr && m_session->lick()->id == id)) {
        return;
    }
    m_session->setLick(*chosen);
    emit changed();
}

int LickLibrary::registerFiles(const std::vector<std::filesystem::path> &files)
{
    int added = 0;
    std::string first;
    for (const std::filesystem::path &file : files) {
        const Result<std::vector<routine::Lick>> licks =
            routine::registerLickFile(m_folder, file, RoutineSession::localDay());
        if (!licks) {
            emit failed(errorText(licks.error()));
            continue;
        }
        added += static_cast<int>(licks->size());
        if (first.empty() && !licks->empty()) {
            first = licks->front().id;
        }
    }
    if (added > 0) {
        reload(first);
    }
    return added;
}

void LickLibrary::removeCurrent()
{
    const routine::Lick *lick = current();
    if (lick == nullptr) {
        return;
    }
    // the next lick in the list takes its place, or the one before when it was the last
    const auto found = std::ranges::find(m_licks, lick->id, &routine::Lick::id);
    const auto at = static_cast<std::size_t>(std::distance(m_licks.begin(), found));
    std::string next;
    if (at + 1 < m_licks.size()) {
        next = m_licks[at + 1].id;
    } else if (at > 0) {
        next = m_licks[at - 1].id;
    }
    if (const Result<void> removed = routine::removeLick(m_folder, *lick); !removed) {
        emit failed(errorText(removed.error()));
        return;
    }
    reload(next);
}

void LickLibrary::store(routine::Lick lick)
{
    if (const Result<void> saved = routine::saveLick(m_folder, lick); !saved) {
        emit failed(errorText(saved.error()));
        return;
    }
    const auto it = std::ranges::find(m_licks, lick.id, &routine::Lick::id);
    if (it != m_licks.end()) {
        *it = lick;
    }
    m_session->setLick(std::move(lick));
    emit changed();
}

void LickLibrary::setName(const QString &name)
{
    const routine::Lick *lick = current();
    const std::string text = name.trimmed().toStdString();
    if (lick == nullptr || text.empty() || text == lick->name) {
        return; // a lick keeps a name
    }
    routine::Lick edited = *lick;
    edited.name = text;
    store(std::move(edited));
}

void LickLibrary::setGenre(const QString &genre)
{
    const routine::Lick *lick = current();
    const std::string text = genre.trimmed().toStdString();
    if (lick == nullptr || text == lick->genre) {
        return;
    }
    routine::Lick edited = *lick;
    edited.genre = text;
    store(std::move(edited));
}

void LickLibrary::setKey(theory::PitchClass tonic, bool minor)
{
    const routine::Lick *lick = current();
    if (lick == nullptr || (lick->key.tonic == tonic && lick->key.minor == minor && !lick->key.inferred)) {
        return;
    }
    routine::Lick edited = *lick;
    edited.key = routine::LickKey{tonic, minor, false};
    store(std::move(edited));
}

} // namespace cc::ui
