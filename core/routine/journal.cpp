// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/routine/journal.h"

#include "core/io/jsonfile.h"

#include <nlohmann/json.hpp>

#include <system_error>

namespace cc::routine
{

bool PracticeJournal::empty() const
{
    return memo.empty() && good.empty() && bad.empty() && next.empty();
}

std::filesystem::path journalPath(const std::filesystem::path &dir, const std::string &day)
{
    return dir / "journal" / (day + ".json");
}

Result<PracticeJournal> loadJournal(const std::filesystem::path &path)
{
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        return PracticeJournal{};
    }
    auto document = io::readJsonFile(path);
    if (!document) {
        return std::unexpected(document.error());
    }
    const auto version = io::schemaVersionOf(*document, journalSchemaVersion, path);
    if (!version) {
        return std::unexpected(version.error());
    }
    const nlohmann::json &doc = *document;
    PracticeJournal journal;
    journal.memo = doc.value("memo", std::string());
    const nlohmann::json review = doc.value("review", nlohmann::json::object());
    journal.good = review.value("good", std::string());
    journal.bad = review.value("bad", std::string());
    journal.next = review.value("next", std::string());
    return journal;
}

Result<void> saveJournal(const std::filesystem::path &path, const PracticeJournal &journal)
{
    std::error_code ec;
    if (journal.empty()) {
        std::filesystem::remove(path, ec); // nothing written is nothing kept; a missing file is fine
        return {};
    }
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec) {
        return fail(ErrorCode::WriteFailed, path.string(), ec.message());
    }
    const nlohmann::json document{
        {"schema_version", journalSchemaVersion},
        {"memo", journal.memo},
        {"review", {{"good", journal.good}, {"bad", journal.bad}, {"next", journal.next}}},
    };
    return io::writeJsonFileAtomic(path, document);
}

} // namespace cc::routine
