// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/io/limits.h"
#include "core/score/gpifcontext.h"
#include "core/score/musicxmlcontext.h"
#include "core/theory/constants.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>
#include <map>
#include <string_view>

// The document level of a GPIF score: header, tracks (tuning, capo, chord names), master bars (meter, key,
// section, triplet feel) with one bar per track, and the tempo automations.
namespace cc::score::detail
{

void GpifReader::warn(std::string text)
{
    out.warnings.push_back(std::move(text));
}

model::Measure &GpifReader::measureAt(std::size_t index)
{
    auto &measures = out.score.measures;
    while (measures.size() <= index) {
        model::Measure measure;
        measure.id = ids->next();
        measures.push_back(std::move(measure));
    }
    return measures[index];
}

std::vector<int> intsOf(const char *text)
{
    std::vector<int> values;
    const char *at = text;
    const char *end = text + std::strlen(text); // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    while (at < end && values.size() < io::maxListItems) {
        int value = 0;
        const auto [next, error] = std::from_chars(at, end, value);
        if (error == std::errc()) {
            values.push_back(value);
            at = next;
        } else {
            ++at; // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic) a separator, or junk to step over
        }
    }
    return values;
}

pugi::xml_node propertyOf(const pugi::xml_node &properties, const char *name)
{
    return properties.find_child_by_attribute("Property", "name", name);
}

namespace
{

constexpr double defaultTempoBpm = 120.0;
constexpr double tripletSwing = 2.0 / 3.0;
constexpr double dottedSwing = 0.75;

IdTable tableOf(const pugi::xml_node &list)
{
    IdTable table;
    for (const pugi::xml_node &item : list.children()) {
        if (table.size() >= std::size_t{16} * io::maxListItems) {
            break; // far beyond any real score; the rest is simply not found later
        }
        table.emplace(item.attribute("id").as_int(-1), item);
    }
    return table;
}

void readHeader(GpifReader &reader, const pugi::xml_node &score)
{
    reader.out.title = score.child("Title").text().as_string();
    for (const char *field : {"SubTitle", "Artist", "Album", "Words", "Music", "Copyright", "Tabber"}) {
        const std::string text = score.child(field).text().as_string();
        if (!text.empty() && text.size() <= io::maxNameBytes) {
            reader.out.credits.push_back(text);
        }
    }
}

/// "40 45 50 55 59 64" (low to high) -> the model's strings (string 1, the highest, first); the capo fret.
void readTuning(GpifReader &reader, std::size_t track, const pugi::xml_node &properties)
{
    const std::vector<int> pitches = intsOf(propertyOf(properties, "Tuning").child("Pitches").text().as_string());
    if (pitches.size() < static_cast<std::size_t>(theory::minStrings)
        || pitches.size() > static_cast<std::size_t>(theory::maxStrings)) {
        reader.warn("track " + std::to_string(track + 1) + ": no usable tuning in the file ("
                    + std::to_string(pitches.size()) + " strings), standard tuning assumed");
        return;
    }
    theory::Tuning tuning;
    tuning.strings.assign(pitches.rbegin(), pitches.rend());
    tuning.capo = std::clamp(propertyOf(properties, "CapoFret").child("Fret").text().as_int(0), 0, maxFret);
    reader.out.score.tracks[track].tuning = std::move(tuning);
}

/// The chord names a track's beats point at: <Property name="DiagramCollection"><Items><Item id name>.
std::unordered_map<int, std::string> chordNamesOf(const pugi::xml_node &properties)
{
    std::unordered_map<int, std::string> names;
    for (const pugi::xml_node &item : propertyOf(properties, "DiagramCollection").child("Items").children("Item")) {
        const std::string name = item.attribute("name").as_string();
        if (!name.empty() && name.size() <= io::maxNameBytes && names.size() < io::maxListItems) {
            names.emplace(item.attribute("id").as_int(-1), name);
        }
    }
    return names;
}

Result<void> readTracks(GpifReader &reader, const pugi::xml_node &tracks)
{
    std::size_t firstBar = 0;
    for (const pugi::xml_node &track : tracks.children("Track")) {
        if (reader.out.score.tracks.size() >= io::maxTracks) {
            return fail(ErrorCode::FileCorrupt, reader.path, "more than " + std::to_string(io::maxTracks) + " tracks");
        }
        const std::size_t index = reader.out.score.tracks.size();
        reader.out.score.tracks.push_back(model::Track{reader.ids->next(),
                                                       track.child("Name").text().as_string(),
                                                       theory::Tuning::standardSix(),
                                                       model::TrackRole::Other});
        const auto staves = track.child("Staves").children("Staff");
        const auto staffCount = static_cast<std::size_t>(std::distance(staves.begin(), staves.end()));
        // Guitar Pro 7 and 8 keep the tuning on the staff; a file without staves has it on the track itself
        const pugi::xml_node properties =
            staffCount > 0 ? staves.begin()->child("Properties") : track.child("Properties");
        readTuning(reader, index, properties);
        reader.chordNames.push_back(chordNamesOf(properties));
        reader.firstBarOf.push_back(firstBar);
        if (staffCount > 1) {
            reader.warn("track " + std::to_string(index + 1) + ": only its first staff is read");
        }
        firstBar += std::max<std::size_t>(staffCount, 1);
    }
    if (reader.out.score.tracks.empty()) {
        return fail(ErrorCode::FileCorrupt, reader.path, "no tracks");
    }
    return {};
}

/// "4/4" -> the meter; nullopt when it is not one the model holds.
std::optional<model::TimeSignature> timeOf(std::string_view text)
{
    const std::vector<int> parts = intsOf(std::string(text).c_str()); // the slash is a separator like any other
    if (parts.size() != 2) {
        return std::nullopt;
    }
    constexpr std::array<int, 5> units{1, 2, 4, 8, 16};
    const bool valid = parts[0] >= 1 && parts[0] <= 32 && std::ranges::find(units, parts[1]) != units.end();
    return valid ? std::optional(model::TimeSignature{parts[0], parts[1]}) : std::nullopt;
}

void readTimeAndKey(GpifReader &reader, std::size_t index, const pugi::xml_node &masterBar)
{
    model::Measure &measure = reader.measureAt(index);
    if (const auto time = timeOf(masterBar.child("Time").text().as_string())) {
        if (index == 0) {
            reader.out.score.initialTimeSig = *time;
        } else if (!(*time == reader.time)) {
            measure.timeSig = *time;
        }
        reader.time = *time;
    }
    if (const pugi::xml_node key = masterBar.child("Key"); !key.empty()) {
        const model::KeySignature sig{std::clamp(key.child("AccidentalCount").text().as_int(0), -7, 7),
                                      std::strcmp(key.child("Mode").text().as_string(), "Minor") == 0};
        if (index == 0) {
            reader.out.score.initialKeySig = sig;
        } else if (!(sig == reader.key)) {
            measure.keySig = sig;
        }
        reader.key = sig;
    }
}

/// Triplet8th is the swing the model holds (2/3), Dotted8th the hard one (3/4); the sixteenth and Scottish feels
/// have no equivalent and play straight.
void readFeel(GpifReader &reader, std::size_t index, const pugi::xml_node &masterBar)
{
    const std::string_view feel = masterBar.child("TripletFeel").text().as_string();
    double ratio = model::straightSwing;
    if (feel == "Triplet8th") {
        ratio = tripletSwing;
    } else if (feel == "Dotted8th") {
        ratio = dottedSwing;
    } else if (!feel.empty() && feel != "NoTripletFeel" && !reader.feelWarned) {
        reader.warn("triplet feel \"" + std::string(feel) + "\" is played straight");
        reader.feelWarned = true;
    }
    if (index == 0) {
        reader.out.score.initialSwingRatio = ratio;
    } else if (ratio != reader.swing) {
        reader.measureAt(index).swingRatio = ratio;
    }
    reader.swing = ratio;
}

void readSection(GpifReader &reader, std::size_t index, const pugi::xml_node &masterBar)
{
    const pugi::xml_node section = masterBar.child("Section");
    const std::string letter = section.child("Letter").text().as_string();
    const std::string name = section.child("Text").text().as_string();
    const bool fits = letter.size() <= io::maxNameBytes && name.size() <= io::maxNameBytes
        && reader.out.score.sections.size() < io::maxListItems;
    if (!section.empty() && fits && (!letter.empty() || !name.empty())) {
        reader.out.score.sections.push_back(model::Section{reader.ids->next(), index, letter, name});
    }
    const bool repeats = !masterBar.child("Repeat").empty() || !masterBar.child("AlternateEndings").empty()
        || !masterBar.child("Directions").empty();
    if (repeats && !reader.repeatsWarned) {
        reader.warn("repeats, endings and jumps are not read: the bars are taken once, in file order");
        reader.repeatsWarned = true;
    }
}

void warnExtraVoices(GpifReader &reader)
{
    if (!reader.extraVoicesWarned) {
        reader.warn("voices 3 and 4 are not read (the model holds two voices)");
        reader.extraVoicesWarned = true;
    }
}

/// One track's bar: voices 1 and 2 (the model holds two); a voice id of -1 is an unused voice.
void readBar(GpifReader &reader, std::size_t index, std::size_t track, const pugi::xml_node &bar)
{
    const std::vector<int> voices = intsOf(bar.child("Voices").text().as_string());
    for (std::size_t v = 0; v < voices.size(); ++v) {
        const auto voice = reader.voices.find(voices[v]);
        if (voices[v] < 0 || voice == reader.voices.end()) {
            continue;
        }
        if (v >= static_cast<std::size_t>(theory::maxVoices)) {
            warnExtraVoices(reader);
            continue;
        }
        readVoice(reader, index, track, static_cast<int>(v) + 1, voice->second);
    }
}

/// The bar of every track in a master bar's list ("0 1": track 1's bar, track 2's bar).
void readBarsOf(GpifReader &reader, std::size_t index, const pugi::xml_node &masterBar)
{
    const std::vector<int> bars = intsOf(masterBar.child("Bars").text().as_string());
    for (std::size_t track = 0; track < reader.firstBarOf.size(); ++track) {
        const std::size_t at = reader.firstBarOf[track];
        const auto bar = at < bars.size() ? reader.bars.find(bars[at]) : reader.bars.end();
        if (bar != reader.bars.end()) {
            readBar(reader, index, track, bar->second);
        }
    }
}

Result<void> readMasterBars(GpifReader &reader, const pugi::xml_node &masterBars)
{
    std::size_t index = 0;
    for (const pugi::xml_node &masterBar : masterBars.children("MasterBar")) {
        if (index >= io::maxMeasures) {
            return fail(ErrorCode::FileCorrupt, reader.path, "more than " + std::to_string(io::maxMeasures) + " bars");
        }
        readTimeAndKey(reader, index, masterBar);
        readFeel(reader, index, masterBar);
        readSection(reader, index, masterBar);
        readBarsOf(reader, index, masterBar);
        sortBeats(reader.measureAt(index));
        ++index;
    }
    if (index == 0) {
        return fail(ErrorCode::FileCorrupt, reader.path, "no bars");
    }
    return {};
}

/// Quarter notes per beat of a tempo automation's unit. 2 = quarter is what the sample file carries; the other
/// numbers follow how alphaTab reads the format (1 eighth, 3 dotted quarter, 4 half, 5 dotted half).
double quartersPerTempoBeat(int unit)
{
    constexpr std::array<double, 6> quarters{1.0, 0.5, 1.0, 1.5, 2.0, 3.0};
    return unit >= 1 && unit <= 5 ? quarters[static_cast<std::size_t>(unit)] : 1.0;
}

/// <Automation><Type>Tempo</Type><Bar>n</Bar><Value>116 2</Value>: quarter-note tempo per bar, the first one of a
/// bar counting (a change inside a bar is not held by the model).
void readTempo(GpifReader &reader, const pugi::xml_node &automations)
{
    std::map<std::size_t, double> perBar;
    for (const pugi::xml_node &automation : automations.children("Automation")) {
        if (std::strcmp(automation.child("Type").text().as_string(), "Tempo") != 0) {
            continue;
        }
        const std::vector<int> value = intsOf(automation.child("Value").text().as_string());
        const int bar = automation.child("Bar").text().as_int(0);
        if (!value.empty() && value.front() > 0 && bar >= 0) {
            const double unit = quartersPerTempoBeat(value.size() > 1 ? value[1] : 2);
            perBar.emplace(static_cast<std::size_t>(bar), value.front() * unit);
        }
    }
    for (const auto &[bar, bpm] : perBar) {
        if (bar >= reader.out.score.measures.size()) {
            break;
        }
        if (bar == 0) {
            reader.out.score.initialTempoBpm = bpm;
        } else if (bpm != reader.tempo) {
            reader.measureAt(bar).tempoBpm = bpm;
        }
        reader.tempo = bpm;
    }
    if (!perBar.contains(0)) {
        reader.out.score.initialTempoBpm = defaultTempoBpm;
        reader.warn("no tempo at the first bar, 120 bpm assumed");
    }
}

void reportDropped(GpifReader &reader)
{
    if (reader.graceBeats > 0) {
        reader.warn(std::to_string(reader.graceBeats) + " grace notes are not read");
    }
    if (reader.mutedNotes > 0) {
        reader.warn(std::to_string(reader.mutedNotes) + " muted notes are read as normal notes");
    }
}

} // namespace

Result<void> readGpif(GpifReader &reader, const pugi::xml_node &root)
{
    reader.bars = tableOf(root.child("Bars"));
    reader.voices = tableOf(root.child("Voices"));
    reader.beats = tableOf(root.child("Beats"));
    reader.notes = tableOf(root.child("Notes"));
    reader.rhythms = tableOf(root.child("Rhythms"));
    readHeader(reader, root.child("Score"));
    if (Result<void> r = readTracks(reader, root.child("Tracks")); !r) {
        return r;
    }
    if (Result<void> r = readMasterBars(reader, root.child("MasterBars")); !r) {
        return r;
    }
    readTempo(reader, root.child("MasterTrack").child("Automations"));
    reportDropped(reader);
    return {};
}

} // namespace cc::score::detail
