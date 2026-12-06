// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/error.h"

#include <filesystem>
#include <string>

// The practice journal (user 2026-12-05, 오늘 할 것 아래: how musicians keep a practice log). One file per local
// day, journal/<yyyy-mm-dd>.json in the app data folder: a memo written while practising (the problem and what
// was done about it), and the review afterwards (what went well, what did not, what to do next time). The
// fields follow the practice-log forms cited in docs/ui/design-review-2026-11-29.md section 3i; nothing here is
// a metric, so it stays out of stats.db.
namespace cc::routine
{

struct PracticeJournal {
    std::string memo; // 연습 중
    std::string good; // 총평: 잘된 것
    std::string bad; // 총평: 아쉬운 것
    std::string next; // 총평: 다음에

    [[nodiscard]] bool empty() const;
};

constexpr int journalSchemaVersion = 1;

/// journal/<day>.json under `dir`; `day` is the local date as yyyy-mm-dd.
[[nodiscard]] std::filesystem::path journalPath(const std::filesystem::path &dir, const std::string &day);
/// A missing file is an empty journal, not an error; a corrupt one is reported.
[[nodiscard]] Result<PracticeJournal> loadJournal(const std::filesystem::path &path);
/// Writes atomically, creating the folder; an empty journal removes the file instead.
[[nodiscard]] Result<void> saveJournal(const std::filesystem::path &path, const PracticeJournal &journal);

} // namespace cc::routine
