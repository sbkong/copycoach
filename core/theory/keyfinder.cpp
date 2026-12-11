// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/theory/keyfinder.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace cc::theory
{

namespace
{

// Krumhansl-Kessler probe-tone profiles (Krumhansl 1990, table 2.1), index 0 = the tonic.
constexpr std::array<double, 12> majorProfile{6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88};
constexpr std::array<double, 12> minorProfile{6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17};

double correlation(const std::array<double, 12> &weights, const std::array<double, 12> &profile, int tonic)
{
    const double meanW = std::accumulate(weights.begin(), weights.end(), 0.0) / 12.0;
    const double meanP = std::accumulate(profile.begin(), profile.end(), 0.0) / 12.0;
    double num = 0.0;
    double dw = 0.0;
    double dp = 0.0;
    for (int i = 0; i < 12; ++i) {
        const double w = weights[static_cast<std::size_t>(wrapPitchClass(tonic + i))] - meanW;
        const double p = profile[static_cast<std::size_t>(i)] - meanP;
        num += w * p;
        dw += w * w;
        dp += p * p;
    }
    return dw > 0.0 && dp > 0.0 ? num / std::sqrt(dw * dp) : 0.0;
}

/// The best and the runner-up so far among the 24 keys.
struct KeyRace {
    double best = -2.0;
    double second = -2.0;
    int tonic = 0;
    bool minor = false;

    void offer(double r, int candidateTonic, bool candidateMinor)
    {
        if (r > best) {
            second = best;
            best = r;
            tonic = candidateTonic;
            minor = candidateMinor;
        } else if (r > second) {
            second = r;
        }
    }
};

} // namespace

KeyEstimate estimateKey(const std::array<double, 12> &weights)
{
    KeyRace race;
    for (int tonic = 0; tonic < 12; ++tonic) {
        race.offer(correlation(weights, majorProfile, tonic), tonic, false);
        race.offer(correlation(weights, minorProfile, tonic), tonic, true);
    }
    return KeyEstimate{static_cast<PitchClass>(race.tonic),
                       race.minor,
                       std::max(0.0, race.best),
                       std::max(0.0, race.best - race.second)};
}

} // namespace cc::theory
