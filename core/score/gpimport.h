// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/score/musicxmlimport.h"

#include <filesystem>
#include <string_view>

// Guitar Pro 7 / 8 (.gp) -> the event model (docs/features/lick.md section 14, user 2026-12-11). A .gp file is a zip
// whose Content/score.gpif is XML: master bars (meter, key, section, triplet feel) point at one bar per track, a bar
// at its voices, a voice at its beats, a beat at a rhythm and its notes. Read: tracks with tuning and capo, string and
// fret as written, note values with dots and tuplets, ties, rests, tempo, chord names, sections and free text. Not
// read: grace notes, repeats, bends, slides and the other articulations (the model has no field for them), a second
// staff, voices 3 and 4. The older formats are refused: .gp3 / .gp4 / .gp5 are binary and .gpx (Guitar Pro 6) is a
// different container.
namespace cc::score
{

/// The largest score.gpif read out of an archive, and the largest archive opened (it may carry a backing track).
constexpr std::size_t maxGpifBytes = std::size_t{64} * 1024 * 1024;
constexpr std::size_t maxGpArchiveBytes = std::size_t{512} * 1024 * 1024;

Result<ScoreImport> importGp(const std::filesystem::path &path, model::IdGenerator &ids);
/// The XML inside the archive. `path` only names the document in errors and warnings.
Result<ScoreImport> importGpifData(std::string_view xml, const std::filesystem::path &path, model::IdGenerator &ids);

} // namespace cc::score
