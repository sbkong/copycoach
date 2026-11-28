// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/inspectorpanel.h"

#include "core/theory/pitch.h"
#include "ui/routine/routinehelp.h"
#include "ui/routine/routinesession.h"
#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <QGridLayout>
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

constexpr int keysPerRow = 6;
constexpr int segmentColumns = 4; // seven mode names do not fit one row of the dock (user 2026-11-28)
constexpr std::array<int, 12> circleOfFourths{0, 5, 10, 3, 8, 1, 6, 11, 4, 9, 2, 7}; // C F Bb Eb Ab Db Gb B E A D G

QString fromView(std::string_view view)
{
    return QString::fromUtf8(view.data(), static_cast<qsizetype>(view.size()));
}

QLabel *groupLabel(const QString &text, const Theme &theme, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setFont(theme.font(theme::TypeStyle::Caption));
    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, theme.color(theme::Token::ContentColorSecondary));
    label->setPalette(palette);
    return label;
}

QToolButton *segmentButton(const QString &label, QWidget *parent)
{
    auto *button = new QToolButton(parent);
    button->setText(label);
    button->setCheckable(true);
    button->setAutoExclusive(true);
    button->setAccessibleName(label);
    return button;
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
        {"up", QStringLiteral("↑")},
        {"down", QStringLiteral("↓")},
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

} // namespace

InspectorPanel::InspectorPanel(const Theme &theme, Settings &settings, RoutineSession &session, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_settings(&settings)
    , m_session(&session)
    , m_layout(new QVBoxLayout(this))
    , m_optionsHost(new QWidget(this))
{
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    m_layout->setContentsMargins(edge, edge, edge, edge);
    m_layout->setSpacing(theme.spacing(theme::Spacing::Control));
    // Top to bottom in the order the player decides (user 2026-11-28): which key, which options, then how
    // the fretboard draws it.
    buildKeyGrid();
    auto *optionsLayout = new QVBoxLayout(m_optionsHost);
    optionsLayout->setContentsMargins(0, 0, 0, 0);
    m_layout->addWidget(m_optionsHost);
    buildDisplayGroup();
    m_layout->addStretch();
    buildOptionGroups();
    syncDisplay();
    syncKeys();
    connect(m_settings, &Settings::valueChanged, this, [this](setting::Key) {
        syncDisplay();
        syncDrop2();
    });
    connect(m_session, &RoutineSession::slotsChanged, this, [this] {
        buildOptionGroups();
        syncKeys();
    });
}

/// Title (with its "?" when there is help) on one line, the buttons on the next: a row never runs past the
/// dock's edge, and the dock scrolls (user 2026-11-27).
InspectorPanel::Segment InspectorPanel::addSegment(QVBoxLayout *into,
                                                   const QString &title,
                                                   const QString &help,
                                                   const std::vector<std::string> &values,
                                                   const std::vector<QString> &labels)
{
    Segment segment;
    segment.values = values;
    auto *titleRow = new QHBoxLayout();
    titleRow->addWidget(groupLabel(title, *m_theme, this));
    if (!help.isEmpty()) {
        titleRow->addWidget(helpButton(title, help, *m_theme, this));
    }
    titleRow->addStretch();
    into->addLayout(titleRow);
    // Auto-exclusive buttons form one group per parent widget: with the panel as parent every segment shared a
    // group and checking one unchecked the others (user 2026-11-27). Each row is its own parent.
    auto *row = new QWidget(this);
    auto *buttons = new QGridLayout(row);
    buttons->setContentsMargins(0, 0, 0, 0);
    const int columns = std::min(static_cast<int>(values.size()), segmentColumns);
    for (std::size_t i = 0; i < values.size(); ++i) {
        QToolButton *button = segmentButton(labels[i], row);
        buttons->addWidget(button, static_cast<int>(i) / columns, static_cast<int>(i) % columns);
        segment.buttons.push_back(button);
    }
    buttons->setColumnStretch(columns, 1);
    into->addWidget(row);
    return segment;
}

void InspectorPanel::buildDisplaySegment(setting::Key key, const QString &title, const std::string &helpName)
{
    static const std::map<std::string, QString> labels{{"degree", tr("도수")},
                                                       {"name", tr("음이름")},
                                                       {"chord", tr("코드")},
                                                       {"show", tr("표시")},
                                                       {"hide", tr("숨김")},
                                                       {"only", tr("루트만")}};
    const auto allowed = nlohmann::json::parse(setting::info(key).valuesJson, nullptr, false);
    std::vector<std::string> values;
    std::vector<QString> texts;
    for (const auto &v : allowed) {
        values.push_back(v.get<std::string>());
        texts.push_back(labels.at(values.back()));
    }
    Segment segment = addSegment(m_layout, title, optionHelp(helpName), values, texts);
    for (std::size_t i = 0; i < segment.buttons.size(); ++i) {
        connect(segment.buttons[i], &QToolButton::clicked, this, [this, key, value = values[i]] {
            m_settings->setValue(key, nlohmann::json(value));
        });
    }
    m_display[key] = std::move(segment);
}

void InspectorPanel::buildDisplayGroup()
{
    m_layout->addWidget(groupLabel(tr("지판 표시"), *m_theme, this));
    buildDisplaySegment(setting::Key::ViewFretboardLabel, tr("라벨"), "label");
    buildDisplaySegment(setting::Key::ViewFretboardColor, tr("색"), "color");
    buildDisplaySegment(setting::Key::ViewFretboardRoot, tr("루트"), "root");
}

void InspectorPanel::syncDisplay()
{
    for (auto &[key, segment] : m_display) {
        const std::string current = m_settings->value(key).get<std::string>();
        for (std::size_t i = 0; i < segment.buttons.size(); ++i) {
            segment.buttons[i]->setChecked(segment.values[i] == current);
        }
    }
}

namespace
{

void clearRow(QLayout *row)
{
    while (const QLayoutItem *child = row->takeAt(0)) {
        delete child->widget();
        delete child;
    }
}

} // namespace

void InspectorPanel::clearOptionGroups()
{
    QLayout *host = m_optionsHost->layout();
    while (QLayoutItem *item = host->takeAt(0)) {
        if (QLayout *row = item->layout()) { // a title row
            clearRow(row);
        }
        delete item->widget(); // a button row (nullptr for a layout item)
        delete item;
    }
    m_options.clear();
    m_drop2 = {};
}

void InspectorPanel::buildOptionGroups()
{
    clearOptionGroups();
    const routine::ModeDefinition *mode = m_session->mode();
    if (mode == nullptr) {
        return;
    }
    for (const auto &[name, values] : mode->options) {
        addOptionSegment(name, values);
    }
    if (mode->options.contains("upper")) {
        addDrop2Segment();
    }
    syncOptions();
}

/// Drop 2 is not a mode option: routine-spec.md 2.4 defines it as root hidden + upper on, which took two clicks in
/// two groups and so had no visible home (user 2026-11-27). This switch sets both; changing either one by hand
/// flips it back.
void InspectorPanel::addDrop2Segment()
{
    auto *host = qobject_cast<QVBoxLayout *>(m_optionsHost->layout());
    const QString title = tr("드랍 2");
    m_drop2 = addSegment(host, title, optionHelp("drop2"), {"off", "on"}, {tr("끔"), tr("켬")});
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

void InspectorPanel::addOptionSegment(const std::string &name, const std::vector<std::string> &values)
{
    auto *host = qobject_cast<QVBoxLayout *>(m_optionsHost->layout());
    std::vector<QString> labels;
    labels.reserve(values.size());
    for (const std::string &value : values) {
        labels.push_back(optionLabel(name, value));
    }
    Segment segment = addSegment(host, optionTitle(name), optionHelp(name), values, labels);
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
    auto *titleRow = new QHBoxLayout();
    titleRow->addWidget(groupLabel(tr("연습할 키"), *m_theme, this));
    titleRow->addWidget(helpButton(tr("연습할 키"), optionHelp("keys"), *m_theme, this));
    titleRow->addStretch();
    m_layout->addLayout(titleRow);
    auto *grid = new QGridLayout();
    grid->setSpacing(m_theme->spacing(theme::Spacing::Unit));
    for (int i = 0; i < 12; ++i) {
        const theory::PitchClass key = circleOfFourths[static_cast<std::size_t>(i)];
        auto *button = new QToolButton(this);
        button->setText(fromView(theory::flatName(key)));
        button->setCheckable(true);
        button->setAccessibleName(tr("키 %1").arg(button->text()));
        if (std::ranges::find(m_session->todayPlan().keys, key) != m_session->todayPlan().keys.end()) {
            button->setFont(m_theme->font(theme::TypeStyle::BodyStrong)); // today's two keys stand out
            button->setToolTip(tr("오늘 루틴의 키"));
        }
        grid->addWidget(button, i / keysPerRow, i % keysPerRow);
        connect(button, &QToolButton::clicked, this, [this, key] {
            m_session->setCurrentKey(key);
        });
        m_keyButtons.push_back(button);
    }
    m_layout->addLayout(grid);
}

void InspectorPanel::syncKeys()
{
    for (int i = 0; i < 12; ++i) {
        const theory::PitchClass key = circleOfFourths[static_cast<std::size_t>(i)];
        m_keyButtons[static_cast<std::size_t>(i)]->setChecked(key == m_session->state().currentKey);
    }
}

} // namespace cc::ui
