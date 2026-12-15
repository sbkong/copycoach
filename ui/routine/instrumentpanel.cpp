// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/instrumentpanel.h"

#include "ui/routine/notelabel.h"
#include "ui/routine/routinesession.h"
#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <nlohmann/json.hpp>

#include <QVBoxLayout>

#include <algorithm>
#include <optional>
#include <utility>

namespace cc::ui
{

InstrumentPanel::InstrumentPanel(const Theme &theme, Settings &settings, RoutineSession &session, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_settings(&settings)
    , m_session(&session)
    , m_fretboard(new FretboardView(theme, this))
    , m_keyboard(new KeyboardStrip(theme, this))
{
    auto *layout = new QVBoxLayout(this);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    layout->setContentsMargins(edge, 0, edge, 0); // the rules around the desk run edge to edge (선 2 2026-12-03)
    layout->setSpacing(0);
    layout->addWidget(m_fretboard, 1);
    layout->addWidget(m_keyboard); // its felt strip is the rule between board and keys (concept A 2026-12-02)
    connectSources();
    applySettings();
}

void InstrumentPanel::connectSources()
{
    connect(m_settings, &Settings::valueChanged, this, [this](setting::Key) {
        applySettings();
    });
    connect(m_session, &RoutineSession::slotsChanged, this, &InstrumentPanel::refresh);
    connect(m_session, &RoutineSession::selectionChanged, this, [this](int) {
        refresh();
    });
    connect(m_session, &RoutineSession::playingSlotChanged, this, [this](int) {
        refresh();
    });
    connect(m_fretboard, &FretboardView::positionClicked, this, [this](theory::StringFret position) {
        emit noteClicked(m_session->tuning().pitchAt(position));
    });
    connect(m_keyboard, &KeyboardStrip::pitchClicked, this, &InstrumentPanel::pianoNoteClicked);
}

FretboardView *InstrumentPanel::fretboard() const
{
    return m_fretboard;
}

KeyboardStrip *InstrumentPanel::keyboard() const
{
    return m_keyboard;
}

namespace
{

Wood woodOf(const QString &value)
{
    return woodNamed(value); // shared with the help window's board
}

/// A circle or a diamond, dashed when another note of the run is the one sounding.
DotShape shapeOf(bool diamond, bool dimmed)
{
    if (dimmed) {
        return diamond ? DotShape::DashedDiamond : DotShape::Dashed;
    }
    return diamond ? DotShape::Diamond : DotShape::Circle;
}

/// The notes of `from` at positions `into` does not have yet.
void addNewPositions(Slot &into, const Slot &from)
{
    for (const SlotNote &note : from.notes) {
        if (std::ranges::find(into.notes, note.position, &SlotNote::position) == into.notes.end()) {
            into.notes.push_back(note);
        }
    }
}

} // namespace

void InstrumentPanel::applySettings()
{
    m_fretboard->setWood(woodOf(m_settings->stringValue(setting::Key::AppearanceFretboardWood)));
    m_keyboard->setVisible(m_settings->boolValue(setting::Key::ViewKeyboardStrip));
    refresh();
}

bool InstrumentPanel::showsNote(const SlotNote &note) const
{
    return noteShown(note, rootDisplayOf(m_settings->stringValue(setting::Key::ViewFretboardRoot)));
}

QString InstrumentPanel::labelFor(const SlotNote &note) const
{
    return noteLabel(note, *m_settings);
}

theme::Token InstrumentPanel::tokenFor(const SlotNote &note, const Slot &slot) const
{
    const bool degree = m_settings->stringValue(setting::Key::ViewFretboardColor) == QStringLiteral("degree");
    return degree || note.kind == DotKind::Scale ? note.degreeColor : slot.chordColor;
}

/// Dots on the board follow the wood, not the theme (user 2026-11-30): the Okabe-Ito originals on ebony and
/// rosewood, the toned light set on maple.
QColor InstrumentPanel::boardColor(theme::Token token) const
{
    return m_theme->onBoard(token, FretboardView::isDarkWood(m_fretboard->wood()));
}

/// A user colour for a scale degree (view.degree-colors), if one is set; empty falls back to the degree token.
std::optional<QColor> InstrumentPanel::degreeColorOverride(int scaleDegree) const
{
    if (scaleDegree < 1) {
        return std::nullopt;
    }
    const nlohmann::json colors = m_settings->value(setting::Key::ViewDegreeColors);
    if (!colors.is_array() || std::cmp_greater(scaleDegree, colors.size())) {
        return std::nullopt;
    }
    const nlohmann::json &entry = colors[static_cast<std::size_t>(scaleDegree - 1)];
    if (!entry.is_string()) {
        return std::nullopt;
    }
    const QColor color(QString::fromStdString(entry.get<std::string>()));
    return color.isValid() ? std::optional<QColor>(color) : std::nullopt;
}

QColor InstrumentPanel::boardFill(const SlotNote &note, const Slot &slot) const
{
    if (const std::optional<QColor> override = degreeColorOverride(note.scaleDegree)) {
        return *override; // a custom per-degree colour is used as chosen, not re-toned for the wood
    }
    return boardColor(tokenFor(note, slot));
}

/// Next-slot preview: dashed dots in the next chord's colour behind the current ones (user 2026-11-29: one
/// grey ring for every next chord was invisible), upper notes as dashed diamonds. A position the current slot
/// already plays gets a ring on its own dot instead; the dashed dot sat hidden under it before (user 2026-11-27).
void InstrumentPanel::addPreviewDots(FretboardScene &scene, const Slot &next, std::vector<FretDot> &current) const
{
    const QColor color = boardColor(next.chordColor);
    for (const SlotNote &note : next.notes) {
        if (!showsNote(note)) {
            continue;
        }
        const auto same = std::ranges::find(current, note.position, &FretDot::position);
        const QString label = labelFor(note);
        if (same != current.end()) {
            same->nextToo = true;
            same->nextUpper = note.kind == DotKind::Upper;
            same->nextLabel = label == same->label ? QString() : label; // a degree changes; a note name cannot
            same->nextFill = color;
            continue;
        }
        const DotShape shape = note.kind == DotKind::Upper ? DotShape::DashedDiamond : DotShape::Dashed;
        scene.dots.push_back(FretDot{note.position, label, color, shape, false, false, false, {}, false, {}});
    }
}

/// The slot's own dots. In the scale, while it plays, the note sounding now is a solid circle and the rest are
/// dashed, like the triad's next-fingering dots (user 2026-12-07); stopped (no playing position) every note is solid.
std::vector<FretDot> InstrumentPanel::slotDots(const Slot &slot) const
{
    // a run lights what sounds now and dashes the rest; a lick can sound two notes at once, or none in a rest
    const std::optional<routine::Voicing> noRun;
    const std::optional<routine::Voicing> &playing = slot.isScaleRun ? m_session->playingPositions() : noRun;
    const auto sounds = [&playing](theory::StringFret position) {
        return playing && std::ranges::find(*playing, position) != playing->end();
    };
    const bool avoidOn = m_settings->boolValue(setting::Key::ViewAvoidNotes);
    std::vector<FretDot> dots;
    for (const SlotNote &note : slot.notes) {
        if (!showsNote(note)) {
            continue;
        }
        const bool dimmed = playing && !sounds(note.position);
        const bool diamond = note.kind == DotKind::Upper || (avoidOn && note.isCharacteristic); // mode's colour note
        const DotShape shape = shapeOf(diamond, dimmed);
        const bool avoid = avoidOn && note.isAvoid;
        QColor fill = boardFill(note, slot);
        if (avoid) { // black, but the one sounding now turns over to a light dot so the place still shows
            const bool sounding = sounds(note.position);
            fill = sounding ? m_theme->color(theme::Token::LabelInkLightColor) : QColor(Qt::black);
        }
        dots.push_back(FretDot{note.position,
                               labelFor(note),
                               fill,
                               shape,
                               note.altered && !dimmed,
                               false,
                               false,
                               {},
                               false,
                               {},
                               avoid});
    }
    return dots;
}

FretboardScene InstrumentPanel::sceneFor(int shownSlot) const
{
    FretboardScene scene;
    const std::vector<Slot> &slotList = m_session->slotList();
    if (shownSlot < 0 || std::cmp_greater_equal(shownSlot, slotList.size())) {
        return scene;
    }
    const std::optional<Slot> whole = wholeLick();
    const Slot &slot = whole ? *whole : slotList[static_cast<std::size_t>(shownSlot)];
    std::vector<FretDot> current = slotDots(slot);
    const Slot &next = slotList[static_cast<std::size_t>((shownSlot + 1) % static_cast<int>(slotList.size()))];
    if (m_session->onPhrase()) {
        if (!whole && slotList.size() > 1) {
            addNextBar(scene, next, current);
        }
    } else if (slotList.size() > 1 && !slot.isScaleRun) { // the chord names are on the score strip (and balloon)
        addPreviewDots(scene, next, current);
    }
    if (!slot.isScaleRun && m_settings->boolValue(setting::Key::ViewFretboardWhole)) {
        addWholeProgression(scene, shownSlot);
    }
    scene.dots.insert(scene.dots.end(), current.begin(), current.end());
    return scene;
}

/// A lick's next bar (user 2026-12-12, sample A of routine-lick-board.html): the positions the bar on the board
/// does not use, small and hollow in their degree colour, so the hand sees where the phrase goes.
void InstrumentPanel::addNextBar(FretboardScene &scene, const Slot &next, const std::vector<FretDot> &current) const
{
    for (const SlotNote &note : next.notes) {
        const bool here = std::ranges::find(current, note.position, &FretDot::position) != current.end();
        if (!here && showsNote(note)) {
            scene.dots.push_back(FretDot{note.position,
                                         labelFor(note),
                                         boardFill(note, next),
                                         DotShape::Circle,
                                         false,
                                         false,
                                         false,
                                         {},
                                         true,
                                         {}});
        }
    }
}

/// The whole lick as one slot, when the view asks for it: every bar's positions once each.
std::optional<Slot> InstrumentPanel::wholeLick() const
{
    const std::vector<Slot> &bars = m_session->slotList();
    const bool all = m_settings->stringValue(setting::Key::ViewLickBoard) == QStringLiteral("all");
    if (!m_session->onPhrase() || !all || bars.empty()) {
        return std::nullopt;
    }
    Slot whole = bars.front();
    for (std::size_t i = 1; i < bars.size(); ++i) {
        addNewPositions(whole, bars[i]);
    }
    return whole;
}

/// 전체 진행 (user 2026-11-29, mockup C, after the original app's screens): every other slot's voicing as faint
/// dots in its chord colour, voice-leading lines between consecutive slots on a string, and the chord names
/// under the board at their roots.
void InstrumentPanel::addWholeProgression(FretboardScene &scene, int shownSlot) const
{
    const std::vector<Slot> &slotList = m_session->slotList();
    const int lowest = m_session->tuning().stringCount();
    for (std::size_t i = 0; i < slotList.size(); ++i) {
        const Slot &slot = slotList[i];
        const QColor color = boardColor(slot.chordColor);
        if (std::cmp_not_equal(i, shownSlot)) {
            addFaintDots(scene, slot, color);
        }
        if (i + 1 < slotList.size()) {
            addVoiceLeading(scene, slot, slotList[i + 1], color);
        }
        const auto root = std::ranges::find_if(slot.notes, &SlotNote::isRoot);
        if (root != slot.notes.end()) {
            const int row = root->position.string == lowest ? 0 : 1;
            scene.names.push_back(FretName{root->position.fret, row, slot.name, color, std::cmp_equal(i, shownSlot)});
        }
    }
}

void InstrumentPanel::addFaintDots(FretboardScene &scene, const Slot &slot, const QColor &color) const
{
    for (const SlotNote &note : slot.notes) {
        if (showsNote(note)) {
            const DotShape shape = note.kind == DotKind::Upper ? DotShape::Diamond : DotShape::Circle;
            scene.dots.push_back(
                FretDot{note.position, labelFor(note), color, shape, false, false, false, {}, true, {}});
        }
    }
}

/// A line from each note to the next slot's note on the same string when the fret moves.
void InstrumentPanel::addVoiceLeading(FretboardScene &scene,
                                      const Slot &from,
                                      const Slot &to,
                                      const QColor &color) const
{
    for (const SlotNote &a : from.notes) {
        const auto b = std::ranges::find_if(to.notes, [&](const SlotNote &n) {
            return n.position.string == a.position.string;
        });
        if (b != to.notes.end() && b->position.fret != a.position.fret && showsNote(a) && showsNote(*b)) {
            scene.lines.push_back(FretLine{a.position, b->position, color});
        }
    }
}

std::vector<KeyMark> InstrumentPanel::marksFor(int shownSlot) const
{
    std::vector<KeyMark> marks;
    const std::vector<Slot> &slotList = m_session->slotList();
    if (shownSlot < 0 || std::cmp_greater_equal(shownSlot, slotList.size())) {
        return marks;
    }
    const std::optional<Slot> whole = wholeLick();
    const Slot &slot = whole ? *whole : slotList[static_cast<std::size_t>(shownSlot)];
    // The keyboard mirrors the fretboard (user 2026-12-08): the scale lights the note playing now and dashes the
    // rest, and a chord shows the next voicing as dashed preview keys.
    const std::optional<routine::Voicing> noRun;
    const std::optional<routine::Voicing> &playing = slot.isScaleRun ? m_session->playingPositions() : noRun;
    const auto sounds = [&playing](theory::StringFret position) {
        return playing && std::ranges::find(*playing, position) != playing->end();
    };
    const bool avoidOn = m_settings->boolValue(setting::Key::ViewAvoidNotes);
    std::vector<theory::Midi> shown;
    for (const SlotNote &note : slot.notes) {
        if (!showsNote(note)) {
            continue;
        }
        const bool dimmed = playing && !sounds(note.position);
        const bool diamond = note.kind == DotKind::Upper || (avoidOn && note.isCharacteristic);
        const DotShape shape = shapeOf(diamond, dimmed);
        const theory::Midi pitch = m_session->tuning().pitchAt(note.position);
        KeyMark mark{pitch, tokenFor(note, slot), shape, avoidOn && note.isAvoid};
        mark.lit = mark.avoid && sounds(note.position);
        if (const std::optional<QColor> override = degreeColorOverride(note.scaleDegree)) {
            mark.override = *override;
        }
        marks.push_back(mark);
        shown.push_back(pitch);
    }
    if (slotList.size() > 1 && !slot.isScaleRun) { // the next chord as dashed preview keys
        const Slot &next = slotList[static_cast<std::size_t>((shownSlot + 1) % static_cast<int>(slotList.size()))];
        appendPreviewMarks(marks, next, shown);
    }
    return marks;
}

/// The next chord's keys as dashed preview marks, skipping any pitch the current voicing already lights (a key
/// cannot carry a ring the way a fretboard dot does).
void InstrumentPanel::appendPreviewMarks(std::vector<KeyMark> &marks,
                                         const Slot &next,
                                         std::vector<theory::Midi> &shown) const
{
    for (const SlotNote &note : next.notes) {
        const theory::Midi pitch = m_session->tuning().pitchAt(note.position);
        if (!showsNote(note) || std::ranges::find(shown, pitch) != shown.end()) {
            continue;
        }
        const DotShape shape = note.kind == DotKind::Upper ? DotShape::DashedDiamond : DotShape::Dashed;
        marks.push_back(KeyMark{pitch, tokenFor(note, next), shape});
        shown.push_back(pitch);
    }
}

void InstrumentPanel::refresh()
{
    const int shown = m_session->playingSlot() >= 0 ? m_session->playingSlot() : m_session->selectedSlot();
    m_fretboard->setScene(sceneFor(shown));
    m_keyboard->setMarks(marksFor(shown));
}

} // namespace cc::ui
