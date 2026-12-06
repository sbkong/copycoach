// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// The practice journal: one JSON file per day, missing = empty, empty = removed.
#include "core/routine/journal.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>

using namespace cc;
using namespace cc::routine;

namespace
{

std::filesystem::path tempDir()
{
    const auto dir = std::filesystem::temp_directory_path() / "copycoach-tests" / "journal";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return dir;
}

} // namespace

TEST_CASE("journal: a day's memo and review round-trip through journal/<day>.json")
{
    const auto dir = tempDir();
    const auto path = journalPath(dir, "2026-12-06");
    REQUIRE(path == dir / "journal" / "2026-12-06.json");
    const auto missing = loadJournal(path);
    REQUIRE(missing.has_value());
    REQUIRE(missing->empty());
    const PracticeJournal written{"Fmaj7 → Bm7b5 자리 3도 손가락 늦음. ♩ 60 → 66.",
                                  "5도권 한 바퀴",
                                  "B♭ 자리 7도",
                                  "♩ 66부터"};
    REQUIRE(saveJournal(path, written).has_value());
    const auto read = loadJournal(path);
    REQUIRE(read.has_value());
    REQUIRE(read->memo == written.memo);
    REQUIRE(read->good == written.good);
    REQUIRE(read->bad == written.bad);
    REQUIRE(read->next == written.next);
    // everything cleared: the file goes, so an empty day leaves no trace
    REQUIRE(saveJournal(path, PracticeJournal{}).has_value());
    REQUIRE_FALSE(std::filesystem::exists(path));
}

TEST_CASE("journal: a corrupt file is reported, a newer schema too")
{
    const auto dir = tempDir();
    const auto path = journalPath(dir, "2026-12-07");
    std::filesystem::create_directories(path.parent_path());
    {
        std::ofstream out(path, std::ios::binary);
        out << "{ not json";
    }
    REQUIRE_FALSE(loadJournal(path).has_value());
    {
        std::ofstream out(path, std::ios::binary);
        out << R"({"schema_version": 99, "memo": "x"})";
    }
    const auto tooNew = loadJournal(path);
    REQUIRE_FALSE(tooNew.has_value());
    REQUIRE(tooNew.error().code == ErrorCode::SchemaTooNew);
}
