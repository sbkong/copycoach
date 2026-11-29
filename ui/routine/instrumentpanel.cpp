// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/instrumentpanel.h"

#include "ui/routine/routinehelp.h"
#include "ui/routine/routinesession.h"
#include "ui/routine/routinetimer.h"
#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QTabBar>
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

InstrumentPanel::InstrumentPanel(const Theme &theme,
                                 Settings &settings,
                                 RoutineSession &session,
                                 RoutineTimerController &timer,
                                 QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_settings(&settings)
    , m_session(&session)
    , m_timer(&timer)
    , m_fretboard(new FretboardView(theme, this))
    , m_keyboard(new KeyboardStrip(theme, this))
    , m_keyboardToggle(new QToolButton(this))
    , m_tabs(new QTabBar(this))
    , m_help(new QLabel(this))
    , m_modeRow(new QWidget(this))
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
    buildTabs();
    connectSources();
    applySettings();
    refresh();
}

void InstrumentPanel::connectSources()
{
    connect(m_keyboardToggle, &QToolButton::toggled, this, [this](bool on) {
        m_settings->setValue(setting::Key::ViewKeyboardStrip, nlohmann::json(on));
    });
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
    connect(m_timer, &RoutineTimerController::changed, this, &InstrumentPanel::refreshTabs);
    connect(m_tabs, &QTabBar::currentChanged, this, [this](int index) {
        const auto &modules = m_session->definition().modules;
        if (index >= 0 && static_cast<std::size_t>(index) < modules.size()) {
            m_session->setModule(modules[static_cast<std::size_t>(index)].id);
        }
    });
    connect(m_fretboard, &FretboardView::positionClicked, this, [this](theory::StringFret position) {
        emit noteClicked(m_session->tuning().pitchAt(position));
    });
    connect(m_keyboard, &KeyboardStrip::pitchClicked, this, &InstrumentPanel::noteClicked);
}

/// Module tabs on the left, the keyboard-strip toggle on the right (user 2026-11-28, option C: the module
/// tabs replace the navigator dock, each with its practised time).
QHBoxLayout *InstrumentPanel::headerRow(int edge)
{
    auto *header = new QHBoxLayout();
    const int unit = m_theme->spacing(theme::Spacing::Unit);
    header->setContentsMargins(edge, unit, edge, 0);
    m_tabs->setExpanding(false);
    m_tabs->setDrawBase(true);
    m_tabs->setDocumentMode(true);
    m_tabs->setUsesScrollButtons(false); // short of room the tabs elide; scroll arrows hid the fourth tab
    m_tabs->setElideMode(Qt::ElideRight);
    m_tabs->setAccessibleName(tr("루틴 모듈"));
    header->addWidget(m_tabs, 1);
    buildBoardToggle(header);
    m_keyboardToggle->setText(tr("건반"));
    m_keyboardToggle->setCheckable(true);
    m_keyboardToggle->setToolTip(tr("건반 보조 스트립 켬/끔"));
    m_keyboardToggle->setAccessibleName(tr("건반 보조 스트립 켬/끔"));
    header->addWidget(m_keyboardToggle);
    return header;
}

/// 현재 / 전체 진행: one exclusive pair in its own host (view.fretboard-whole), user 2026-11-29.
void InstrumentPanel::buildBoardToggle(QHBoxLayout *header)
{
    auto *host = new QWidget(this);
    auto *layout = new QHBoxLayout(host);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(m_theme->spacing(theme::Spacing::Unit));
    m_boardCurrent = new QToolButton(host);
    m_boardWhole = new QToolButton(host);
    for (auto *button : {m_boardCurrent, m_boardWhole}) {
        button->setCheckable(true);
        button->setAutoExclusive(true);
        layout->addWidget(button);
    }
    m_boardCurrent->setText(tr("현재"));
    m_boardWhole->setText(tr("전체 진행"));
    m_boardCurrent->setAccessibleName(tr("지판 현재"));
    m_boardWhole->setAccessibleName(tr("지판 전체 진행"));
    m_boardCurrent->setToolTip(tr("현재 코드의 자리만 보입니다."));
    m_boardWhole->setToolTip(tr("진행의 모든 코드를 흐리게 함께 보이고 코드 이름을 지판 아래에 적습니다."));
    header->addWidget(host);
    header->addSpacing(m_theme->spacing(theme::Spacing::Unit));
}

/// One tab per module; a module without modes (04, fingerings still missing) stays visible but disabled.
void InstrumentPanel::buildTabs()
{
    const QSignalBlocker blocker(m_tabs);
    for (const routine::ModuleDefinition &module : m_session->definition().modules) {
        const int index = m_tabs->addTab(QString::fromStdString(module.name));
        m_tabs->setTabEnabled(index, !module.modes.empty());
    }
    refreshTabs();
}

/// "쉘 + 드랍 2 · 03:20" (the segment length is the tooltip: four tabs with "/ 10분" overflowed the panel),
/// "✔" once the segment is done; the module on hold says "운지 미정" instead.
void InstrumentPanel::refreshTabs()
{
    const auto &modules = m_session->definition().modules;
    for (int i = 0; i < m_tabs->count() && static_cast<std::size_t>(i) < modules.size(); ++i) {
        const routine::ModuleDefinition &module = modules[static_cast<std::size_t>(i)];
        m_tabs->setTabText(i, tabTextFor(module, i));
        m_tabs->setTabToolTip(i, module.modes.empty() ? QString() : tr("%1분").arg(m_timer->lengthSeconds(i) / 60));
    }
}

QString InstrumentPanel::tabTextFor(const routine::ModuleDefinition &module, int index) const
{
    QString text = QString::fromStdString(module.name);
    if (module.modes.empty()) {
        return text + tr(" · 운지 미정");
    }
    const int elapsed = m_timer->timer().elapsedSeconds(index);
    const int length = m_timer->lengthSeconds(index);
    text += QStringLiteral(" · %1:%2")
                .arg(elapsed / 60, 2, 10, QLatin1Char('0'))
                .arg(elapsed % 60, 2, 10, QLatin1Char('0'));
    if (length > 0 && elapsed >= length) {
        text += QStringLiteral(" ✔");
    }
    return text;
}

/// Module line, then the mode buttons and the mode's line.
void InstrumentPanel::addTextRows(QVBoxLayout *layout, int edge)
{
    styleHelp(*m_help, *m_theme, edge, tr("모듈 설명"));
    layout->addWidget(m_help);
    auto *row = new QHBoxLayout(m_modeRow);
    const int unit = m_theme->spacing(theme::Spacing::Unit);
    row->setContentsMargins(edge, unit, edge, 0);
    row->setSpacing(unit);
    row->addStretch();
    m_modeRow->setAccessibleName(tr("모드"));
    layout->addWidget(m_modeRow);
    styleHelp(*m_modeHelp, *m_theme, edge, tr("모드 설명"));
    layout->addWidget(m_modeHelp);
}

/// The mode buttons belong to the current module, so they are rebuilt when it changes. One parent widget =
/// one auto-exclusive group.
void InstrumentPanel::rebuildModeRow()
{
    const routine::ModuleDefinition *module = m_session->module();
    m_modeRowModule = module == nullptr ? std::string() : module->id;
    qDeleteAll(m_modeRow->findChildren<QToolButton *>(Qt::FindDirectChildrenOnly));
    if (module == nullptr) {
        return;
    }
    auto *row = qobject_cast<QHBoxLayout *>(m_modeRow->layout());
    int at = 0;
    for (const routine::ModeDefinition &mode : module->modes) {
        auto *button = new QToolButton(m_modeRow);
        button->setText(QString::fromStdString(mode.name));
        button->setAccessibleName(QString::fromStdString(mode.name));
        button->setCheckable(true);
        button->setAutoExclusive(true);
        connect(button, &QToolButton::clicked, this, [this, modeId = mode.id] {
            m_session->setMode(modeId);
        });
        row->insertWidget(at++, button);
    }
}

void InstrumentPanel::refreshText()
{
    const routine::ModuleDefinition *module = m_session->module();
    m_help->setText(moduleHelp(m_session->state().moduleId));
    if ((module == nullptr ? std::string() : module->id) != m_modeRowModule) {
        rebuildModeRow();
    }
    const routine::ModeDefinition *mode = m_session->mode();
    // One mode is nothing to choose; a lone auto-exclusive button could even be unchecked (user 2026-11-28).
    m_modeRow->setVisible(module != nullptr && module->modes.size() > 1);
    m_modeHelp->setVisible(mode != nullptr);
    if (mode != nullptr) {
        m_modeHelp->setText(modeHelp(mode->id));
        checkModeButton(QString::fromStdString(mode->name));
    }
    syncTab();
}

void InstrumentPanel::checkModeButton(const QString &name)
{
    for (QToolButton *button : m_modeRow->findChildren<QToolButton *>(Qt::FindDirectChildrenOnly)) {
        if (button->text() == name) {
            button->setChecked(true);
        }
    }
}

/// The tab follows the session (menu, shortcut, timer), without echoing back into it.
void InstrumentPanel::syncTab()
{
    const auto &modules = m_session->definition().modules;
    for (std::size_t i = 0; i < modules.size(); ++i) {
        if (modules[i].id == m_session->state().moduleId) {
            const QSignalBlocker blocker(m_tabs);
            m_tabs->setCurrentIndex(static_cast<int>(i));
        }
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
    if (!slot.isScaleRun && m_settings->boolValue(setting::Key::ViewFretboardWhole)) {
        addWholeProgression(scene, shownSlot);
    }
    scene.dots.insert(scene.dots.end(), current.begin(), current.end());
    if (!slot.upperFour.isEmpty()) { // spec 2.4: root hidden + upper on is the module's "drop 2" (user 2026-11-27)
        const bool rootHidden =
            rootDisplayOf(m_settings->stringValue(setting::Key::ViewFretboardRoot)) == RootDisplay::Hide;
        scene.caption += rootHidden ? tr(" · 드랍 2 = %1").arg(slot.upperFour) : tr(" · 윗 4음 %1").arg(slot.upperFour);
    }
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
        const QColor color = m_theme->color(slot.chordColor);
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
            scene.dots.push_back(FretDot{note.position, labelFor(note), color, shape, false, false, false, {}, true});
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
