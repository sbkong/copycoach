// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// Predicted downbeats -> sync points (copy-spec.md section 4): one per bar, extra downbeats need extra bars.
#include "core/model/scorebuilder.h"
#include "ui/copy/beatgrid.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <optional>
#include <span>
#include <vector>

using namespace cc;
using namespace cc::ui;

namespace
{

model::Score bars(std::size_t count)
{
    model::IdGenerator ids = model::IdGenerator::seeded(7);
    model::ScoreSpec spec;
    spec.measures.assign(count, model::MeasureSpec{{{model::Dur::Whole, {{1, 3}}}}});
    return model::buildScore(spec, ids);
}

} // namespace

TEST_CASE("beatgrid: downbeat k pins the start of measure k, the rest ask for more bars")
{
    const model::Score score = bars(2);
    const std::array<double, 4> downbeats{0.5, 2.5, 4.5, 6.5};
    REQUIRE(measuresNeeded(score, downbeats) == 2);
    const std::vector<model::SyncPoint> points = syncPointsFromDownbeats(score, downbeats);
    REQUIRE(points.size() == 2);
    CHECK(points[0].tick == 0);
    CHECK(points[0].seconds == 0.5);
    CHECK(points[1].tick == score.measureStartTick(1));
    CHECK(points[1].seconds == 2.5);
    CHECK(measuresNeeded(bars(8), downbeats) == 0);
}

TEST_CASE("beatgrid: the pins' median tempo ignores a few odd bars")
{
    // 4/4 bars of 3840 ticks every 3.34 s (71.9 BPM), one half-length bar as a rubato intro leaves them
    constexpr model::Tick barTicks = 3840;
    const std::array<double, 6> seconds{0.0, 1.67, 5.01, 8.35, 11.69, 15.03};
    std::vector<model::SyncPoint> points;
    points.reserve(seconds.size());
    for (std::size_t k = 0; k < seconds.size(); ++k) {
        points.push_back(model::SyncPoint{static_cast<model::Tick>(k) * barTicks, seconds[k]});
    }
    const std::optional<double> bpm = medianBarTempo(points);
    CHECK(std::round(bpm.value_or(0.0)) == 72.0);
    CHECK_FALSE(medianBarTempo(std::span<const model::SyncPoint>(points.data(), 1)));
}
