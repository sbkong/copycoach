// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/routine/lickfile.h"

#include "core/io/jsonfile.h"
#include "core/io/limits.h"
#include "core/project/scorejson.h"
#include "core/project/uuid.h"
#include "core/score/gpimport.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <system_error>
#include <tuple>

namespace cc::routine
{

namespace
{

using nlohmann::json;

constexpr const char *filesFolder = "files";

std::string lowerExtension(const std::filesystem::path &file)
{
    std::string extension = file.extension().string();
    std::ranges::transform(extension, extension.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return extension;
}

std::string textAt(const json &node, const char *name)
{
    const auto it = node.find(name);
    const bool usable =
        it != node.end() && it->is_string() && it->get_ref<const std::string &>().size() <= io::maxNameBytes;
    return usable ? it->get<std::string>() : std::string();
}

json toJson(const Lick &lick)
{
    return json{{"schema_version", lickSchemaVersion},
                {"id", lick.id},
                {"name", lick.name},
                {"genre", lick.genre},
                {"key",
                 {{"tonic", std::string(theory::flatName(lick.key.tonic))},
                  {"minor", lick.key.minor},
                  {"inferred", lick.key.inferred}}},
                {"source", lick.source},
                {"file", lick.file},
                {"added", lick.added},
                {"score", project::scoreToJson(lick.score)}};
}

Result<Lick> loadLick(const std::filesystem::path &path)
{
    Result<json> document = io::readJsonFile(path);
    if (!document) {
        return std::unexpected(document.error());
    }
    if (const auto version = io::schemaVersionOf(*document, lickSchemaVersion, path); !version) {
        return std::unexpected(version.error());
    }
    Lick lick;
    lick.id = textAt(*document, "id");
    if (!project::isUuid(lick.id) || lick.id != path.stem().string()) {
        return fail(ErrorCode::FileCorrupt, path.string(), "the lick's id is not the file's name");
    }
    lick.name = textAt(*document, "name");
    lick.genre = textAt(*document, "genre");
    lick.source = textAt(*document, "source");
    lick.file = textAt(*document, "file");
    lick.added = textAt(*document, "added");
    const json key = document->value("key", json::object());
    lick.key.tonic = theory::parsePitchClass(textAt(key, "tonic")).value_or(0);
    lick.key.minor = key.value("minor", json(false)).is_boolean() && key.value("minor", false);
    lick.key.inferred = !key.value("inferred", json(true)).is_boolean() || key.value("inferred", true);
    Result<model::Score> score = project::scoreFromJson(document->value("score", json::object()), path);
    if (!score) {
        return std::unexpected(score.error());
    }
    if (score->tracks.empty() || score->measures.empty()) {
        return fail(ErrorCode::FileCorrupt, path.string(), "the lick has no bars");
    }
    lick.score = std::move(*score);
    return lick;
}

Result<score::ScoreImport> importScoreFile(const std::filesystem::path &file)
{
    model::IdGenerator ids;
    const std::string extension = lowerExtension(file);
    if (extension == ".gp") {
        return score::importGp(file, ids);
    }
    if (extension == ".musicxml" || extension == ".xml") {
        return score::importMusicXml(file, ids);
    }
    return fail(ErrorCode::Unsupported, file.string(), "a lick is read from .gp, .musicxml or .xml");
}

/// The registered file under <folder>/files/<uuid><ext>; returns the copy's file name.
Result<std::string> keepCopy(const std::filesystem::path &folder, const std::filesystem::path &file)
{
    std::error_code ec;
    std::filesystem::create_directories(folder / filesFolder, ec);
    std::string name = project::newUuidV4() + lowerExtension(file);
    std::filesystem::copy_file(file, folder / filesFolder / name, ec);
    if (ec) {
        return fail(ErrorCode::WriteFailed, (folder / filesFolder / name).string(), ec.message());
    }
    return name;
}

} // namespace

bool isLickFile(const std::filesystem::path &file)
{
    const std::string extension = lowerExtension(file);
    return extension == ".gp" || extension == ".musicxml" || extension == ".xml";
}

LickList loadLicks(const std::filesystem::path &folder)
{
    LickList list;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec) || it->path().extension() != ".json" || list.licks.size() >= io::maxListItems) {
            continue;
        }
        Result<Lick> lick = loadLick(it->path());
        if (lick) {
            list.licks.push_back(std::move(*lick));
        } else {
            list.errors.push_back(lick.error());
        }
    }
    std::ranges::sort(list.licks, [](const Lick &a, const Lick &b) {
        return std::tie(a.added, a.name, a.id) < std::tie(b.added, b.name, b.id);
    });
    return list;
}

Result<void> saveLick(const std::filesystem::path &folder, const Lick &lick)
{
    if (!project::isUuid(lick.id)) {
        return fail(ErrorCode::WriteFailed, folder.string(), "a lick is saved under a UUID");
    }
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    return io::writeJsonFileAtomic(folder / (lick.id + ".json"), toJson(lick));
}

Result<void> removeLick(const std::filesystem::path &folder, const Lick &lick)
{
    std::error_code ec;
    if (!project::isUuid(lick.id) || !std::filesystem::remove(folder / (lick.id + ".json"), ec) || ec) {
        return fail(ErrorCode::WriteFailed, (folder / (lick.id + ".json")).string(), ec.message());
    }
    std::filesystem::remove(folder / (lick.id + ".json.bak"), ec); // the atomic write's previous copy, if any
    const LickList left = loadLicks(folder);
    const bool shared = std::ranges::any_of(left.licks, [&lick](const Lick &other) {
        return other.file == lick.file;
    });
    // the copy's name is ours (a UUID + extension): only such a name is ever removed from the folder
    const bool ours = lick.file.size() > 36 && project::isUuid(lick.file.substr(0, 36));
    if (!shared && ours) {
        std::filesystem::remove(folder / filesFolder / lick.file, ec);
    }
    return {};
}

Result<std::vector<Lick>> registerLickFile(const std::filesystem::path &folder,
                                           const std::filesystem::path &file,
                                           const std::string &today,
                                           PhraseKind kind)
{
    Result<score::ScoreImport> imported = importScoreFile(file);
    if (!imported) {
        return std::unexpected(imported.error());
    }
    const std::string stem = file.stem().string();
    std::vector<Lick> licks = kind == PhraseKind::Rhythm ? splitPatterns(*imported, stem) : splitLicks(*imported, stem);
    if (licks.empty()) {
        return fail(ErrorCode::FileCorrupt, file.string(), "the file has no notes");
    }
    const Result<std::string> copy = keepCopy(folder, file);
    if (!copy) {
        return std::unexpected(copy.error());
    }
    for (Lick &lick : licks) {
        lick.id = project::newUuidV4();
        lick.source = file.filename().string();
        lick.file = *copy;
        lick.added = today;
        if (Result<void> saved = saveLick(folder, lick); !saved) {
            return std::unexpected(saved.error());
        }
    }
    return licks;
}

} // namespace cc::routine
