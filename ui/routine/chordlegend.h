// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "generated/tokens.h"

#include <QString>
#include <QWidget>

#include <vector>

// The key to the colour behind the chord names of the routine score (user 2026-12-15 "범례 달아줘 작게"): a
// swatch and a word per function, in the caption size, at the right under the score.
namespace cc::ui
{

class Theme;

class ChordLegend final : public QWidget
{
    Q_OBJECT
public:
    struct Entry {
        theme::Token color;
        QString name;
    };

    explicit ChordLegend(const Theme &theme, QWidget *parent = nullptr);

    void setEntries(std::vector<Entry> entries);
    [[nodiscard]] const std::vector<Entry> &entries() const;
    [[nodiscard]] QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    const Theme *m_theme;
    std::vector<Entry> m_entries;
};

} // namespace cc::ui
