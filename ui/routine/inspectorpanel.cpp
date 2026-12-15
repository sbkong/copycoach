// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/inspectorpanel.h"

#include "core/routine/definition.h"
#include "core/theory/pitch.h"
#include "ui/routine/optionnames.h"
#include "ui/routine/routinehelp.h"
#include "ui/routine/routinesession.h"
#include "ui/routine/settingsegment.h"
#include "ui/shell/settings.h"
#include "ui/theme/divider.h"
#include "ui/theme/ink.h"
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

constexpr int keysPerRow = 4; // six clipped Db and G at the dock's width (design review 2026-11-29)
constexpr int segmentColumns = 4; // seven mode names do not fit one row of the dock (user 2026-11-28)
constexpr const char *scaleModuleId = "01";
constexpr const char *rudimentModuleId = "05";
constexpr const char *lickModuleId = "06";
constexpr const char *scaleModeOption = "mode";
constexpr int scaleModeColumns = 3;
constexpr std::array<int, 12> circleOfFourths{0, 5, 10, 3, 8, 1, 6, 11, 4, 9, 2, 7}; // C F Bb Eb Ab Db Gb B E A D G

/// A group title: Body Strong, the default ink (the dock reads in one size since 2026-11-29).
QLabel *groupLabel(const QString &text, const Theme &theme, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setFont(theme.font(theme::TypeStyle::BodyStrong));
    return label;
}

/// A segment title inside a group: body size, secondary ink.
QLabel *rowLabel(const QString &text, const Theme &theme, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setFont(theme.font(theme::TypeStyle::Body));
    bindInk(label, QPalette::WindowText, theme::Token::ContentColorSecondary, theme);
    return label;
}

void clearRow(QLayout *row)
{
    while (const QLayoutItem *child = row->takeAt(0)) {
        delete child->widget();
        delete child;
    }
}

/// Everything inside a group host, title rows included.
void clearChildren(const QWidget *host)
{
    QLayout *layout = host->layout();
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QLayout *row = item->layout()) {
            clearRow(row);
        }
        delete item->widget();
        delete item;
    }
}

/// A group: its rows inside the dock's gutter, and under it a rule from edge to edge (선 2, 2026-12-03) unless
/// it is the last. The group widget wraps both, so hiding it hides its rule; the host is what callers fill.
QWidget *groupHost(QVBoxLayout *into, const Theme &theme, QWidget *parent)
{
    auto *group = new QWidget(parent);
    auto *column = new QVBoxLayout(group);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    auto *host = new QWidget(group);
    auto *layout = new QVBoxLayout(host);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    layout->setContentsMargins(edge, edge, edge, theme.spacing(theme::Spacing::SurfaceEdge));
    layout->setSpacing(theme.spacing(theme::Spacing::Control));
    column->addWidget(host);
    into->addWidget(group);
    return host;
}

/// A section title as the chalkboard draws it (routine-chalk.html .sec .sh): the name, its "?" at the right
/// end, and a 2 px rule under both.
void addGroupTitle(QVBoxLayout *into, const QString &title, QToolButton *help, const Theme &theme, QWidget *parent)
{
    auto *row = new QHBoxLayout();
    row->addWidget(groupLabel(title, theme, parent));
    row->addStretch();
    if (help != nullptr) {
        row->addWidget(help);
    }
    into->addLayout(row);
    into->addWidget(makeTitleRule(theme, parent));
}

QWidget *groupOf(const QWidget *host)
{
    return host->parentWidget();
}

/// Shows or hides every widget of a row made by segmentRow (a layout has no visibility of its own).
void setRowVisible(const QHBoxLayout *row, bool visible)
{
    for (int i = 0; row != nullptr && i < row->count(); ++i) {
        if (QWidget *widget = row->itemAt(i)->widget()) {
            widget->setVisible(visible);
        }
    }
}

/// A label + segment row inside a group ("지판  (현재) 전체 진행"); `indent` nests it under the row above.
QHBoxLayout *segmentRow(QVBoxLayout *into, const QString &label, QWidget *segment, const Theme &theme, QWidget *parent)
{
    auto *row = new QHBoxLayout();
    row->setSpacing(theme.spacing(theme::Spacing::Control));
    row->addWidget(rowLabel(label, theme, parent));
    row->addWidget(segment);
    row->addStretch();
    into->addLayout(row);
    return row;
}

} // namespace

InspectorPanel::InspectorPanel(const Theme &theme, Settings &settings, RoutineSession &session, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_settings(&settings)
    , m_session(&session)
    , m_layout(new QVBoxLayout(this))
    , m_modeHost(groupHost(m_layout, theme, this))
    , m_stepsHost(groupHost(m_layout, theme, this))
    , m_playHost(groupHost(m_layout, theme, this))
{
    m_layout->setContentsMargins(0, 0, 0, 0); // the groups carry the gutter; their rules run edge to edge
    m_layout->setSpacing(0);
    buildKeyGrid();
    buildViewGroup();
    m_layout->addStretch();
    buildModeGroup();
    buildStepGroup();
    buildPlayGroup();
    syncKeys();
    connect(m_settings, &Settings::valueChanged, this, [this](setting::Key) {
        syncRoot();
        syncDrop2();
        syncView();
    });
    connect(m_session, &RoutineSession::slotsChanged, this, &InspectorPanel::refresh);
    connect(m_session, &RoutineSession::playbackStyleChanged, this, [this](routine::PlaybackStyle) {
        syncPlay();
    });
}

void InspectorPanel::addModulePanel(const std::string &moduleId, QWidget *panel)
{
    QWidget *rule = makeDivider(*m_theme, this); // the rule every group ends with
    m_layout->insertWidget(0, panel);
    m_layout->insertWidget(1, rule);
    m_modulePanels.push_back(ModulePanel{moduleId, panel, rule});
    syncScaleRows();
}

/// A click on a segment must not rebuild that segment, or its pill snaps instead of sliding (user 2026-12-03).
/// New modes come only with a new module and new steps only with a new mode; anything else is a sync.
void InspectorPanel::refresh()
{
    const routine::RoutineState &state = m_session->state();
    if (state.moduleId != m_builtModule) {
        buildModeGroup();
        buildStepGroup();
    } else if (state.modeId != m_builtMode) {
        syncMode();
        if (m_modeHelp != nullptr && m_session->mode() != nullptr) {
            setHelpTopic(m_modeHelp, m_session->mode()->id);
        }
        buildStepGroup();
    } else {
        syncOptions();
    }
    syncScaleRows();
    syncKeys();
}

/// Title (with its "?" when there is help) on one line, the buttons on the next: a row never runs past the
/// dock's edge, and the dock scrolls (user 2026-11-27).
InspectorPanel::Segment InspectorPanel::addSegment(QVBoxLayout *into,
                                                   const QString &title,
                                                   const std::string &helpTopic,
                                                   const Choices &choices)
{
    Segment segment;
    segment.values = choices.values;
    if (!title.isEmpty()) { // the mode group carries its own title row
        auto *titleRow = new QHBoxLayout();
        titleRow->addWidget(rowLabel(title, *m_theme, this));
        if (!helpTopic.empty()) {
            titleRow->addWidget(helpButton(title, helpTopic, *m_theme, this, helpOpener()));
        }
        titleRow->addStretch();
        into->addLayout(titleRow);
    }
    // Auto-exclusive buttons form one group per parent widget: with the panel as parent every segment shared a
    // group and checking one unchecked the others (user 2026-11-27). Each frame is its own parent.
    auto *row = new SegmentFrame(*m_theme, this);
    row->setColumns(choices.columns > 0 ? choices.columns : segmentColumns);
    for (const QString &label : choices.labels) {
        segment.buttons.push_back(row->addButton(label, label));
    }
    auto *line = new QHBoxLayout(); // the frame hugs its buttons instead of stretching across the dock
    line->addWidget(row);
    line->addStretch();
    into->addLayout(line);
    return segment;
}

/// The module's modes, rebuilt with the module. One mode is nothing to choose (user 2026-11-28): the group hides.
void InspectorPanel::buildModeGroup()
{
    clearChildren(m_modeHost);
    m_modes = {};
    m_modeHelp = nullptr;
    m_builtModule = m_session->state().moduleId;
    const routine::ModuleDefinition *module = m_session->module();
    if (module == nullptr) {
        groupOf(m_modeHost)->hide();
        return;
    }
    auto *host = qobject_cast<QVBoxLayout *>(m_modeHost->layout());
    const routine::ModeDefinition *mode = m_session->mode();
    m_modeHelp = nullptr;
    const QString title = module->id == scaleModuleId ? tr("운지 패턴") : tr("모드"); // 수직 · 수평 · 대각선
    if (mode != nullptr) { // the line that sat under the mode buttons above the board until 2026-11-29
        m_modeHelp = helpButton(title, mode->id, *m_theme, this, helpOpener());
    }
    addGroupTitle(host, title, m_modeHelp, *m_theme, this);
    std::vector<std::string> values;
    std::vector<QString> labels;
    for (const routine::ModeDefinition &each : module->modes) {
        values.push_back(each.id);
        labels.push_back(QString::fromStdString(each.name));
    }
    m_modes =
        addSegment(host, QString(), std::string(), {values, labels}); // side by side, not a list (user 2026-12-03)
    for (std::size_t i = 0; i < m_modes.buttons.size(); ++i) {
        connect(m_modes.buttons[i], &QToolButton::clicked, this, [this, id = values[i]] {
            m_session->setMode(id);
        });
    }
    groupOf(m_modeHost)->setVisible(module->modes.size() > 1);
    syncMode();
}

void InspectorPanel::syncMode()
{
    for (std::size_t i = 0; i < m_modes.buttons.size(); ++i) {
        m_modes.buttons[i]->setChecked(m_modes.values[i] == m_session->state().modeId);
    }
}

/// The steps of a module in the order they are climbed (routine-spec.md 2.8: root only → shell → upper →
/// secondary): root display first, then the upper layer, drop 2, and the remaining options.
void InspectorPanel::buildStepGroup()
{
    clearChildren(m_stepsHost);
    m_options.clear();
    m_drop2 = {};
    m_builtMode = m_session->state().modeId;
    const routine::ModeDefinition *mode = m_session->mode();
    auto *host = qobject_cast<QVBoxLayout *>(m_stepsHost->layout());
    const bool staged = mode != nullptr && mode->options.contains("upper");
    addGroupTitle(host, staged ? tr("단계") : tr("연습 설정"), nullptr, *m_theme, this);
    m_root = {};
    const std::string &moduleId = m_session->state().moduleId;
    groupOf(m_stepsHost)->setVisible(moduleId != lickModuleId); // a lick has no settings: its group is the list
    if (moduleId != rudimentModuleId && !m_session->onPhrase()) { // a pattern or a phrase has no root to hide
        buildRootSegment(host);
    }
    if (mode == nullptr) {
        return;
    }
    if (staged) {
        addOptionSegment("upper", mode->options.at("upper"));
        addDrop2Segment();
    }
    for (const auto &[name, values] : mode->options) {
        if (name != "upper") {
            addOptionSegment(name, values);
        }
    }
    syncOptions();
}

/// 루트 강조 켬 / 끔 / 루트만 표시 (view.fretboard-root): the first step, so it leads the group.
void InspectorPanel::buildRootSegment(QVBoxLayout *into)
{
    static const std::map<std::string, QString> labels{
        {"show", tr("켬")}, // one word pair for every switch
        {"hide", tr("끔")}, // (user 2026-12-06 "켬 끔으로 통일")
        {"only", tr("루트만 표시")}}; // 루트 강조: 켬 / 끔 / 루트만 표시 (user review table 2026-12-07)
    const auto allowed =
        nlohmann::json::parse(setting::info(setting::Key::ViewFretboardRoot).valuesJson, nullptr, false);
    std::vector<std::string> values;
    std::vector<QString> texts;
    for (const auto &v : allowed) {
        values.push_back(v.get<std::string>());
        texts.push_back(labels.at(values.back()));
    }
    m_root = addSegment(into, tr("루트 강조"), std::string(), {values, texts}); // no "?" (user 2026-12-07)
    for (std::size_t i = 0; i < m_root.buttons.size(); ++i) {
        connect(m_root.buttons[i], &QToolButton::clicked, this, [this, value = values[i]] {
            m_settings->setValue(setting::Key::ViewFretboardRoot, nlohmann::json(value));
        });
    }
    syncRoot();
}

void InspectorPanel::syncRoot()
{
    const std::string current = m_settings->value(setting::Key::ViewFretboardRoot).get<std::string>();
    for (std::size_t i = 0; i < m_root.buttons.size(); ++i) {
        m_root.buttons[i]->setChecked(m_root.values[i] == current);
    }
}

/// Drop 2 is not a mode option: routine-spec.md 2.4 defines it as root hidden + upper on, which took two clicks in
/// two groups and so had no visible home (user 2026-11-27). This switch sets both; changing either one by hand
/// flips it back.
void InspectorPanel::addDrop2Segment()
{
    auto *host = qobject_cast<QVBoxLayout *>(m_stepsHost->layout());
    const QString title = tr("드롭 2");
    m_drop2 = addSegment(host, title, "drop2", {{"off", "on"}, {tr("끔"), tr("켬")}});
    for (std::size_t i = 0; i < m_drop2.buttons.size(); ++i) {
        QToolButton *button = m_drop2.buttons[i];
        button->setAccessibleName(title + QLatin1Char(' ') + button->text()); // the upper segment has 끔/켬 too
        connect(button, &QToolButton::clicked, this, [this, on = i == 1] {
            setDrop2(on);
        });
    }
    syncDrop2();
}

void InspectorPanel::setDrop2(bool on)
{
    const routine::ModeDefinition *mode = m_session->mode();
    if (mode == nullptr) {
        return;
    }
    const std::vector<std::string> &upper = mode->options.at("upper");
    const bool upperOff = m_session->state().options.at("upper") == upper.front();
    if (on && upperOff) {
        m_session->setOption("upper", upper[1]); // on, or diatonic for the secondary mode
    } else if (!on) {
        m_session->setOption("upper", upper.front());
    }
    m_settings->setValue(setting::Key::ViewFretboardRoot, nlohmann::json(on ? "hide" : "show"));
}

void InspectorPanel::syncDrop2()
{
    if (m_drop2.buttons.empty()) {
        return;
    }
    const auto upper = m_session->state().options.find("upper");
    const bool upperOn = upper != m_session->state().options.end() && upper->second != "off";
    const bool rootHidden = m_settings->stringValue(setting::Key::ViewFretboardRoot) == QStringLiteral("hide");
    const bool on = upperOn && rootHidden;
    m_drop2.buttons[0]->setChecked(!on);
    m_drop2.buttons[1]->setChecked(on);
}

/// 재생 › 소리: Arp / Chord, from the playback row (user 2026-12-05, request 1: "왼쪽으로 가도 되지 않을까").
void InspectorPanel::buildPlayGroup()
{
    auto *layout = qobject_cast<QVBoxLayout *>(m_playHost->layout());
    addGroupTitle(layout, tr("재생"), nullptr, *m_theme, this);
    auto *host = new SegmentFrame(*m_theme, this);
    m_arp = host->addButton(tr("Arp"), tr("재생 방식 Arp"));
    m_chord = host->addButton(tr("Chord"), tr("재생 방식 Chord"));
    connect(m_arp, &QToolButton::clicked, this, [this] {
        m_session->setPlaybackStyle(routine::PlaybackStyle::Arp);
    });
    connect(m_chord, &QToolButton::clicked, this, [this] {
        m_session->setPlaybackStyle(routine::PlaybackStyle::Chord);
    });
    segmentRow(layout, tr("소리"), host, *m_theme, this);
    syncPlay();
}

void InspectorPanel::syncPlay()
{
    m_arp->setChecked(m_session->playbackStyle() == routine::PlaybackStyle::Arp);
    m_chord->setChecked(m_session->playbackStyle() == routine::PlaybackStyle::Chord);
}

void InspectorPanel::addOptionSegment(const std::string &name, const std::vector<std::string> &values)
{
    auto *host = qobject_cast<QVBoxLayout *>(m_stepsHost->layout());
    std::vector<QString> labels;
    labels.reserve(values.size());
    for (const std::string &value : values) {
        labels.push_back(optionLabel(name, value));
    }
    // the seven scale modes three per row (user 2026-12-06), every other option four per row
    const int columns = m_session->state().moduleId == scaleModuleId && name == scaleModeOption ? scaleModeColumns : 0;
    const std::string help = name == "root_on" ? std::string() : name; // no "?" on 루트 위치 (user 2026-12-07)
    Segment segment = addSegment(host, optionTitle(name), help, {values, labels, columns});
    for (std::size_t i = 0; i < segment.buttons.size(); ++i) {
        connect(segment.buttons[i], &QToolButton::clicked, this, [this, option = name, value = values[i]] {
            m_session->setOption(option, value);
        });
    }
    m_options[name] = std::move(segment);
}

void InspectorPanel::syncOptions()
{
    for (auto &[name, segment] : m_options) {
        const auto it = m_session->state().options.find(name);
        const std::string current = it == m_session->state().options.end() ? std::string() : it->second;
        for (std::size_t i = 0; i < segment.buttons.size(); ++i) {
            segment.buttons[i]->setChecked(segment.values[i] == current);
        }
    }
    syncDrop2();
}

void InspectorPanel::buildKeyGrid()
{
    const QWidget *host = groupHost(m_layout, *m_theme, this);
    auto *layout = qobject_cast<QVBoxLayout *>(host->layout());
    addGroupTitle(layout, tr("연습할 키"), nullptr, *m_theme, this); // no "?" (user 2026-12-07)
    // One segment frame over the 4 x 3 grid (user 2026-12-03): the pill slides and drags between keys too.
    auto *grid = new SegmentFrame(*m_theme, this);
    grid->setColumns(keysPerRow);
    grid->setCompact(); // the keys closer together (user 2026-12-06)
    for (int i = 0; i < 12; ++i) {
        const theory::PitchClass key = circleOfFourths[static_cast<std::size_t>(i)];
        const QString name = keyLabel(key);
        QToolButton *button = grid->addButton(name, tr("키 %1").arg(name));
        if (std::ranges::find(m_session->todayPlan().keys, key) != m_session->todayPlan().keys.end()) {
            grid->setAlwaysStrong(button); // today's two keys stand out, chosen or not
            button->setToolTip(tr("오늘 루틴의 키"));
        } else {
            grid->setFaded(button); // the other ten read lighter (user 2026-12-05 "다른 키는 연하게")
        }
        connect(button, &QToolButton::clicked, this, [this, key] {
            m_session->setCurrentKey(key);
        });
        m_keyButtons.push_back(button);
    }
    auto *line = new QHBoxLayout(); // the grid hugs its buttons instead of spreading over the dock's width
    line->addWidget(grid);
    line->addStretch();
    layout->addLayout(line);
}

void InspectorPanel::syncKeys()
{
    for (int i = 0; i < 12; ++i) {
        const theory::PitchClass key = circleOfFourths[static_cast<std::size_t>(i)];
        m_keyButtons[static_cast<std::size_t>(i)]->setChecked(key == m_session->state().currentKey);
    }
}

/// 보기 (design review 10): everything about how the desk draws, which the board's head row and the score head
/// carried until 2026-12-06 — 지판 현재/전체 진행 · 라벨 도수/음이름/사용자 (+ 루트 · 3·5·7 · 어퍼) · 색 · 건반 ·
/// 악보 음표/타브/끔.
void InspectorPanel::buildViewGroup()
{
    const QWidget *host = groupHost(m_layout, *m_theme, this);
    auto *layout = qobject_cast<QVBoxLayout *>(host->layout());
    addGroupTitle(layout, tr("보기"), nullptr, *m_theme, this);
    const auto settingRow = [this, layout](const QString &label, const SettingSegment::Spec &spec) {
        return segmentRow(layout, label, new SettingSegment(*m_settings, *m_theme, spec, this), *m_theme, this);
    };
    m_fretboardRow = settingRow(tr("지판"),
                                {setting::Key::ViewFretboardWhole,
                                 tr("지판"),
                                 {{nlohmann::json(false), tr("현재 코드")}, {nlohmann::json(true), tr("전체 진행")}}});
    m_lickBoardRow = settingRow(tr("지판"),
                                {setting::Key::ViewLickBoard,
                                 tr("지판"),
                                 {{nlohmann::json("bar"), tr("지금 마디")}, {nlohmann::json("all"), tr("전체")}}});
    addLabelRows(layout);
    m_colorRow = settingRow(tr("색"),
                            {setting::Key::ViewFretboardColor,
                             tr("색"),
                             {{nlohmann::json("chord"), tr("기능별")}, {nlohmann::json("degree"), tr("도수별")}}});
    m_scoreColorRow = settingRow(tr("코드 역할 표시"),
                                 {setting::Key::ViewScoreChordColors,
                                  tr("코드 역할 표시"),
                                  {{nlohmann::json(true), tr("켬")}, {nlohmann::json(false), tr("끔")}}});
    settingRow(tr("건반"),
               {setting::Key::ViewKeyboardStrip,
                tr("건반"),
                {{nlohmann::json(true), tr("켬")}, {nlohmann::json(false), tr("끔")}}});
    m_avoidRow = settingRow(tr("어보이드·특성음"),
                            {setting::Key::ViewAvoidNotes,
                             tr("어보이드·특성음"),
                             {{nlohmann::json(false), tr("끔")}, {nlohmann::json(true), tr("켬")}}});
    m_droneRow = settingRow(tr("반주"),
                            {setting::Key::PracticeScaleDrone,
                             tr("반주"),
                             {{nlohmann::json(true), tr("켬")}, {nlohmann::json(false), tr("끔")}}});
    addScoreRow(layout);
    syncView();
    syncScaleRows();
}

/// 라벨 도수 / 음이름 / 사용자, and under 사용자 one row each for the root, the shell tones and the upper notes
/// (user 2026-12-05, request 11: "각 항목 음을 음이름, 도수 중 선택").
void InspectorPanel::addLabelRows(QVBoxLayout *into)
{
    auto *label = new SettingSegment(*m_settings,
                                     *m_theme,
                                     {setting::Key::ViewFretboardLabel,
                                      tr("라벨"),
                                      {{nlohmann::json("degree"), tr("도수")},
                                       {nlohmann::json("name"), tr("음이름")},
                                       {nlohmann::json("custom"), tr("사용자 지정")}}},
                                     this);
    QHBoxLayout *row = segmentRow(into, tr("라벨"), label, *m_theme, this);
    row->insertWidget(1, helpButton(tr("라벨"), "label", *m_theme, this, helpOpener()));
    m_labelRows = new QWidget(this);
    auto *rows = new QVBoxLayout(m_labelRows);
    rows->setContentsMargins(m_theme->spacing(theme::Spacing::ControlLabel), 0, 0, 0);
    rows->setSpacing(m_theme->spacing(theme::Spacing::Control));
    const auto perNote = [this, rows](const QString &title, setting::Key key) {
        segmentRow(
            rows,
            QStringLiteral("└ ") + title,
            new SettingSegment(*m_settings,
                               *m_theme,
                               {key,
                                tr("라벨 %1").arg(title),
                                {{nlohmann::json("name"), tr("음이름")}, {nlohmann::json("degree"), tr("도수")}}},
                               this),
            *m_theme,
            this);
    };
    perNote(tr("루트"), setting::Key::ViewFretboardLabelRoot);
    perNote(tr("3·5·7"), setting::Key::ViewFretboardLabelShell);
    perNote(tr("어퍼"), setting::Key::ViewFretboardLabelUpper);
    into->addWidget(m_labelRows);
}

/// 악보 오선보 / TAB / 오선보+TAB / 끔 (user 2026-12-05, request 2; 끔 since 2026-12-06; the two staves together
/// since 2026-12-11): one choice over two settings, view.routine-staff and view.score-strip, so hiding the strip is
/// a position of its own rather than a second switch.
void InspectorPanel::addScoreRow(QVBoxLayout *into)
{
    auto *host = new SegmentFrame(*m_theme, this);
    m_scoreNotation = host->addButton(tr("오선보"), tr("악보 오선보"));
    m_scoreTab = host->addButton(tr("TAB"), tr("악보 TAB"));
    m_scoreBoth = host->addButton(tr("오선보+TAB"), tr("악보 오선보와 TAB"));
    m_scoreHidden = host->addButton(tr("끔"), tr("악보 끔"));
    const auto choose = [this](const char *staff) {
        if (staff != nullptr) {
            m_settings->setValue(setting::Key::ViewRoutineStaff, QString(QLatin1String(staff)));
        }
        m_settings->setValue(setting::Key::ViewScoreStrip, nlohmann::json(staff != nullptr));
    };
    connect(m_scoreNotation, &QToolButton::clicked, this, [choose] {
        choose("notation");
    });
    connect(m_scoreTab, &QToolButton::clicked, this, [choose] {
        choose("tab");
    });
    connect(m_scoreBoth, &QToolButton::clicked, this, [choose] {
        choose("both");
    });
    connect(m_scoreHidden, &QToolButton::clicked, this, [choose] {
        choose(nullptr);
    });
    segmentRow(into, tr("악보"), host, *m_theme, this);
}

/// The scale (module 01) is Arp only, one position, one colour: its 재생 group and the 지판 / 색 rows are hidden
/// (user 2026-12-06, 2026-12-07).
void InspectorPanel::syncScaleRows()
{
    const bool scale = m_session->state().moduleId == scaleModuleId;
    // a run (the scale, a rudiment) is played note by note in its degree colours: Arp / Chord, the whole-progression
    // view and the colour choice change nothing there, so they are not shown (rudiment: user 2026-12-10)
    const std::string &moduleId = m_session->state().moduleId;
    const bool run = scale || moduleId == rudimentModuleId || m_session->onPhrase();
    for (const ModulePanel &own : m_modulePanels) {
        own.panel->setVisible(moduleId == own.moduleId);
        own.rule->setVisible(moduleId == own.moduleId);
    }
    m_playHost->setVisible(!run);
    setRowVisible(m_fretboardRow, !run);
    setRowVisible(m_lickBoardRow, m_session->onPhrase()); // a lick's or a pattern's bars
    setRowVisible(m_colorRow, !run);
    setRowVisible(m_scoreColorRow, !run); // the chord-name lane exists only where the slots are chords
    setRowVisible(m_avoidRow, scale); // avoid/characteristic notes are a scale-practice overlay
    setRowVisible(m_droneRow, scale); // the drone accompaniment is scale-only too
}

void InspectorPanel::syncView()
{
    if (m_labelRows == nullptr) {
        return; // still building
    }
    m_labelRows->setVisible(m_settings->stringValue(setting::Key::ViewFretboardLabel) == QStringLiteral("custom"));
    const bool shown = m_settings->boolValue(setting::Key::ViewScoreStrip);
    const QString staff = m_settings->stringValue(setting::Key::ViewRoutineStaff);
    const bool tab = staff == QStringLiteral("tab");
    const bool both = staff == QStringLiteral("both");
    m_scoreNotation->setChecked(shown && !tab && !both);
    m_scoreTab->setChecked(shown && tab);
    m_scoreBoth->setChecked(shown && both);
    m_scoreHidden->setChecked(!shown);
}

HelpOpener InspectorPanel::helpOpener()
{
    return [this](const std::string &topic) {
        emit helpRequested(QString::fromStdString(topic));
    };
}

} // namespace cc::ui
