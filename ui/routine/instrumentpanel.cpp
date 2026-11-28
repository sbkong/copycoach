// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/instrumentpanel.h"

#include "ui/routine/routinehelp.h"
#include "ui/routine/routinesession.h"
#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <utility>

namespace cc::ui
{

namespace
{

/// A help line above the fretboard: caption font, secondary ink, the panel's side margins.
void styleHelp(QLabel &help, const Theme &theme, int edge, const QString &name)
{
    help.setWordWrap(true);
    help.setContentsMargins(edge, 0, edge, theme.spacing(theme::Spacing::Unit));
    help.setFont(theme.font(theme::TypeStyle::Caption));
    QPalette palette = help.palette();
    palette.setColor(QPalette::WindowText, theme.color(theme::Token::ContentColorSecondary));
    help.setPalette(palette);
    help.setAccessibleName(name);
}

} // namespace

InstrumentPanel::InstrumentPanel(const Theme &theme, Settings &settings, RoutineSession &session, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_settings(&settings)
    , m_session(&session)
    , m_fretboard(new FretboardView(theme, this))
    , m_keyboard(new KeyboardStrip(theme, this))
    , m_keyboardToggle(new QToolButton(this))
    , m_title(new QLabel(this))
    , m_help(new QLabel(this))
    , m_modeTitle(new QLabel(this))
    , m_modeHelp(new QLabel(this))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    layout->addLayout(headerRow(edge));
    addTextRows(layout, edge);
    layout->addWidget(m_fretboard, 1);
    layout->addWidget(m_keyboard);

    connect(m_keyboardToggle, &QToolButton::toggled, this, [this](bool on) {
        m_settings->setValue(setting::Key::ViewKeyboardStrip, nlohmann::json(on));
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
    applySettings();
    refresh();
}

/// Title on the left, the keyboard-strip toggle on the right.
QHBoxLayout *InstrumentPanel::headerRow(int edge)
{
    auto *header = new QHBoxLayout();
    const int unit = m_theme->spacing(theme::Spacing::Unit);
    header->setContentsMargins(edge, unit, edge, unit);
    m_title->setFont(m_theme->font(theme::TypeStyle::BodyStrong));
    m_title->setAccessibleName(tr("모듈 이름"));
    header->addWidget(m_title);
    header->addStretch();
    m_keyboardToggle->setText(tr("건반"));
    m_keyboardToggle->setCheckable(true);
    m_keyboardToggle->setToolTip(tr("건반 보조 스트립 켬/끔"));
    m_keyboardToggle->setAccessibleName(tr("건반 보조 스트립 켬/끔"));
    header->addWidget(m_keyboardToggle);
    return header;
}

/// Module line, then the mode's name and line (user 2026-11-28: "02 쉘 + 드랍 2 and its text, the mode under it").
void InstrumentPanel::addTextRows(QVBoxLayout *layout, int edge)
{
    styleHelp(*m_help, *m_theme, edge, tr("모듈 설명"));
    layout->addWidget(m_help);
    m_modeTitle->setFont(m_theme->font(theme::TypeStyle::BodyStrong));
    m_modeTitle->setContentsMargins(edge, 0, edge, 0);
    m_modeTitle->setAccessibleName(tr("모드 이름"));
    layout->addWidget(m_modeTitle);
    styleHelp(*m_modeHelp, *m_theme, edge, tr("모드 설명"));
    layout->addWidget(m_modeHelp);
}

void InstrumentPanel::refreshText()
{
    const routine::ModuleDefinition *module = m_session->module();
    m_title->setText(module == nullptr ? QString() : QString::fromStdString(module->name));
    m_help->setText(moduleHelp(m_session->state().moduleId));
    const routine::ModeDefinition *mode = m_session->mode();
    m_modeTitle->setVisible(mode != nullptr);
    m_modeHelp->setVisible(mode != nullptr);
    if (mode != nullptr) {
        m_modeTitle->setText(QString::fromStdString(mode->name));
        m_modeHelp->setText(modeHelp(mode->id));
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

void InstrumentPanel::applySettings()
{
    const bool strip = m_settings->boolValue(setting::Key::ViewKeyboardStrip);
    m_keyboardToggle->setChecked(strip);
    m_keyboard->setVisible(strip);
    const bool large = m_settings->stringValue(setting::Key::AppearanceFretboardDotSize) == QStringLiteral("large");
    m_fretboard->setDotSize(large ? DotSize::Large : DotSize::Normal);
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

QColor InstrumentPanel::fillFor(const SlotNote &note, const Slot &slot) const
{
    const bool degree = m_settings->stringValue(setting::Key::ViewFretboardColor) == QStringLiteral("degree");
    return m_theme->color(degree || note.kind == DotKind::Scale ? note.degreeColor : slot.chordColor);
}

/// Next-slot preview: dashed dots behind the current ones, upper notes as dashed diamonds (they were left out
/// until the user asked where to press next, 2026-11-27). A position the current slot already plays gets a
/// ring on its own dot instead; the dashed dot sat hidden under it before (user 2026-11-27).
void InstrumentPanel::addPreviewDots(FretboardScene &scene, const Slot &next, std::vector<FretDot> &current) const
{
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
            continue;
        }
        const DotShape shape = note.kind == DotKind::Upper ? DotShape::DashedDiamond : DotShape::Dashed;
        scene.dots.push_back(FretDot{note.position, label, QColor(), shape, false, false, false, {}});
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
        current.push_back(
            FretDot{note.position, labelFor(note), fillFor(note, slot), shape, note.altered, false, false, {}});
    }
    scene.caption = slot.name; // the root's string is on the dots and in the timeline cell (user 2026-11-28)
    if (slotList.size() > 1 && !slot.isScaleRun) {
        const Slot &next = slotList[static_cast<std::size_t>((shownSlot + 1) % static_cast<int>(slotList.size()))];
        addPreviewDots(scene, next, current);
        scene.caption += QStringLiteral(" → ") + next.name; // the preview's chord (user 2026-11-28)
    }
    scene.dots.insert(scene.dots.end(), current.begin(), current.end());
    if (!slot.upperFour.isEmpty()) { // spec 2.4: root hidden + upper on is the module's "drop 2" (user 2026-11-27)
        const bool rootHidden =
            rootDisplayOf(m_settings->stringValue(setting::Key::ViewFretboardRoot)) == RootDisplay::Hide;
        scene.caption += rootHidden ? tr(" · 드랍 2 = %1").arg(slot.upperFour) : tr(" · 윗 4음 %1").arg(slot.upperFour);
    }
    return scene;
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
            marks.push_back(KeyMark{m_session->tuning().pitchAt(note.position), fillFor(note, slot), shape});
        }
    }
    return marks;
}

void InstrumentPanel::refresh()
{
    const int shown = m_session->playingSlot() >= 0 ? m_session->playingSlot() : m_session->selectedSlot();
    m_fretboard->setScene(sceneFor(shown));
    m_keyboard->setMarks(marksFor(shown));
    refreshText();
}

} // namespace cc::ui
