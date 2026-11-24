// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/copy/beatgrid.h"

#include "core/theory/constants.h"

#include <algorithm>

namespace cc::ui
{

namespace
{
constexpr double secondsPerMinute = 60.0;
}

std::size_t measuresNeeded(const model::Score &score, std::span<const double> downbeats)
{
    return downbeats.size() > score.measures.size() ? downbeats.size() - score.measures.size() : 0;
}

std::vector<model::SyncPoint> syncPointsFromDownbeats(const model::Score &score, std::span<const double> downbeats)
{
    const std::size_t count = std::min(downbeats.size(), score.measures.size());
    std::vector<model::SyncPoint> points;
    points.reserve(count);
    for (std::size_t k = 0; k < count; ++k) {
        points.push_back(model::SyncPoint{score.measureStartTick(k), downbeats[k]});
    }
    return points;
}

std::optional<double> medianBarTempo(std::span<const model::SyncPoint> points)
{
    std::vector<double> tempos;
    for (std::size_t i = 1; i < points.size(); ++i) {
        const double quarters =
            static_cast<double>(points[i].tick - points[i - 1].tick) / static_cast<double>(theory::ticksPerQuarter);
        const double seconds = points[i].seconds - points[i - 1].seconds;
        if (quarters > 0.0 && seconds > 0.0) {
            tempos.push_back(quarters * secondsPerMinute / seconds);
        }
    }
    if (tempos.empty()) {
        return std::nullopt;
    }
    const auto middle = tempos.begin() + static_cast<std::ptrdiff_t>(tempos.size() / 2);
    std::ranges::nth_element(tempos, middle);
    return *middle;
}

} // namespace cc::ui
