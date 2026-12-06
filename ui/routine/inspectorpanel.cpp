// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/inspectorpanel.h"

#include "core/routine/definition.h"
#include "core/theory/pitch.h"
#include "ui/routine/routinehelp.h"
#include "ui/routine/routinesession.h"
#include "ui/routine/settingsegment.h"
#include "ui/shell/settings.h"
#include "ui/theme/divider.h"
#include "ui/theme/segmentframe.h"
#include "ui/theme/theme.h"

#include <QDate>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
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
constexpr std::array<int, 12> circleOfFourths{0, 5, 10, 3, 8, 1, 6, 11, 4, 9, 2, 7}; // C F Bb Eb Ab Db Gb B E A D G

QString fromView(std::string_view view)
{
    return QString::fromUtf8(view.data(), static_cast<qsizetype>(view.size()));
}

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
    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, theme.color(theme::Token::ContentColorSecondary));
    label->setPalette(palette);
    return label;
}

/// Option value labels: the data file keeps machine values; the inspector shows short Korean words (user
/// 2026-11-27: the English ones ran past the dock's edge). The title row carries the long name.
QString optionLabel(const std::string &name, const std::string &value)
{
    static const std::map<std::string, QString> labels{
        {"circle5", QStringLiteral("5도권")},
        {"scale", QStringLiteral("스케일")},
        {"off", QStringLiteral("끔")},
        {"on", QStringLiteral("켬")},
        {"diatonic", QStringLiteral("다이어토닉")},
        {"chromatic", QStringLiteral("크로매틱")},
        {"auto", QStringLiteral("자동")},
        {"root", QStringLiteral("기본")},
        {"1st", QStringLiteral("1")},
        {"2nd", QStringLiteral("2")},
        {"up", QStringLiteral("상행")}, // words, not arrows (user 2026-12-04)
        {"down", QStringLiteral("하행")},
    };
    static const std::map<std::string, QString> modeNames{
        {"1", QStringLiteral("이오니안")},
        {"2", QStringLiteral("도리안")},
        {"3", QStringLiteral("프리지안")},
        {"4", QStringLiteral("리디안")},
        {"5", QStringLiteral("믹솔리디안")},
        {"6", QStringLiteral("에올리안")},
        {"7", QStringLiteral("로크리안")},
    };
    if (name == "mode" && modeNames.contains(value)) { // user 2026-11-28: words, not 1..7
        return modeNames.at(value);
    }
    const auto it = labels.find(value);
    if (it != labels.end()) {
        return it->second;
    }
    if (name == "cycle") {
        return QString::fromStdString(value).replace(QLatin1Char('-'), QStringLiteral("·"));
    }
    return QString::fromStdString(value); // mode 1..7, strings 123.., root_on 5A/6E
}

QString optionTitle(const std::string &name)
{
    static const std::map<std::string, QString> titles{
        {"order", QStringLiteral("순서")},
        {"upper", QStringLiteral("어퍼 스트럭처")},
        {"root_on", QStringLiteral("루트 줄")},
        {"mode", QStringLiteral("선법")},
        {"strings", QStringLiteral("줄")},
        {"inversion", QStringLiteral("전위")},
        {"cycle", QStringLiteral("사이클")},
        {"direction", QStringLiteral("방향")},
    };
    const auto it = titles.find(name);
    return it == titles.end() ? QString::fromStdString(name) : it->second;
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
QWidget *groupHost(QVBoxLayout *into, const Theme &theme, QWidget *parent, bool ruled)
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
    if (ruled) {
        column->addWidget(makeDivider(theme, group));
    }
    into->addWidget(group);
    return host;
}

QWidget *groupOf(const QWidget *host)
{
    return host->parentWidget();
}

QString keyName(theory::PitchClass key)
{
    return fromView(theory::flatName(key));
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
    , m_headHost(groupHost(m_layout, theme, this, true))
    , m_modeHost(groupHost(m_layout, theme, this, true))
    , m_stepsHost(groupHost(m_layout, theme, this, true))
    , m_playHost(groupHost(m_layout, theme, this, true))
{
    m_layout->setContentsMargins(0, 0, 0, 0); // the groups carry the gutter; their rules run edge to edge
    m_layout->setSpacing(0);
    buildHeadGroup();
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

QString InspectorPanel::titleText() const
{
    return m_title->text();
}

/// The chalkboard's title block (routine-chalk.html): "목요일 루틴", the day's two keys in Title Large with the
/// current one underlined, "오늘 키 · 지금 G♭", and the plan-back button while the session strays from the plan
/// (user 2026-11-28: "다시 배정" meant nothing while nothing differed).
void InspectorPanel::buildHeadGroup()
{
    auto *layout = qobject_cast<QVBoxLayout *>(m_headHost->layout());
    m_title = new QLabel(this);
    m_title->setFont(m_theme->font(theme::TypeStyle::Title));
    m_title->setAccessibleName(tr("오늘 루틴"));
    layout->addWidget(m_title);
    auto *keys = new QHBoxLayout();
    keys->setSpacing(m_theme->spacing(theme::Spacing::Control));
    for (int i = 0; i < 2; ++i) {
        auto *key = new QLabel(this);
        key->setFont(m_theme->font(theme::TypeStyle::TitleLarge));
        key->setAccessibleName(tr("오늘 키 %1").arg(i + 1));
        keys->addWidget(key);
        m_todayKeys.push_back(key);
    }
    m_keyCaption = rowLabel(QString(), *m_theme, this);
    keys->addSpacing(m_theme->spacing(theme::Spacing::Unit));
    keys->addWidget(m_keyCaption, 0, Qt::AlignBottom);
    keys->addStretch();
    layout->addLayout(keys);
    m_reassign = new QToolButton(this);
    m_reassign->setText(tr("오늘 루틴대로"));
    m_reassign->setToolTip(tr("키와 선법을 오늘 루틴대로 되돌립니다"));
    m_reassign->setAccessibleName(tr("오늘 루틴대로 되돌리기"));
    connect(m_reassign, &QToolButton::clicked, this, &InspectorPanel::reassignRequested);
    auto *back = new QHBoxLayout();
    back->addWidget(m_reassign);
    back->addStretch();
    layout->addLayout(back);
    syncHead();
}

void InspectorPanel::syncHead()
{
    const theory::WeekdayPlan &plan = m_session->todayPlan();
    const QString day = QLocale(QLocale::Korean).dayName(QDate::currentDate().dayOfWeek(), QLocale::LongFormat);
    m_title->setText(plan.review ? tr("%1 · 복습").arg(day) : tr("%1 루틴").arg(day));
    const theory::PitchClass current = m_session->state().currentKey;
    for (std::size_t i = 0; i < m_todayKeys.size(); ++i) {
        const theory::PitchClass key = plan.keys[i];
        m_todayKeys[i]->setText(keyName(key));
        QFont font = m_theme->font(theme::TypeStyle::TitleLarge);
        font.setUnderline(key == current); // the chalk underline under the key being played
        m_todayKeys[i]->setFont(font);
    }
    m_keyCaption->setText(tr("오늘 키 · 지금 %1").arg(keyName(current)));
    m_reassign->setVisible(!followsPlan());
}

/// The same two keys (any order) and, on a non-review day in module 01, the plan's mode.
bool InspectorPanel::followsPlan() const
{
    const theory::WeekdayPlan &plan = m_session->todayPlan();
    std::vector<theory::PitchClass> keys = m_session->state().keys;
    std::ranges::sort(keys);
    std::vector<theory::PitchClass> planned{plan.keys[0], plan.keys[1]};
    std::ranges::sort(planned);
    if (keys != planned) {
        return false;
    }
    const routine::ModuleDefinition *module = m_session->module();
    if (plan.review || module == nullptr || module->id != "01") {
        return true;
    }
    const auto it = m_session->state().options.find("mode");
    return it != m_session->state().options.end() && it->second == std::to_string(plan.mode);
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
            setHelpText(m_modeHelp, modeHelp(m_session->mode()->id));
        }
        buildStepGroup();
    } else {
        syncOptions();
    }
    syncKeys();
    syncHead();
}

/// Title (with its "?" when there is help) on one line, the buttons on the next: a row never runs past the
/// dock's edge, and the dock scrolls (user 2026-11-27).
InspectorPanel::Segment
InspectorPanel::addSegment(QVBoxLayout *into, const QString &title, const QString &help, const Choices &choices)
{
    Segment segment;
    segment.values = choices.values;
    if (!title.isEmpty()) { // the mode group carries its own title row
        auto *titleRow = new QHBoxLayout();
        titleRow->addWidget(rowLabel(title, *m_theme, this));
        if (!help.isEmpty()) {
            titleRow->addWidget(helpButton(title, help, *m_theme, this));
        }
        titleRow->addStretch();
        into->addLayout(titleRow);
    }
    // Auto-exclusive buttons form one group per parent widget: with the panel as parent every segment shared a
    // group and checking one unchecked the others (user 2026-11-27). Each frame is its own parent.
    auto *row = new SegmentFrame(*m_theme, this);
    row->setColumns(segmentColumns);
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
    auto *titleRow = new QHBoxLayout();
    titleRow->addWidget(groupLabel(tr("모드"), *m_theme, this));
    if (mode != nullptr) { // the line that sat under the mode buttons above the board until 2026-11-29
        m_modeHelp = helpButton(tr("모드"), modeHelp(mode->id), *m_theme, this);
        titleRow->addWidget(m_modeHelp);
    }
    titleRow->addStretch();
    host->addLayout(titleRow);
    std::vector<std::string> values;
    std::vector<QString> labels;
    for (const routine::ModeDefinition &each : module->modes) {
        values.push_back(each.id);
        labels.push_back(QString::fromStdString(each.name));
    }
    m_modes = addSegment(host, QString(), QString(), {values, labels}); // side by side, not a list (user 2026-12-03)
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
    host->addWidget(groupLabel(staged ? tr("단계") : tr("옵션"), *m_theme, this));
    buildRootSegment(host);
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

/// 루트 표시 / 숨김 / 루트만 (view.fretboard-root): the first step, so it leads the group.
void InspectorPanel::buildRootSegment(QVBoxLayout *into)
{
    static const std::map<std::string, QString> labels{{"show", tr("표시")},
                                                       {"hide", tr("숨김")},
                                                       {"only", tr("루트만")}};
    const auto allowed =
        nlohmann::json::parse(setting::info(setting::Key::ViewFretboardRoot).valuesJson, nullptr, false);
    std::vector<std::string> values;
    std::vector<QString> texts;
    for (const auto &v : allowed) {
        values.push_back(v.get<std::string>());
        texts.push_back(labels.at(values.back()));
    }
    m_root = addSegment(into, tr("루트"), optionHelp("root"), {values, texts});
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
    const QString title = tr("드랍 2");
    m_drop2 = addSegment(host, title, optionHelp("drop2"), {{"off", "on"}, {tr("끔"), tr("켬")}});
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
    layout->addWidget(groupLabel(tr("재생"), *m_theme, this));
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
    Segment segment = addSegment(host, optionTitle(name), optionHelp(name), {values, labels});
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
    const QWidget *host = groupHost(m_layout, *m_theme, this, true);
    auto *layout = qobject_cast<QVBoxLayout *>(host->layout());
    auto *titleRow = new QHBoxLayout();
    titleRow->addWidget(groupLabel(tr("연습할 키"), *m_theme, this));
    titleRow->addWidget(helpButton(tr("연습할 키"), optionHelp("keys"), *m_theme, this));
    titleRow->addStretch();
    layout->addLayout(titleRow);
    // One segment frame over the 4 x 3 grid (user 2026-12-03): the pill slides and drags between keys too.
    auto *grid = new SegmentFrame(*m_theme, this);
    grid->setColumns(keysPerRow);
    for (int i = 0; i < 12; ++i) {
        const theory::PitchClass key = circleOfFourths[static_cast<std::size_t>(i)];
        const QString name = fromView(theory::flatName(key));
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
    layout->addWidget(grid);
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
/// 악보 음표/타브/숨기기.
void InspectorPanel::buildViewGroup()
{
    const QWidget *host = groupHost(m_layout, *m_theme, this, false); // the last group: no rule under it
    auto *layout = qobject_cast<QVBoxLayout *>(host->layout());
    layout->addWidget(groupLabel(tr("보기"), *m_theme, this));
    const auto settingRow = [this, layout](const QString &label, const SettingSegment::Spec &spec) {
        segmentRow(layout, label, new SettingSegment(*m_settings, *m_theme, spec, this), *m_theme, this);
    };
    settingRow(tr("지판"),
               {setting::Key::ViewFretboardWhole,
                tr("지판"),
                {{nlohmann::json(false), tr("현재")}, {nlohmann::json(true), tr("전체 진행")}}});
    addLabelRows(layout);
    settingRow(tr("색"),
               {setting::Key::ViewFretboardColor,
                tr("색"),
                {{nlohmann::json("chord"), tr("코드")}, {nlohmann::json("degree"), tr("도수")}}});
    settingRow(tr("건반"),
               {setting::Key::ViewKeyboardStrip,
                tr("건반"),
                {{nlohmann::json(true), tr("켬")}, {nlohmann::json(false), tr("끔")}}});
    addScoreRow(layout);
    syncView();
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
                                       {nlohmann::json("custom"), tr("사용자")}}},
                                     this);
    QHBoxLayout *row = segmentRow(into, tr("라벨"), label, *m_theme, this);
    row->insertWidget(1, helpButton(tr("라벨"), optionHelp("label"), *m_theme, this));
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

/// 악보 음표 / 타브 / 숨기기 (user 2026-12-05, request 2): one choice over two settings, view.routine-staff and
/// view.score-strip, so hiding the strip is a third position rather than a second switch.
void InspectorPanel::addScoreRow(QVBoxLayout *into)
{
    auto *host = new SegmentFrame(*m_theme, this);
    m_scoreNotation = host->addButton(tr("음표"), tr("악보 음표"));
    m_scoreTab = host->addButton(tr("타브"), tr("악보 타브"));
    m_scoreHidden = host->addButton(tr("숨기기"), tr("악보 숨기기"));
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
    connect(m_scoreHidden, &QToolButton::clicked, this, [choose] {
        choose(nullptr);
    });
    segmentRow(into, tr("악보"), host, *m_theme, this);
}

void InspectorPanel::syncView()
{
    if (m_labelRows == nullptr) {
        return; // still building
    }
    m_labelRows->setVisible(m_settings->stringValue(setting::Key::ViewFretboardLabel) == QStringLiteral("custom"));
    const bool shown = m_settings->boolValue(setting::Key::ViewScoreStrip);
    const bool tab = m_settings->stringValue(setting::Key::ViewRoutineStaff) == QStringLiteral("tab");
    m_scoreNotation->setChecked(shown && !tab);
    m_scoreTab->setChecked(shown && tab);
    m_scoreHidden->setChecked(!shown);
}

} // namespace cc::ui
