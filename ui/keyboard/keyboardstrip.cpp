// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/keyboard/keyboardstrip.h"

#include "ui/theme/theme.h"

#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>

#include <algorithm>
#include <array>

namespace cc::ui
{

namespace
{

using theme::Token;

constexpr int whiteKeysPerOctave = 7;
constexpr std::array<int, 12> whiteIndexOfPitchClass{0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6}; // C..B -> white key
constexpr std::array<bool, 12> isBlack{false, true, false, true, false, false, true, false, true, false, true, false};
constexpr qreal blackKeyWidthRatio = 0.58;
constexpr qreal blackKeyHeightRatio = 0.62;
constexpr qreal feltPx = 6.0; // the keybed strip above the keys
constexpr qreal keyBottomPx = 2.0;
constexpr qreal keyRadius = 2.0;
constexpr qreal keybedShadowPx = 7.0; // the felt's shadow falling on the keys
constexpr qreal blackKeyShadowPx = 1.5;
constexpr qreal blackKeyFacePx = 1.5; // the lighter top face around the key body
constexpr qreal blackKeyFaceBottomPx = 4.0;
constexpr qreal markRadius = 6.0;
constexpr qreal markLift = 9.0; // mark centre above the key's bottom
constexpr qreal markOutlinePx = 1.5;
constexpr int octaveNumberPx = 9; // "C4" low on each C key, above the mark
constexpr qreal octaveNumberLift = 20.0;
constexpr int whiteKeyHintPx = 20;
constexpr float feltLineAlpha = 0.35F;
constexpr float keybedShadowAlpha = 0.28F;
constexpr float keyGapAlpha = 0.55F;
constexpr float blackKeyShadowAlpha = 0.3F;

QColor withAlpha(QColor color, float alpha)
{
    color.setAlphaF(alpha);
    return color;
}

bool isBlackPitch(theory::Midi pitch)
{
    return isBlack[static_cast<std::size_t>(theory::wrapPitchClass(pitch))];
}

} // namespace

KeyboardStrip::KeyboardStrip(const Theme &theme, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
{
    // the strip's own height in a column; a pane dragged taller gives longer keys, up to twice (2026-12-11)
    setMinimumHeight(stripHeight);
    setMaximumHeight(2 * stripHeight);
    setAccessibleName(tr("건반 보조 스트립"));
}

void KeyboardStrip::setMarks(std::vector<KeyMark> marks)
{
    m_marks = std::move(marks);
    update();
}

const std::vector<KeyMark> &KeyboardStrip::marks() const
{
    return m_marks;
}

QSize KeyboardStrip::sizeHint() const
{
    return {octaves * whiteKeysPerOctave * whiteKeyHintPx, stripHeight};
}

qreal KeyboardStrip::whiteKeyWidth() const
{
    return static_cast<qreal>(width()) / (octaves * whiteKeysPerOctave);
}

QRectF KeyboardStrip::keyRect(theory::Midi pitch) const
{
    const int offset = pitch - firstPitch;
    const int octave = offset / theory::semitonesPerOctave;
    const auto pc = static_cast<std::size_t>(theory::wrapPitchClass(offset));
    const qreal w = whiteKeyWidth();
    const qreal whiteX = ((octave * whiteKeysPerOctave) + whiteIndexOfPitchClass[pc]) * w;
    const qreal keyHeight = height() - feltPx - keyBottomPx;
    if (isBlack[pc]) {
        const qreal bw = w * blackKeyWidthRatio;
        return {whiteX + w - (bw / 2.0), feltPx, bw, keyHeight * blackKeyHeightRatio};
    }
    return {whiteX, feltPx, w, keyHeight};
}

/// Felt, ivory keys, the felt's shadow, ebony keys, numbers, marks: back to front as on the instrument.
void KeyboardStrip::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), m_theme->color(Token::BackgroundContentColor));
    painter.fillRect(QRectF(0.0, 0.0, width(), feltPx), m_theme->color(Token::KeyboardFeltColor));
    painter.fillRect(QRectF(0.0, feltPx - 1.0, width(), 1.0),
                     withAlpha(m_theme->color(Token::LabelInkDarkColor), feltLineAlpha));
    paintWhiteKeys(painter);
    QLinearGradient keybed(0.0, feltPx, 0.0, feltPx + keybedShadowPx);
    keybed.setColorAt(0.0, withAlpha(m_theme->color(Token::LabelInkDarkColor), keybedShadowAlpha));
    keybed.setColorAt(1.0, withAlpha(m_theme->color(Token::LabelInkDarkColor), 0.0F));
    painter.fillRect(QRectF(0.0, feltPx, width(), keybedShadowPx), keybed);
    paintBlackKeys(painter);
    paintOctaveNumbers(painter);
    paintMarks(painter);
}

/// Ivory: a shadow at the top edge, a highlight towards the lip, the gap line on the right.
void KeyboardStrip::paintWhiteKeys(QPainter &painter) const
{
    const QRectF first = keyRect(firstPitch);
    QLinearGradient ivory(0.0, first.top(), 0.0, first.bottom());
    ivory.setColorAt(0.0, m_theme->color(Token::KeyboardWhiteKeyShadowColor));
    ivory.setColorAt(0.08, m_theme->color(Token::KeyboardWhiteKeyColor));
    ivory.setColorAt(0.7, m_theme->color(Token::KeyboardWhiteKeyHighlightColor));
    ivory.setColorAt(0.93, m_theme->color(Token::KeyboardWhiteKeyColor));
    ivory.setColorAt(1.0, m_theme->color(Token::KeyboardWhiteKeyShadowColor));
    painter.setPen(Qt::NoPen);
    const QColor gap = withAlpha(m_theme->color(Token::KeyboardKeyOutlineColor), keyGapAlpha);
    const int count = octaves * theory::semitonesPerOctave;
    for (int i = 0; i < count; ++i) {
        if (isBlackPitch(firstPitch + i)) {
            continue;
        }
        const QRectF key = keyRect(firstPitch + i);
        painter.setBrush(ivory);
        painter.drawRoundedRect(key, keyRadius, keyRadius);
        painter.fillRect(QRectF(key.right() - 1.0, key.top(), 1.0, key.height()), gap);
    }
}

/// Ebony: a soft shadow on the ivory, a lighter top face, the darker body with its front edge.
void KeyboardStrip::paintBlackKeys(QPainter &painter) const
{
    painter.setPen(Qt::NoPen);
    const QColor shadow = withAlpha(m_theme->color(Token::LabelInkDarkColor), blackKeyShadowAlpha);
    const int count = octaves * theory::semitonesPerOctave;
    for (int i = 0; i < count; ++i) {
        if (!isBlackPitch(firstPitch + i)) {
            continue;
        }
        const QRectF key = keyRect(firstPitch + i);
        painter.setBrush(shadow);
        painter.drawRoundedRect(key.adjusted(-blackKeyShadowPx, 0.0, blackKeyShadowPx, 2 * blackKeyShadowPx),
                                keyRadius,
                                keyRadius);
        QLinearGradient face(key.left(), 0.0, key.right(), 0.0);
        face.setColorAt(0.0, m_theme->color(Token::KeyboardBlackKeyHighlightColor));
        face.setColorAt(0.5, m_theme->color(Token::KeyboardBlackKeyColor));
        face.setColorAt(1.0, m_theme->color(Token::KeyboardBlackKeyHighlightColor));
        painter.setBrush(face);
        painter.drawRoundedRect(key, keyRadius * 0.75, keyRadius * 0.75);
        QLinearGradient body(0.0, key.top(), 0.0, key.bottom());
        body.setColorAt(0.0, m_theme->color(Token::KeyboardBlackKeyColor));
        body.setColorAt(0.85, m_theme->color(Token::KeyboardBlackKeyShadowColor));
        body.setColorAt(1.0, m_theme->color(Token::KeyboardBlackKeyShadowColor));
        painter.setBrush(body);
        painter.drawRoundedRect(key.adjusted(blackKeyFacePx, 0.0, -blackKeyFacePx, -blackKeyFaceBottomPx),
                                keyRadius * 0.5,
                                keyRadius * 0.5);
    }
}

/// Scientific pitch numbers on the C keys (C4 = middle C), low on the key above the mark.
void KeyboardStrip::paintOctaveNumbers(QPainter &painter) const
{
    QFont font = m_theme->font(theme::TypeStyle::Caption);
    font.setPixelSize(octaveNumberPx);
    painter.setFont(font);
    painter.setPen(m_theme->color(Token::KeyboardInkColor));
    for (int octave = 0; octave < octaves; ++octave) {
        const theory::Midi c = firstPitch + (octave * theory::semitonesPerOctave);
        const QRectF key = keyRect(c);
        const QRectF line(key.left(),
                          key.bottom() - octaveNumberLift - octaveNumberPx,
                          key.width(),
                          octaveNumberPx + 3.0);
        const int number = (c / theory::semitonesPerOctave) - 1;
        painter.drawText(line, Qt::AlignHCenter | Qt::AlignTop, QStringLiteral("C%1").arg(number));
    }
}

/// The mark's fill and outline: the colour set follows the key, the outline the key's highlight. An avoid note is
/// black whatever its colour, and on an ebony key takes a light ring so it still shows (user 2026-12-10).
void KeyboardStrip::setMarkPaint(QPainter &painter, const KeyMark &mark, bool black) const
{
    QColor fill = m_theme->onBoard(mark.color, black);
    if (mark.override.isValid()) {
        fill = mark.override; // a custom per-degree colour
    }
    QColor ring = m_theme->color(black ? Token::KeyboardBlackKeyHighlightColor : Token::KeyboardWhiteKeyHighlightColor);
    if (mark.avoid) {
        fill = QColor(Qt::black);
        ring = black ? m_theme->color(Token::LabelInkLightColor) : ring;
    }
    if (mark.lit) {
        ring = QColor(Qt::black);
        fill = m_theme->color(Token::LabelInkLightColor);
    }
    const bool preview = mark.shape == DotShape::Dashed || mark.shape == DotShape::DashedDiamond;
    if (!preview) {
        painter.setPen(QPen(ring, markOutlinePx));
        painter.setBrush(fill);
        return;
    }
    // a scale note not sounding now, or the next chord: a hollow dashed mark (as on the fretboard); an avoid mark
    // keeps its black fill under the dashed ring
    painter.setPen(QPen(mark.avoid ? ring : fill, markOutlinePx, Qt::DashLine));
    painter.setBrush(mark.avoid ? QBrush(fill) : QBrush(Qt::NoBrush));
}

/// A dot (or diamond) on the key face.
void KeyboardStrip::paintMarks(QPainter &painter) const
{
    const int count = octaves * theory::semitonesPerOctave;
    for (const KeyMark &mark : m_marks) {
        if (mark.pitch < firstPitch || mark.pitch >= firstPitch + count) {
            continue;
        }
        const QRectF key = keyRect(mark.pitch);
        const QPointF center(key.center().x(), key.bottom() - markLift);
        setMarkPaint(painter, mark, isBlackPitch(mark.pitch));
        if (mark.shape == DotShape::Diamond || mark.shape == DotShape::DashedDiamond) {
            painter.save();
            painter.translate(center);
            painter.rotate(45.0);
            painter.drawRect(QRectF(-markRadius * 0.8, -markRadius * 0.8, markRadius * 1.6, markRadius * 1.6));
            painter.restore();
        } else {
            painter.drawEllipse(center, markRadius, markRadius);
        }
    }
}

theory::Midi KeyboardStrip::pitchAt(QPointF point) const
{
    const int count = octaves * theory::semitonesPerOctave;
    for (int i = 0; i < count; ++i) { // black keys sit on top: test them first
        const theory::Midi pitch = firstPitch + i;
        if (isBlackPitch(pitch) && keyRect(pitch).contains(point)) {
            return pitch;
        }
    }
    for (int i = 0; i < count; ++i) {
        const theory::Midi pitch = firstPitch + i;
        if (!isBlackPitch(pitch) && keyRect(pitch).contains(point)) {
            return pitch;
        }
    }
    return -1;
}

void KeyboardStrip::mousePressEvent(QMouseEvent *event)
{
    const theory::Midi pitch = pitchAt(event->position());
    if (pitch >= 0) {
        emit pitchClicked(pitch);
    }
}

} // namespace cc::ui
