// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/fretboard/fretboardview.h"

#include "ui/theme/theme.h"

#include <QImage>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>

#include <algorithm>
#include <array>
#include <cmath>

namespace cc::ui
{

namespace
{

using theme::Token;

constexpr int fretCount = FretboardView::lastFret - FretboardView::firstFret + 1;
constexpr std::array<int, 9> markerFrets{3, 5, 7, 9, 12, 15, 17, 19, 21};
constexpr int doubleMarkerFret = 12;
constexpr qreal normalDotPx = 24.0; // ia.md section 2: dot sizes 24 / 44, labels 12 / 18; the dot is scaled
constexpr qreal largeDotPx = 44.0; // between the two from the room the widget gets (user 2026-11-29)
constexpr qreal normalLabelPx = 12.0;
constexpr qreal largeLabelPx = 18.0;
constexpr qreal dotPerFret = 0.7; // a dot takes at most this much of an average fret cell
constexpr qreal captionPx = 20.0; // caption line above the fret numbers
constexpr qreal numbersPx = 16.0; // fret number row
constexpr qreal numberGap = 4.0; // between the numbers and the top string's dots (they overlapped, 2026-11-24)
constexpr qreal maxGapPerDot = 2.2; // strings at most this many dot diameters apart (user 2026-11-24: a taller
                                    // panel spread them until the form was hard to read); the rest is centred
constexpr qreal nextRingGap = 4.0; // between a dot and the dashed "next slot too" ring around it
constexpr qreal dashedPen = 1.5;
constexpr qreal previewPen = 2.5; // next-chord preview, in its colour: thicker than a grey hint (2026-11-29)
constexpr qreal lightnessForDarkInk = 0.6;
constexpr qreal faintDotScale = 0.62; // whole-progression view (mockup C): other slots' dots, lines, names
constexpr float faintAlpha = 0.5F; // QColor::setAlphaF takes a float
constexpr float faintLabelAlpha = 0.7F;
constexpr float lineAlpha = 0.35F;
constexpr qreal nameRowPx = 16.0;
constexpr qreal nameGap = 18.0; // between the lowest string's dots and the first name row

// ---- the fingerboard (user 2026-11-30 "실제 기타 프렛처럼"; mockup routine-design-flow.html #flow4..#flow6) ----
constexpr qreal semitonesPerOctave = 12.0; // 12-TET: wire n sits at scale * (1 - 2^(-(n-1)/12))
constexpr qreal openColumnShare = 0.75; // the open-string column left of the nut, in average cells
constexpr qreal boardMargin = 0.55; // board edge beyond the outer strings, in string gaps
constexpr qreal boardRadius = 3.0;
constexpr qreal openInset = 6.0; // the open column is a little shorter than the board
constexpr qreal bindingPx = 3.0; // cream binding along both edges
constexpr qreal nutPx = 8.0; // bone nut
constexpr qreal wirePx = 6.0; // nickel-silver fret wire, a rounded crown
constexpr qreal wireShadowPx = 3.0;
constexpr qreal shadowShift = 1.5; // strings and wires cast a shadow down / to the right
constexpr qreal nutShadowShift = 2.0;
constexpr qreal thinStringPx = 1.0; // .011 plain 1st … .050 wound 6th at this scale
constexpr qreal thickStringPx = 4.0;
constexpr int firstWoundString = 3; // flatwound jazz sets wind the 3rd
constexpr qreal inlayMinPx = 5.0;
constexpr qreal inlayPerGap = 0.085; // pearl dot radius in string gaps (0.13 read like a finger dot, 2026-12-02)
constexpr float sheenTopAlpha = 0.10F; // polish: light at the top edge, shade at the bottom
constexpr float sheenBottomAlpha = 0.18F;
constexpr float wireShadowAlpha = 0.35F;
constexpr float nutShadowAlpha = 0.40F;
constexpr float stringShadowAlpha = 0.45F;
constexpr float inlayOutlineAlpha = 0.35F;
constexpr int grainFlat = 128; // grain map value with no grain; below = dark grain, above = light grain
constexpr int grainMax = 255;
constexpr float grainLightShare = 0.2F; // the light streaks at this share of the grain colour's alpha (user
                                        // 2026-11-30 "중간": 0.6 with full alpha read as too much)

/// Label ink for a dot: dark text on light fills, light text on dark ones (token fretboard-dot-label-color is
/// declared `on_color(dot fill)` in the theme, i.e. computed here).
QColor inkFor(const QColor &fill, const Theme &theme)
{
    return fill.lightnessF() > lightnessForDarkInk ? theme.color(Token::LabelInkDarkColor)
                                                   : theme.color(Token::LabelInkLightColor);
}

QColor withAlpha(QColor color, float alpha)
{
    color.setAlphaF(alpha);
    return color;
}

/// 12 px labels on 24 px dots, 18 px on 44 px, straight in between.
int labelPxFor(qreal radius)
{
    const qreal t = ((radius * 2.0) - normalDotPx) / (largeDotPx - normalDotPx);
    return static_cast<int>(std::lround(normalLabelPx + (t * (largeLabelPx - normalLabelPx))));
}

/// The grain map of a wood: the luminance detail of a real wood photo (ui/wood/*.png, Poly Haven CC0), 8-bit,
/// grainFlat where the surface is plain. The colour is not in the file: the material tokens supply it.
QImage grainMap(Wood wood)
{
    switch (wood) {
    case Wood::Rosewood:
        return QImage(QStringLiteral(":/wood/rosewood.png"));
    case Wood::Maple:
        return QImage(QStringLiteral(":/wood/maple.png"));
    case Wood::Ebony:
        break;
    }
    return QImage(QStringLiteral(":/wood/ebony.png"));
}

/// One grain pixel: the dark grain colour where the map is below flat, the light ink where it is above, each with
/// its alpha scaled by the distance from flat.
QColor grainPixel(int value, const QColor &grain, const QColor &light)
{
    if (value < grainFlat) {
        return withAlpha(grain, grain.alphaF() * static_cast<float>(grainFlat - value) / grainFlat);
    }
    const float share = grain.alphaF() * grainLightShare;
    return withAlpha(light, share * static_cast<float>(value - grainFlat) / (grainMax - grainFlat));
}

/// The grain tile: the map coloured for this wood. Stretched over the board when painted, so it is not tiled.
QImage makeGrain(Wood wood, const QColor &grain, const QColor &light)
{
    const QImage map = grainMap(wood);
    QImage image(map.size(), QImage::Format_ARGB32);
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            image.setPixelColor(x, y, grainPixel(qGray(map.pixel(x, y)), grain, light));
        }
    }
    return image;
}

/// Plain strings are bright steel; wound ones a duller, warmer metal. Gauge grows from the 1st to the last.
qreal stringWidth(int string, int strings)
{
    const qreal t = strings > 1 ? static_cast<qreal>(string - 1) / (strings - 1) : 0.0;
    return thinStringPx + (t * (thickStringPx - thinStringPx));
}

} // namespace

qreal FretboardView::Geometry::fretX(int fret) const
{
    const auto index = static_cast<std::size_t>(fret - FretboardView::firstFret);
    return (wires[index] + wires[index + 1]) / 2.0;
}

qreal FretboardView::Geometry::stringY(int string) const
{
    return top + (static_cast<qreal>(string - 1) * stringGap);
}

/// The board stops under the fret numbers; otherwise it reaches a bit past the outer strings.
qreal FretboardView::Geometry::boardTop() const
{
    return std::max(stringY(1) - (stringGap * boardMargin), top - radius - 2.0);
}

qreal FretboardView::Geometry::boardBottom(int strings) const
{
    return stringY(strings) + (stringY(1) - boardTop());
}

Wood woodNamed(const QString &settingValue)
{
    if (settingValue == QStringLiteral("rosewood")) {
        return Wood::Rosewood;
    }
    if (settingValue == QStringLiteral("maple")) {
        return Wood::Maple;
    }
    return Wood::Ebony;
}

FretboardView::FretboardView(const Theme &theme, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
{
    setFocusPolicy(Qt::NoFocus); // click = sound only, no keyboard use; the focus frame a click drew around the
                                 // board looked like a selection (user 2026-11-27)
    setAccessibleName(tr("지판"));
    setMinimumHeight(minimumSizeHint().height());
    connect(&theme, &Theme::changed, this, [this] { // the cached board holds theme colours; drop it on a switch
        m_grainWood.reset();
        m_boardCacheWood.reset();
        update();
    });
}

void FretboardView::setScene(FretboardScene scene)
{
    m_scene = std::move(scene);
    update();
}

const FretboardScene &FretboardView::scene() const
{
    return m_scene;
}

void FretboardView::setStringCount(int count)
{
    m_strings = std::clamp(count, theory::minStrings, theory::maxStrings);
    update();
}

void FretboardView::setWood(Wood wood)
{
    m_wood = wood;
    update();
}

Wood FretboardView::wood() const
{
    return m_wood;
}

bool FretboardView::isDarkWood(Wood wood)
{
    return wood != Wood::Maple;
}

QSize FretboardView::sizeHint() const
{
    return {fretCount * 40,
            static_cast<int>(6 * normalDotPx) + (2 * m_theme->spacing(theme::Spacing::SurfaceEdge)) + 40};
}

QSize FretboardView::minimumSizeHint() const
{
    const int gap = m_theme->spacing(theme::Spacing::TargetMin); // one click target per string (WCAG 2.5.8)
    return {fretCount * 16, (m_strings * gap) + (2 * m_theme->spacing(theme::Spacing::SurfaceEdge)) + 32};
}

/// The dot is as big as the room allows between 24 and 44 px: the column under the caption and numbers must
/// hold every string at the maximum gap, and a dot must not fill an average fret cell. The wires sit where a
/// real neck has them (12-TET from the nut, the 22nd fret at the right edge), so the first cells are wide and
/// the last narrow; the shell and triad modules live below the 12th fret where a 44 px dot still fits.
FretboardView::Geometry FretboardView::geometry() const
{
    const qreal edge = m_theme->spacing(theme::Spacing::SurfaceEdge);
    const qreal left = edge + 24.0; // room for string names
    const qreal caption = m_scene.caption.isEmpty() ? 0.0 : captionPx; // the head row names the chords now
    const qreal headroom = edge + caption + numbersPx + numberGap; // caption, numbers, then the dots
    const qreal fretWidth = (width() - left - edge) / fretCount;
    const qreal column = height() - headroom - edge - namesHeight();
    const qreal rows = ((m_strings - 1) * maxGapPerDot) + 1.0; // dot diameters a fully spread board takes
    const qreal radius = std::clamp(std::min(column / rows, fretWidth * dotPerFret), normalDotPx, largeDotPx) / 2.0;
    const qreal top = headroom + radius;
    const qreal room = height() - top - edge - radius - namesHeight(); // the last string's dots need room too
    const qreal stringGap = std::min(room / std::max(1, m_strings - 1), maxGapPerDot * 2.0 * radius);
    const qreal boardTop = top + ((room - (stringGap * (m_strings - 1))) / 2.0);
    Geometry g{left, boardTop, fretWidth, stringGap, radius, {}};
    const qreal nut = left + (openColumnShare * fretWidth);
    const qreal right = left + (fretCount * fretWidth);
    const qreal scale = (right - nut) / (1.0 - std::pow(2.0, -static_cast<qreal>(lastFret) / semitonesPerOctave));
    g.wires[0] = left;
    for (std::size_t n = 1; n < g.wires.size(); ++n) {
        g.wires[n] = nut + (scale * (1.0 - std::pow(2.0, -static_cast<qreal>(n - 1) / semitonesPerOctave)));
    }
    return g;
}

void FretboardView::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const Geometry g = geometry();
    painter.drawPixmap(0, 0, boardTile(g)); // the cached wood, frets and strings; only the dots are drawn fresh
    paintLines(painter, g);
    paintDots(painter, g);
    paintNames(painter, g);
    paintCaption(painter, g);
}

/// The static board rendered once per wood and size: the grain scaling and the strings cost too much to redo on
/// every per-slot repaint during playback (user 2026-12-07: that stalled the playhead each measure).
const QPixmap &FretboardView::boardTile(const Geometry &g) const
{
    const std::array<qreal, 3> rows{g.top, g.stringGap, g.radius};
    if (m_boardCacheWood != m_wood || m_boardCacheSize != size() || m_boardCacheRows != rows) {
        const qreal dpr = devicePixelRatioF();
        m_boardCache = QPixmap(size() * dpr);
        m_boardCache.setDevicePixelRatio(dpr);
        m_boardCache.fill(m_theme->color(Token::BackgroundContentColor));
        QPainter into(&m_boardCache);
        into.setRenderHint(QPainter::Antialiasing);
        paintBoard(into, g);
        m_boardCacheWood = m_wood;
        m_boardCacheSize = size();
        m_boardCacheRows = rows;
    }
    return m_boardCache;
}

QColor FretboardView::woodColor(WoodPart part) const
{
    constexpr std::array<std::array<Token, 3>, 3> tokens{{
        {Token::FretboardEbonyColor, Token::FretboardEbonyShadeColor, Token::FretboardEbonyGrainColor},
        {Token::FretboardRosewoodColor, Token::FretboardRosewoodShadeColor, Token::FretboardRosewoodGrainColor},
        {Token::FretboardMapleColor, Token::FretboardMapleShadeColor, Token::FretboardMapleGrainColor},
    }};
    return m_theme->color(tokens[static_cast<std::size_t>(m_wood)][static_cast<std::size_t>(part)]);
}

const QPixmap &FretboardView::grainTile() const
{
    if (m_grainWood != m_wood) {
        m_grain = QPixmap::fromImage(
            makeGrain(m_wood, woodColor(WoodPart::Grain), m_theme->color(Token::LabelInkLightColor)));
        m_grainWood = m_wood;
    }
    return m_grain;
}

/// Open column, wood, inlays, nut and wires, strings, numbers: back to front as on the instrument.
void FretboardView::paintBoard(QPainter &painter, const Geometry &g) const
{
    const QRectF board(g.wires[1], g.boardTop(), g.wires.back() - g.wires[1], g.boardBottom(m_strings) - g.boardTop());
    painter.setPen(Qt::NoPen);
    painter.setBrush(m_theme->color(Token::BackgroundInlineColor));
    const QRectF open(g.left, board.top() + openInset, g.wires[1] - g.left, board.height() - (2.0 * openInset));
    painter.drawRoundedRect(open, boardRadius, boardRadius);
    paintWood(painter, board);
    paintInlays(painter, g);
    paintWires(painter, g, board);
    paintStrings(painter, g);
    paintNumbers(painter, g);
}

/// The caption (top-left, e.g. "Cmaj7 → Fmaj7") is drawn fresh, not cached with the board: it is part of the
/// scene, which changes per slot. It is empty since 2026-11-29 (the head row names the chords).
void FretboardView::paintCaption(QPainter &painter, const Geometry &g) const
{
    if (m_scene.caption.isEmpty()) {
        return;
    }
    painter.setFont(m_theme->font(theme::TypeStyle::BodyStrong));
    painter.setPen(m_theme->color(Token::AccentColorDefault));
    painter.drawText(QPointF(g.left, g.top - g.radius - numberGap - numbersPx - 6.0), m_scene.caption);
}

/// The wood: its colour shading to the darker tone at the bottom, the real grain stretched over it, a polish
/// sheen, and cream binding along both edges.
void FretboardView::paintWood(QPainter &painter, const QRectF &board) const
{
    painter.save();
    QPainterPath clip;
    clip.addRoundedRect(board, boardRadius, boardRadius);
    painter.setClipPath(clip);
    QLinearGradient base(board.topLeft(), board.bottomLeft());
    base.setColorAt(0.0, woodColor(WoodPart::Board));
    base.setColorAt(0.55, woodColor(WoodPart::Board));
    base.setColorAt(1.0, woodColor(WoodPart::Shade));
    painter.fillRect(board, base);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawPixmap(board, grainTile(), QRectF(grainTile().rect()));
    QLinearGradient sheen(board.topLeft(), board.bottomLeft());
    sheen.setColorAt(0.0, withAlpha(m_theme->color(Token::LabelInkLightColor), sheenTopAlpha));
    sheen.setColorAt(0.5, withAlpha(m_theme->color(Token::LabelInkLightColor), 0.0F));
    sheen.setColorAt(1.0, withAlpha(m_theme->color(Token::LabelInkDarkColor), sheenBottomAlpha));
    painter.fillRect(board, sheen);
    const QColor binding = m_theme->color(Token::FretboardBindingColor);
    painter.fillRect(QRectF(board.left(), board.top(), board.width(), bindingPx), binding);
    painter.fillRect(QRectF(board.left(), board.bottom() - bindingPx, board.width(), bindingPx), binding);
    painter.restore();
}

/// Pearl dots at 3 5 7 9 12 (two) 15 17 19 21, under the strings.
void FretboardView::paintInlays(QPainter &painter, const Geometry &g) const
{
    const qreal r = std::max(inlayMinPx, g.stringGap * inlayPerGap);
    const qreal middle = (g.stringY(1) + g.stringY(m_strings)) / 2.0;
    painter.setPen(QPen(withAlpha(m_theme->color(Token::LabelInkDarkColor), inlayOutlineAlpha), 0.6));
    const auto inlay = [&](qreal x, qreal y) {
        QRadialGradient pearl(QPointF(x, y), r, QPointF(x - (0.3 * r), y - (0.4 * r)));
        pearl.setColorAt(0.0, m_theme->color(Token::FretboardPearlColor));
        pearl.setColorAt(1.0, m_theme->color(Token::FretboardPearlShadeColor));
        painter.setBrush(pearl);
        painter.drawEllipse(QPointF(x, y), r, r);
    };
    for (const int fret : markerFrets) {
        const qreal x = g.fretX(fret);
        if (fret == doubleMarkerFret) {
            inlay(x, (g.stringY(1) + g.stringY(2)) / 2.0);
            inlay(x, (g.stringY(m_strings - 1) + g.stringY(m_strings)) / 2.0);
        } else {
            inlay(x, middle);
        }
    }
}

/// The bone nut, then one nickel wire per fret: a rounded crown lit from the left with a shadow to the right.
void FretboardView::paintWires(QPainter &painter, const Geometry &g, const QRectF &board) const
{
    painter.setPen(Qt::NoPen);
    const QColor shadowInk = m_theme->color(Token::LabelInkDarkColor);
    const qreal nutX = g.wires[1];
    const QRectF nut(nutX - (nutPx / 2.0), board.top() - 1.0, nutPx, board.height() + 2.0);
    painter.setBrush(withAlpha(shadowInk, nutShadowAlpha));
    painter.drawRoundedRect(nut.translated(nutShadowShift, 0.0), 1.0, 1.0);
    QLinearGradient bone(nut.topLeft(), nut.topRight());
    bone.setColorAt(0.0, m_theme->color(Token::FretboardNutShadowColor));
    bone.setColorAt(0.4, m_theme->color(Token::FretboardNutHighlightColor));
    bone.setColorAt(1.0, m_theme->color(Token::FretboardNutColor));
    painter.setBrush(bone);
    painter.drawRoundedRect(nut, 1.5, 1.5);
    for (std::size_t n = 2; n < g.wires.size(); ++n) {
        const QRectF wire(g.wires[n] - (wirePx / 2.0), board.top(), wirePx, board.height());
        painter.setBrush(withAlpha(shadowInk, wireShadowAlpha));
        painter.drawRect(QRectF(g.wires[n] + shadowShift, board.top(), wireShadowPx, board.height()));
        QLinearGradient nickel(wire.topLeft(), wire.topRight());
        nickel.setColorAt(0.0, m_theme->color(Token::FretboardWireShadowColor));
        nickel.setColorAt(0.35, m_theme->color(Token::FretboardWireHighlightColor));
        nickel.setColorAt(0.6, m_theme->color(Token::FretboardWireColor));
        nickel.setColorAt(1.0, m_theme->color(Token::FretboardWireShadowColor));
        painter.setBrush(nickel);
        painter.drawRoundedRect(wire, wirePx / 2.0, wirePx / 2.0);
    }
}

/// Strings over everything: a shadow under each, the gauge growing towards the lowest, wound ones duller.
void FretboardView::paintStrings(QPainter &painter, const Geometry &g) const
{
    const qreal left = g.wires.front();
    const qreal right = g.wires.back();
    const QColor shadowInk = withAlpha(m_theme->color(Token::LabelInkDarkColor), stringShadowAlpha);
    for (int string = 1; string <= m_strings; ++string) {
        const qreal w = stringWidth(string, m_strings);
        const QRectF body(left, g.stringY(string) - (w / 2.0), right - left, w);
        painter.fillRect(body.translated(0.0, shadowShift), shadowInk);
        const bool wound = string >= firstWoundString;
        QLinearGradient steel(body.topLeft(), body.bottomLeft());
        steel.setColorAt(0.0,
                         m_theme->color(wound ? Token::FretboardStringWoundHighlightColor
                                              : Token::FretboardStringPlainHighlightColor));
        steel.setColorAt(0.45,
                         m_theme->color(wound ? Token::FretboardStringWoundColor : Token::FretboardStringPlainColor));
        steel.setColorAt(
            1.0,
            m_theme->color(wound ? Token::FretboardStringWoundShadowColor : Token::FretboardStringPlainShadowColor));
        painter.fillRect(body, steel);
    }
}

/// Fret numbers above the board, one per cell, on the card (not the wood).
void FretboardView::paintNumbers(QPainter &painter, const Geometry &g) const
{
    painter.setFont(m_theme->font(theme::TypeStyle::Caption, true));
    painter.setPen(m_theme->color(Token::ContentColorSecondary));
    const qreal numbersTop = g.top - g.radius - numberGap - numbersPx;
    for (int fret = firstFret; fret <= lastFret; ++fret) {
        const auto index = static_cast<std::size_t>(fret - firstFret);
        const QRectF cell(g.wires[index], numbersTop, g.wires[index + 1] - g.wires[index], numbersPx);
        painter.drawText(cell, Qt::AlignCenter, QString::number(fret));
    }
}

namespace
{

/// A rounded square turned 45 degrees inside `box`: the upper-note dot and its preview ring.
void drawDiamond(QPainter &painter, const QRectF &box)
{
    const qreal r = box.width() / 2.0;
    painter.save();
    painter.translate(box.center());
    painter.rotate(45.0);
    painter.drawRoundedRect(QRectF(-r * 0.8, -r * 0.8, r * 1.6, r * 1.6), 2.0, 2.0);
    painter.restore();
}

} // namespace

void FretboardView::paintDotShape(QPainter &painter, const FretDot &dot, const QRectF &box) const
{
    const bool preview = dot.shape == DotShape::Dashed || dot.shape == DotShape::DashedDiamond;
    const bool diamond = dot.shape == DotShape::Diamond || dot.shape == DotShape::DashedDiamond;
    const QColor previewInk = dot.fill.isValid() ? dot.fill : m_theme->color(Token::BorderColorEmphasis);
    if (preview) { // the next chord's colour (user 2026-11-29), dashed so it stays "not yet"
        // a dashed avoid note keeps its black fill under a light dashed ring: black ink on the wood's shade hid
        // both the ring and the label (user 2026-12-10)
        painter.setBrush(dot.avoid ? dot.fill : woodColor(WoodPart::Shade));
        const QColor ring = dot.avoid ? m_theme->color(Token::LabelInkLightColor) : previewInk;
        painter.setPen(QPen(ring, previewPen, Qt::DashLine));
    } else { // the wood's shade outlines a dot so it lifts off the strings
        QColor outline = woodColor(WoodPart::Shade);
        double penWidth = 2.0;
        if (dot.emphasized) {
            outline = m_theme->color(Token::AccentColorDefault);
            penWidth = 3.0;
        } else if (dot.avoid) {
            // a light ring so a black avoid dot reads on dark wood; the sounding one is a light dot with a dark ring
            outline = inkFor(dot.fill, *m_theme);
        }
        painter.setBrush(dot.fill);
        painter.setPen(QPen(outline, penWidth));
    }
    if (diamond) {
        drawDiamond(painter, box);
    } else {
        painter.drawEllipse(box);
    }
    if (preview) {
        const QColor ownInk = dot.fill.isValid() ? dot.fill : m_theme->color(Token::ContentColorSecondary);
        painter.setPen(dot.avoid ? inkFor(dot.fill, *m_theme) : ownInk); // the label: light on the black avoid dot
        return;
    }
    if (dot.nextToo) {
        paintNextRing(painter, dot, box);
    }
    painter.setPen(inkFor(dot.fill, *m_theme));
}

/// The next slot plays this position too. The dashed preview dot used to sit under the solid one, unseen (user
/// 2026-11-27), so the preview becomes a dashed ring outside it instead, shaped like the next note's dot.
void FretboardView::paintNextRing(QPainter &painter, const FretDot &dot, const QRectF &box) const
{
    painter.setBrush(Qt::NoBrush);
    const QColor ink = dot.nextFill.isValid() ? dot.nextFill : m_theme->color(Token::BorderColorEmphasis);
    painter.setPen(QPen(ink, previewPen, Qt::DashLine));
    const QRectF ring = box.adjusted(-nextRingGap, -nextRingGap, nextRingGap, nextRingGap);
    if (dot.nextUpper) {
        drawDiamond(painter, ring);
    } else {
        painter.drawEllipse(ring);
    }
}

void FretboardView::paintDots(QPainter &painter, const Geometry &g) const
{
    const qreal r = g.radius;
    QFont labelFont = m_theme->font(theme::TypeStyle::Caption);
    labelFont.setPixelSize(labelPxFor(r));
    labelFont.setWeight(QFont::Bold);
    for (const FretDot &dot : m_scene.dots) {
        if (dot.faint) {
            paintFaintDot(painter, dot, g); // under the slot's own dots
        }
    }
    painter.setFont(labelFont);
    for (const FretDot &dot : m_scene.dots) {
        if (dot.faint) {
            continue;
        }
        const QPointF center(g.fretX(dot.position.fret), g.stringY(dot.position.string));
        const QRectF box(center.x() - r, center.y() - r, 2 * r, 2 * r);
        paintDotShape(painter, dot, box);
        painter.drawText(box, Qt::AlignCenter, dot.label);
        if (!dot.nextLabel.isEmpty()) {
            paintNextLabel(painter, dot, box);
            painter.setFont(labelFont);
        }
    }
}

/// The next slot's degree at a shared position (user 2026-11-27): small, in the preview ink, just outside the
/// ring at two o'clock, so the dot keeps its own label readable.
void FretboardView::paintNextLabel(QPainter &painter, const FretDot &dot, const QRectF &box) const
{
    QFont small = painter.font();
    small.setPixelSize(std::max(8, (labelPxFor(box.width() / 2.0) * 3) / 4));
    painter.setFont(small);
    painter.setPen(dot.nextFill.isValid() ? dot.nextFill : m_theme->color(Token::ContentColorSecondary));
    const qreal lineHeight = small.pixelSize() + 2.0;
    const QRectF at(box.right() - (box.width() / 4.0), box.top() - nextRingGap - lineHeight, box.width(), lineHeight);
    painter.drawText(at, Qt::AlignLeft | Qt::AlignBottom, dot.nextLabel);
}

qreal FretboardView::namesHeight() const
{
    return m_scene.names.empty() ? 0.0 : nameGap + (2.0 * nameRowPx);
}

/// Voice-leading lines of the whole-progression view: faint, in the chord's colour, under the dots.
void FretboardView::paintLines(QPainter &painter, const Geometry &g) const
{
    for (const FretLine &line : m_scene.lines) {
        QColor color = line.color;
        color.setAlphaF(lineAlpha);
        painter.setPen(QPen(color, dashedPen));
        painter.drawLine(QPointF(g.fretX(line.from.fret), g.stringY(line.from.string)),
                         QPointF(g.fretX(line.to.fret), g.stringY(line.to.string)));
    }
}

/// Another slot's note: a smaller hollow dot outlined in its chord colour, the label in that colour.
void FretboardView::paintFaintDot(QPainter &painter, const FretDot &dot, const Geometry &g) const
{
    const qreal r = g.radius * faintDotScale;
    const QPointF center(g.fretX(dot.position.fret), g.stringY(dot.position.string));
    const QRectF box(center.x() - r, center.y() - r, 2 * r, 2 * r);
    QColor outline = dot.fill;
    outline.setAlphaF(faintAlpha);
    painter.setBrush(woodColor(WoodPart::Shade));
    painter.setPen(QPen(outline, 2.0));
    if (dot.shape == DotShape::Diamond) {
        drawDiamond(painter, box);
    } else {
        painter.drawEllipse(box);
    }
    QFont small = m_theme->font(theme::TypeStyle::Caption);
    small.setPixelSize(std::max(8, (labelPxFor(g.radius) * 3) / 4));
    small.setWeight(QFont::Bold);
    painter.setFont(small);
    QColor ink = dot.fill;
    ink.setAlphaF(faintLabelAlpha);
    painter.setPen(ink);
    painter.drawText(box, Qt::AlignCenter, dot.label);
}

/// Chord names under the board at their root's fret, one row per root string so neighbours do not overlap.
void FretboardView::paintNames(QPainter &painter, const Geometry &g) const
{
    const qreal baseline = g.stringY(m_strings) + g.radius + nameGap;
    for (const FretName &name : m_scene.names) {
        QFont font = m_theme->font(theme::TypeStyle::Caption, true);
        font.setBold(name.bold);
        painter.setFont(font);
        QColor ink = name.color;
        ink.setAlphaF(name.bold ? 1.0F : faintLabelAlpha);
        painter.setPen(ink);
        const QRectF box(g.fretX(name.fret) - (2.0 * g.fretWidth),
                         baseline + (name.row * nameRowPx),
                         4.0 * g.fretWidth,
                         nameRowPx);
        painter.drawText(box, Qt::AlignCenter, name.text);
    }
}

/// The cell whose wires enclose the point: the first wire past x closes fret (its index - 1).
std::optional<theory::StringFret> FretboardView::hitTest(QPointF point) const
{
    const Geometry g = geometry();
    const auto past = std::ranges::upper_bound(g.wires, point.x());
    const int fret = static_cast<int>(past - g.wires.begin()) - 1 + firstFret;
    const int string = static_cast<int>(std::lround((point.y() - g.top) / g.stringGap)) + 1;
    if (past == g.wires.end() || fret < firstFret || fret > lastFret || string < 1 || string > m_strings) {
        return std::nullopt;
    }
    return theory::StringFret{string, fret};
}

void FretboardView::mousePressEvent(QMouseEvent *event)
{
    if (const auto hit = hitTest(event->position())) {
        emit positionClicked(*hit);
    }
}

} // namespace cc::ui
