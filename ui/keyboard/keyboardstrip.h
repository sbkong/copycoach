// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/theory/constants.h"
#include "core/theory/pitch.h"
#include "generated/tokens.h"
#include "ui/fretboard/fretboardview.h"

#include <QColor>
#include <QWidget>

#include <vector>

// Keyboard helper strip below the fretboard (ia.md section 2, components.md section 2.3): five fixed octaves
// C2..B6 (the guitar's range, user 2026-11-27: more keys, thinner, octave numbers), the fretboard's notes
// marked in the same shape, in pitch order. Painted as a real keyboard (user 2026-12-02, concept A "책상 위
// 악기"): ivory and ebony keys with a lip and a shadow, red felt at the keybed; the mark colour follows the
// key like the fretboard dots follow the wood. Click = sound.
namespace cc::ui
{

class Theme;

struct KeyMark {
    theory::Midi pitch = 60;
    theme::Token color = theme::Token::DegreeRootColor; // resolved on the key: toned set on ivory, originals on ebony
    DotShape shape = DotShape::Circle;
    bool avoid = false; // a modal avoid note: drawn black instead of the token colour (view.avoid-notes)
    QColor override{}; // a user per-degree colour (view.degree-colors): used as-is when valid, else the token
    bool lit = false; // the avoid note sounding now: a light mark with a dark ring, so the place shows among black ones
};

class KeyboardStrip final : public QWidget
{
    Q_OBJECT
public:
    static constexpr int octaves = 5;
    static constexpr int stripHeight = 70;
    static constexpr theory::Midi firstPitch = theory::middleC - (2 * theory::semitonesPerOctave); // C2

    explicit KeyboardStrip(const Theme &theme, QWidget *parent = nullptr);

    /// Marks to show (those outside C2..B6 are skipped).
    void setMarks(std::vector<KeyMark> marks);
    [[nodiscard]] const std::vector<KeyMark> &marks() const;
    [[nodiscard]] QSize sizeHint() const override;

signals:
    void pitchClicked(int midi);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    [[nodiscard]] qreal whiteKeyWidth() const;
    [[nodiscard]] QRectF keyRect(theory::Midi pitch) const;
    [[nodiscard]] theory::Midi pitchAt(QPointF point) const;

    void paintWhiteKeys(QPainter &painter) const;
    void paintBlackKeys(QPainter &painter) const;
    void paintOctaveNumbers(QPainter &painter) const;
    void paintMarks(QPainter &painter) const;
    void setMarkPaint(QPainter &painter, const KeyMark &mark, bool black) const;

    const Theme *m_theme;
    std::vector<KeyMark> m_marks;
};

} // namespace cc::ui
