// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/instrumentpanel.h"

#include "ui/routine/routinehelp.h"
#include "ui/routine/routinesession.h"
#include "ui/routine/settingsegment.h"
#include "ui/shell/settings.h"
#include "ui/theme/divider.h"
#include "ui/theme/segmentframe.h"
#include "ui/theme/theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace cc::ui
{

namespace
{

QLabel *inkLabel(const Theme &theme, theme::TypeStyle style, theme::Token ink, QWidget *parent)
{
    auto *label = new QLabel(parent);
    label->setFont(theme.font(style));
    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, theme.color(ink));
    label->setPalette(palette);
    return label;
}

QLabel *captionLabel(const QString &text, const Theme &theme, QWidget *parent)
{
    QLabel *label = inkLabel(theme, theme::TypeStyle::Body, theme::Token::ContentColorSecondary, parent);
    label->setText(text);
    return label;
}

} // namespace

InstrumentPanel::InstrumentPanel(const Theme &theme, Settings &settings, RoutineSession &session, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_settings(&settings)
    , m_session(&session)
    , m_fretboard(new FretboardView(theme, this))
    , m_keyboard(new KeyboardStrip(theme, this))
    , m_chordName(inkLabel(theme, theme::TypeStyle::Subtitle, theme::Token::ContentColorDefault, this))
    , m_chordDetail(inkLabel(theme, theme::TypeStyle::Body, theme::Token::ContentColorSecondary, this))
    , m_nextChord(inkLabel(theme, theme::TypeStyle::BodyLargeStrong, theme::Token::ContentColorDefault, this))
    , m_help(inkLabel(theme, theme::TypeStyle::Body, theme::Token::ContentColorSecondary, this))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    layout->addLayout(headRow(edge));
    layout->addWidget(makeDivider(theme, this)); // rules edge to edge, rows keep their own gutter (선 2 2026-12-03)
    layout->addLayout(helpRow(edge));
    layout->addWidget(makeDivider(theme, this));
    auto *desk = new QVBoxLayout();
    desk->setContentsMargins(edge, 0, edge, 0);
    desk->setSpacing(0);
    desk->addWidget(m_fretboard, 1);
    desk->addWidget(m_keyboard); // its felt strip is the rule between board and keys (concept A 2026-12-02)
    layout->addLayout(desk, 1);
    connectSources();
    applySettings();
}

void InstrumentPanel::connectSources()
{
    connect(m_boardCurrent, &QToolButton::clicked, this, [this] {
        m_settings->setValue(setting::Key::ViewFretboardWhole, nlohmann::json(false));
    });
    connect(m_boardWhole, &QToolButton::clicked, this, [this] {
        m_settings->setValue(setting::Key::ViewFretboardWhole, nlohmann::json(true));
    });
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
    connect(m_keyboard, &KeyboardStrip::pitchClicked, this, &InstrumentPanel::noteClicked);
}

/// Head row: what is played now and next on the left, how the board draws it on the right.
QHBoxLayout *InstrumentPanel::headRow(int edge)
{
    auto *head = new QHBoxLayout();
    const int control = m_theme->spacing(theme::Spacing::Control);
    head->setContentsMargins(edge, control, edge, control);
    head->setSpacing(m_theme->spacing(theme::Spacing::ControlLabel));
    addChordLabels(head);
    head->addStretch();
    addViewSwitches(head);
    return head;
}

void InstrumentPanel::addChordLabels(QHBoxLayout *head)
{
    m_chordName->setAccessibleName(tr("현재 코드"));
    m_chordDetail->setAccessibleName(tr("현재 코드 설명"));
    m_nextChord->setAccessibleName(tr("다음 코드"));
    head->addWidget(m_chordName);
    head->addWidget(m_chordDetail);
    head->addWidget(m_nextChord);
}

/// 현재/전체 진행, then the two display switches that left the inspector (user 2026-11-29): they change what
/// the board shows, so they sit on the board.
void InstrumentPanel::addViewSwitches(QHBoxLayout *head)
{
    buildBoardToggle(head);
    head->addWidget(captionLabel(tr("라벨"), *m_theme, this));
    head->addWidget(
        new SettingSegment(*m_settings,
                           *m_theme,
                           {setting::Key::ViewFretboardLabel,
                            tr("라벨"),
                            {{nlohmann::json("degree"), tr("도수")}, {nlohmann::json("name"), tr("음이름")}}},
                           this));
    head->addWidget(captionLabel(tr("색"), *m_theme, this));
    head->addWidget(
        new SettingSegment(*m_settings,
                           *m_theme,
                           {setting::Key::ViewFretboardColor,
                            tr("색"),
                            {{nlohmann::json("chord"), tr("코드")}, {nlohmann::json("degree"), tr("도수")}}},
                           this));
}

/// 현재 / 전체 진행: one exclusive pair in its own host (view.fretboard-whole), user 2026-11-29.
void InstrumentPanel::buildBoardToggle(QHBoxLayout *head)
{
    auto *host = new SegmentFrame(*m_theme, this);
    m_boardCurrent = host->addButton(tr("현재"), tr("지판 현재"));
    m_boardWhole = host->addButton(tr("전체 진행"), tr("지판 전체 진행"));
    m_boardCurrent->setToolTip(tr("현재 코드의 자리만 보입니다."));
    m_boardWhole->setToolTip(tr("진행의 모든 코드를 흐리게 함께 보이고 코드 이름을 지판 아래에 적습니다."));
    head->addWidget(host);
}

/// One sentence of the module's help (Fluent: 60 characters a line, no wall of text above the board, user
/// 2026-11-29); the "?" beside it opens the whole text.
QHBoxLayout *InstrumentPanel::helpRow(int edge)
{
    auto *row = new QHBoxLayout();
    const int control = m_theme->spacing(theme::Spacing::Control);
    row->setContentsMargins(edge, control, edge, control);
    row->setSpacing(m_theme->spacing(theme::Spacing::Unit));
    m_help->setAccessibleName(tr("모듈 설명"));
    row->addWidget(m_help);
    m_helpMore = helpButton(tr("모듈 설명"), QString(), *m_theme, this);
    row->addWidget(m_helpMore);
    row->addStretch();
    return row;
}

void InstrumentPanel::refreshText()
{
    const QString text = moduleHelp(m_session->state().moduleId);
    m_help->setText(firstSentence(text));
    m_helpMore->setProperty("helpText", text); // helpButton reads it when clicked
}

/// "Cmaj7 · Imaj7 · 6번줄 · 윗 4음 Em7 · 다음 Fmaj7": the next chord in its colour, the upper four named as
/// drop 2 once the root is hidden (spec 2.4, user 2026-11-27).
void InstrumentPanel::refreshHead(int shownSlot)
{
    const std::vector<Slot> &slotList = m_session->slotList();
    if (shownSlot < 0 || std::cmp_greater_equal(shownSlot, slotList.size())) {
        m_chordName->clear();
        m_chordDetail->clear();
        m_nextChord->hide();
        return;
    }
    const Slot &slot = slotList[static_cast<std::size_t>(shownSlot)];
    m_chordName->setText(slot.name);
    QStringList detail;
    if (!slot.roman.isEmpty()) {
        detail << slot.roman;
    }
    if (!slot.rootString.isEmpty()) {
        detail << slot.rootString;
    }
    if (!slot.upperFour.isEmpty()) {
        const bool rootHidden =
            rootDisplayOf(m_settings->stringValue(setting::Key::ViewFretboardRoot)) == RootDisplay::Hide;
        detail << (rootHidden ? tr("드랍 2 = %1").arg(slot.upperFour) : tr("윗 4음 %1").arg(slot.upperFour));
    }
    if (detail.isEmpty() && m_session->mode() != nullptr) {
        detail << QString::fromStdString(m_session->mode()->name); // a scale run: "대각선"
    }
    m_chordDetail->setText(detail.join(QStringLiteral(" · ")));
    const bool hasNext = slotList.size() > 1 && !slot.isScaleRun;
    m_nextChord->setVisible(hasNext);
    if (hasNext) {
        const Slot &next = slotList[static_cast<std::size_t>((shownSlot + 1) % static_cast<int>(slotList.size()))];
        m_nextChord->setText(tr("다음 %1").arg(next.name));
        QPalette palette = m_nextChord->palette();
        palette.setColor(QPalette::WindowText, m_theme->color(next.chordColor));
        m_nextChord->setPalette(palette);
    }
}

FretboardView *InstrumentPanel::fretboard() const
{
    return m_fretboard;
}

KeyboardStrip *InstrumentPanel::keyboard() const
{
    return m_keyboard;
}

QString InstrumentPanel::chordDetail() const
{
    return m_chordDetail->text();
}

namespace
{

Wood woodOf(const QString &value)
{
    if (value == QStringLiteral("rosewood")) {
        return Wood::Rosewood;
    }
    if (value == QStringLiteral("maple")) {
        return Wood::Maple;
    }
    return Wood::Ebony;
}

} // namespace

void InstrumentPanel::applySettings()
{
    m_fretboard->setWood(woodOf(m_settings->stringValue(setting::Key::AppearanceFretboardWood)));
    m_keyboard->setVisible(m_settings->boolValue(setting::Key::ViewKeyboardStrip));
    const bool whole = m_settings->boolValue(setting::Key::ViewFretboardWhole);
    m_boardWhole->setChecked(whole);
    m_boardCurrent->setChecked(!whole);
    refresh();
}

bool InstrumentPanel::showsNote(const SlotNote &note) const
{
    return noteShown(note, rootDisplayOf(m_settings->stringValue(setting::Key::ViewFretboardRoot)));
}

QString InstrumentPanel::labelFor(const SlotNote &note) const
{
    const bool names = m_settings->stringValue(setting::Key::ViewFretboardLabel) == QStringLiteral("name");
    return names ? note.noteName : note.degreeLabel;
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

QColor InstrumentPanel::boardFill(const SlotNote &note, const Slot &slot) const
{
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

FretboardScene InstrumentPanel::sceneFor(int shownSlot) const
{
    FretboardScene scene;
    const std::vector<Slot> &slotList = m_session->slotList();
    if (shownSlot < 0 || std::cmp_greater_equal(shownSlot, slotList.size())) {
        return scene;
    }
    const Slot &slot = slotList[static_cast<std::size_t>(shownSlot)];
    std::vector<FretDot> current;
    for (const SlotNote &note : slot.notes) {
        if (!showsNote(note)) {
            continue;
        }
        const DotShape shape = note.kind == DotKind::Upper ? DotShape::Diamond : DotShape::Circle;
        current.push_back(FretDot{note.position,
                                  labelFor(note),
                                  boardFill(note, slot),
                                  shape,
                                  note.altered,
                                  false,
                                  false,
                                  {},
                                  false,
                                  {}});
    }
    if (slotList.size() > 1 && !slot.isScaleRun) { // the chord names are in the head row now
        const Slot &next = slotList[static_cast<std::size_t>((shownSlot + 1) % static_cast<int>(slotList.size()))];
        addPreviewDots(scene, next, current);
    }
    if (!slot.isScaleRun && m_settings->boolValue(setting::Key::ViewFretboardWhole)) {
        addWholeProgression(scene, shownSlot);
    }
    scene.dots.insert(scene.dots.end(), current.begin(), current.end());
    return scene;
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
    const Slot &slot = slotList[static_cast<std::size_t>(shownSlot)];
    for (const SlotNote &note : slot.notes) {
        if (showsNote(note)) {
            const DotShape shape = note.kind == DotKind::Upper ? DotShape::Diamond : DotShape::Circle;
            marks.push_back(KeyMark{m_session->tuning().pitchAt(note.position), tokenFor(note, slot), shape});
        }
    }
    return marks;
}

void InstrumentPanel::refresh()
{
    const int shown = m_session->playingSlot() >= 0 ? m_session->playingSlot() : m_session->selectedSlot();
    m_fretboard->setScene(sceneFor(shown));
    m_keyboard->setMarks(marksFor(shown));
    refreshHead(shown);
    refreshText();
}

} // namespace cc::ui
