// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/theory/pitch.h"

#include <array>

// Which of the 24 keys a set of pitch-class weights sounds like: the Krumhansl-Kessler probe-tone profiles
// (Krumhansl 1990, table 2.1) correlated with the weights in every transposition. Two users: the audio key
// prediction (core/predict/keycents, weights = spectral peaks) and a lick read from a file (core/routine/lick,
// weights = note lengths; docs/features/lick.md section 5).
namespace cc::theory
{

struct KeyEstimate {
    PitchClass tonic = 0;
    bool minor = false;
    double correlation = 0.0; // of the best key, -1 .. 1
    double margin = 0.0; // how far ahead of the runner-up
};

/// Index = pitch class (0 = C). All-zero weights give C major with correlation 0.
KeyEstimate estimateKey(const std::array<double, 12> &weights);

} // namespace cc::theory
