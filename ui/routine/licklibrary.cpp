// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/licklibrary.h"

#include "core/routine/lickfile.h"
#include "core/routine/rhythmtext.h"
#include "ui/routine/routinesession.h"
#include "ui/shell/errortext.h"

#include <algorithm>
#include <iterator>
#include <map>
#include <string_view>
#include <utility>

namespace cc::ui
{

LickLibrary::LickLibrary(std::filesystem::path folder,
                         RoutineSession &session,
                         routine::PhraseKind kind,
                         QObject *parent)
    : QObject(parent)
    , m_folder(std::move(folder))
    , m_session(&session)
    , m_kind(kind)
{
    const routine::RoutineState &state = m_session->state();
    m_startId = kind == routine::PhraseKind::Rhythm ? state.rhythmId : state.lickId;
    reload(m_startId); // the one last practised, if it is among the user's own
}

namespace
{

/// Pages that share a topic are told apart by their place among them: "8분음표 1", "8분음표 2", "8분음표 3", in
/// the order they come (user 2026-12-17). A topic that stands once keeps its name.
void numberSameNames(std::vector<routine::Lick> &pages)
{
    std::map<std::string, int> total;
    for (const routine::Lick &page : pages) {
        ++total[page.name];
    }
    std::map<std::string, int> seen;
    for (routine::Lick &page : pages) {
        if (total[page.name] > 1) {
            const int place = ++seen[page.name];
            page.name += " " + std::to_string(place);
        }
    }
}

} // namespace

void LickLibrary::addBuiltIn(const std::filesystem::path &folder)
{
    routine::BuiltInRhythms shipped = routine::loadBuiltInRhythms(folder);
    m_builtIn = std::move(shipped.pages);
    numberSameNames(m_builtIn);
    for (const Error &error : shipped.errors) {
        emit failed(errorText(error));
    }
    m_startId = pageIdOf(m_startId);
    // the one last practised may be one of these: the first load could not find it and fell back
    const routine::Lick *chosen = current();
    const bool keep = chosen != nullptr && (chosen->id == m_startId || m_startId.empty());
    reload(keep ? chosen->id : m_startId);
}

/// The id of the built-in page that holds `id`'s number: a state written while a pattern was the unit names a
/// pattern ("builtin-35"), and the page starts at 31. Any other id comes back as it is.
std::string LickLibrary::pageIdOf(const std::string &id) const
{
    const std::string_view prefix = routine::builtInRhythmPrefix;
    if (!id.starts_with(prefix)) {
        return id;
    }
    const int number = QString::fromStdString(id.substr(prefix.size())).toInt();
    std::string page = id;
    for (const routine::Lick &builtIn : m_builtIn) { // in number order: the last page that starts at or before it
        if (QString::fromStdString(builtIn.id.substr(prefix.size())).toInt() <= number) {
            page = builtIn.id;
        }
    }
    return page;
}

bool LickLibrary::isBuiltIn(const routine::Lick &lick)
{
    return routine::isBuiltInRhythm(lick);
}

routine::PhraseKind LickLibrary::kind() const
{
    return m_kind;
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
    const routine::Lick *playing = m_session->phrase(m_kind);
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
    if (m_kind != routine::PhraseKind::Rhythm) {
        genres.sort(); // a lick's genre is the user's word: by the alphabet
    } // a rhythm's is its chapter: in the order the chapters come (user 2026-12-17), which is the list's own
    return genres;
}

/// The folder again; the lick named `selectId` becomes the current one, else the first, else none.
void LickLibrary::reload(const std::string &selectId)
{
    routine::LickList list = routine::loadLicks(m_folder);
    m_licks = m_builtIn; // the app's own first; the user's after them
    std::ranges::move(list.licks, std::back_inserter(m_licks));
    if (m_kind == routine::PhraseKind::Rhythm) { // patterns are numbered: 2 before 10, whatever day they came in
        // a page of the app's stands where its first number does (its name is its topic); the user's by its number
        const auto numberOf = [](const routine::Lick &lick) {
            const std::string_view prefix = routine::builtInRhythmPrefix;
            const std::string &text = isBuiltIn(lick) ? lick.id.substr(prefix.size()) : lick.name;
            return QString::fromStdString(text).toInt();
        };
        std::ranges::stable_sort(m_licks, [&numberOf](const routine::Lick &a, const routine::Lick &b) {
            const int left = numberOf(a);
            const int right = numberOf(b);
            return left != right ? left < right : a.name < b.name;
        });
    }
    for (const Error &error : list.errors) {
        emit failed(errorText(error));
    }
    auto chosen = std::ranges::find(m_licks, selectId, &routine::Lick::id);
    if (chosen == m_licks.end()) {
        chosen = m_licks.begin();
    }
    m_session->setPhrase(m_kind, chosen == m_licks.end() ? std::nullopt : std::optional(*chosen));
    emit changed();
}

void LickLibrary::select(const std::string &id)
{
    const auto chosen = std::ranges::find(m_licks, id, &routine::Lick::id);
    if (chosen == m_licks.end() || (m_session->phrase(m_kind) != nullptr && m_session->phrase(m_kind)->id == id)) {
        return;
    }
    m_session->setPhrase(m_kind, *chosen);
    emit changed();
}

int LickLibrary::registerFiles(const std::vector<std::filesystem::path> &files)
{
    int added = 0;
    std::string first;
    for (const std::filesystem::path &file : files) {
        const Result<std::vector<routine::Lick>> licks =
            routine::registerLickFile(m_folder, file, RoutineSession::localDay(), m_kind);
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
    if (lick == nullptr || isBuiltIn(*lick)) {
        return; // nothing chosen, or one that came with the app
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
    if (isBuiltIn(lick)) {
        return; // the app's own patterns are not edited
    }
    if (const Result<void> saved = routine::saveLick(m_folder, lick); !saved) {
        emit failed(errorText(saved.error()));
        return;
    }
    const auto it = std::ranges::find(m_licks, lick.id, &routine::Lick::id);
    if (it != m_licks.end()) {
        *it = lick;
    }
    m_session->setPhrase(m_kind, std::move(lick));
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
