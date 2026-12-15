// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/error.h"
#include "core/routine/lick.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// The lick folder in the app data folder (docs/features/lick.md section 4): one <id>.json per lick (name, genre,
// key, the score) and, under files/, a copy of every registered file, so a lick is read again without the file it
// came from (user 2026-12-11).
namespace cc::routine
{

constexpr int lickSchemaVersion = 1;

struct LickList { // NOLINT(bugprone-exception-escape) plain aggregate
    std::vector<Lick> licks; // by day added, then name
    std::vector<Error> errors; // a lick file that would not load: it is left out, the rest still come
};

/// Every <id>.json of the folder; a folder that is not there yet is an empty list.
LickList loadLicks(const std::filesystem::path &folder);

/// Writes <folder>/<id>.json atomically (the folder is made when missing).
Result<void> saveLick(const std::filesystem::path &folder, const Lick &lick);

/// Removes the lick's file, and the registered file's copy once no other lick of the folder came from it.
Result<void> removeLick(const std::filesystem::path &folder, const Lick &lick);

/// What a registered file holds, which is how it is cut up: phrases parted by bars of rest (a lick file), or
/// numbered patterns of a few bars each (a page of rhythms, docs/features/rhythm.md).
enum class PhraseKind : std::uint8_t {
    Lick,
    Rhythm,
};

/// Registers a file: .gp (Guitar Pro 7 / 8), .musicxml or .xml. Copies it under files/, reads it, splits it
/// into its licks (splitLicks) or its patterns (splitPatterns) and saves each with a new id. `today` is the local
/// day for `added`. A file without a note is FileCorrupt; another extension is Unsupported.
Result<std::vector<Lick>> registerLickFile(const std::filesystem::path &folder,
                                           const std::filesystem::path &file,
                                           const std::string &today,
                                           PhraseKind kind = PhraseKind::Lick);

/// True for the extensions registerLickFile takes (lower or upper case).
bool isLickFile(const std::filesystem::path &file);

} // namespace cc::routine
