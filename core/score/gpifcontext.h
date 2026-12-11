// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/score/musicxmlimport.h"

#include <pugixml.hpp>

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

// Shared between the GPIF reader's files (gpifreader.cpp, gpifbeat.cpp): the state that walks a Guitar Pro 7 / 8
// score.gpif. Not part of the public import interface (gpimport.h).
namespace cc::score::detail
{

/// GPIF keeps bars, voices, beats, notes and rhythms in flat lists and points at them by id.
using IdTable = std::unordered_map<int, pugi::xml_node>;

struct GpifReader {
    model::IdGenerator *ids = nullptr;
    std::string path;
    ScoreImport out;
    IdTable bars;
    IdTable voices;
    IdTable beats;
    IdTable notes;
    IdTable rhythms;
    std::vector<std::unordered_map<int, std::string>> chordNames; // per track: chord id -> name ("G7")
    std::vector<std::size_t> firstBarOf; // per track: where its first staff's bar sits in a master bar's list
    // values in force while walking the master bars, for change detection
    model::TimeSignature time{4, 4};
    model::KeySignature key;
    double tempo = 0.0; // 0 = none seen yet
    double swing = model::straightSwing;
    // what the model cannot hold, counted and reported once
    std::size_t graceBeats = 0;
    std::size_t mutedNotes = 0;
    bool extraVoicesWarned = false;
    bool repeatsWarned = false;
    bool feelWarned = false;

    void warn(std::string text);
    model::Measure &measureAt(std::size_t index);
};

/// The whole document: header, tracks, master bars, tempo.
Result<void> readGpif(GpifReader &reader, const pugi::xml_node &root);

/// Whitespace-separated integers ("0 -1 -1 -1", "7 8 9").
std::vector<int> intsOf(const char *text);
/// The <Property name="..."> child of a <Properties> node (empty node when it has none).
pugi::xml_node propertyOf(const pugi::xml_node &properties, const char *name);

// gpifbeat.cpp
/// One voice of one bar: its beats land in the measure from tick 0 on.
void readVoice(GpifReader &reader, std::size_t measureIndex, std::size_t track, int voice, const pugi::xml_node &node);

} // namespace cc::score::detail
