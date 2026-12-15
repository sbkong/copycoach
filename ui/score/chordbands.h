// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/model/score.h"

#include <QColor>
#include <QRectF>

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

// The chord-name row of a score as a lane of colour (user 2026-12-15, option 2): behind each chord name a band in
// the colour given for that chord, running until the next chord of the bar or to the bar's end, so the eye reads
// where the harmony changes and for how long each chord holds. The notes are not touched. The caller says what a
// colour means; the routine gives the chord's function (tonic, non-tonic, secondary dominant).
namespace cc::ui
{

struct ChordBand {
    QRectF rect; // in the coordinates `rectFor` answers in
    QColor color; // opaque; the painter thins it
};

/// Chord id -> colour. A chord without an entry gets no band but still ends the band before it.
using ChordColors = std::map<std::string, QColor>;

/// Where the bands go. `rectFor` answers an engraved element's rectangle by its xml:id ("h-<chord id>",
/// "m-<measure id>"), or nullopt when it is not drawn. Bands that stand in one row of the page come out with one
/// top and one height.
std::vector<ChordBand> layoutChordBands(const model::Score &score,
                                        const ChordColors &colors,
                                        const std::function<std::optional<QRectF>(const std::string &)> &rectFor);

} // namespace cc::ui
