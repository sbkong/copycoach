// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/adjustdialog.h"

#include "core/routine/definition.h"
#include "core/theory/pitch.h"
#include "generated/settingkeys.h"
#include "ui/routine/optionnames.h"
#include "ui/routine/routinetimer.h"
#include "ui/shell/settings.h"
#include "ui/theme/divider.h"
#include "ui/theme/ink.h"
#include "ui/theme/segmentframe.h"
#include "ui/theme/theme.h"

#include <QCheckBox>
#include <QDate>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <array>

namespace cc::ui
{

namespace
{

constexpr int secondsPerMinute = 60;
constexpr int maxTimerMinutes = 120; // the same range as 환경설정 › 연습
constexpr int keysToday = 2;
constexpr int dialogWidth = 680;
constexpr const char *scaleModuleId = "01";
constexpr const char *scaleModeOption = "mode";
constexpr std::array<theory::PitchClass, 12> circleOfFourths{0, 5, 10, 3, 8, 1, 6, 11, 4, 9, 2, 7};

QString fromView(std::string_view text)
{
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

QLabel *styled(const QString &text, theme::TypeStyle style, const Theme &theme, bool secondary, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setFont(theme.font(style));
    label->setWordWrap(true);
    if (secondary) {
        bindInk(label, QPalette::WindowText, theme::Token::ContentColorSecondary, theme);
    }
    return label;
}

/// A label + segment row ("선법  (도리안) 프리지안 ...").
void addRow(QVBoxLayout *into, const QString &label, QWidget *segment, const Theme &theme, QWidget *parent)
{
    auto *row = new QHBoxLayout();
    row->setSpacing(theme.spacing(theme::Spacing::Control));
    QLabel *name = styled(label, theme::TypeStyle::Body, theme, true, parent);
    name->setMinimumWidth(theme.spacing(theme::Spacing::TargetMin) * 2);
    row->addWidget(name, 0, Qt::AlignTop);
    row->addWidget(segment);
    row->addStretch();
    into->addLayout(row);
}

/// Every row of the host: the row layouts (their widgets are not freed with them) and then the widgets, which
/// otherwise stayed painted under the next mode's rows (user 2026-12-06 screenshot).
void clearChildren(QWidget *host)
{
    while (QLayoutItem *child = host->layout()->takeAt(0)) {
        delete child;
    }
    for (QWidget *widget : host->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
        delete widget;
    }
}

/// The machine values of the checked buttons, oldest check first.
std::vector<std::string> checkedValues(const SegmentFrame *frame)
{
    std::vector<std::string> values;
    if (frame != nullptr) {
        for (const QToolButton *button : frame->checkedButtons()) {
            values.push_back(button->property("value").toString().toStdString());
        }
    }
    return values;
}

void checkValue(const SegmentFrame *frame, const QString &value)
{
    for (QToolButton *button : frame->buttons()) {
        if (button->property("value").toString() == value) {
            button->setChecked(true);
        }
    }
}

} // namespace

AdjustDialog::AdjustDialog(const Theme &theme,
                           Settings &settings,
                           RoutineSession &session,
                           RoutineTimerController &timer,
                           QWidget *parent)
    : QDialog(parent)
    , m_theme(&theme)
    , m_settings(&settings)
    , m_session(&session)
    , m_timer(&timer)
{
    setWindowTitle(tr("오늘 조정"));
    setMinimumWidth(dialogWidth);
    auto *layout = new QVBoxLayout(this);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    layout->setContentsMargins(edge, edge, edge, edge);
    layout->setSpacing(theme.spacing(theme::Spacing::Control));
    buildHead(layout);
    buildKeys(layout);
    for (const routine::ModuleDefinition &module : m_session->definition().modules) {
        buildBlock(layout, module);
    }
    buildFooter(layout);
    loadFromState();
}

/// "목요일 루틴 조정" and what the dialog does and does not change.
void AdjustDialog::buildHead(QVBoxLayout *into)
{
    const QString day = QLocale(QLocale::Korean).dayName(QDate::currentDate().dayOfWeek(), QLocale::LongFormat);
    const bool review = m_session->todayPlan().review;
    into->addWidget(styled(review ? tr("%1 복습 조정").arg(day) : tr("%1 루틴 조정").arg(day),
                           theme::TypeStyle::Title,
                           *m_theme,
                           false,
                           this));
    into->addWidget(styled(tr("오늘만 적용됩니다. 내일은 요일 루틴으로 돌아갑니다."),
                           theme::TypeStyle::Caption,
                           *m_theme,
                           true,
                           this));
}

/// 키: the twelve keys in fourths, up to two circled; the first checked is today's first key.
void AdjustDialog::buildKeys(QVBoxLayout *into)
{
    auto *title = new QHBoxLayout();
    title->setSpacing(m_theme->spacing(theme::Spacing::Control));
    title->addWidget(styled(tr("키"), theme::TypeStyle::BodyStrong, *m_theme, false, this));
    title->addWidget(styled(tr("두 개"), theme::TypeStyle::Caption, *m_theme, true, this));
    title->addStretch();
    into->addLayout(title);
    into->addWidget(makeDivider(*m_theme, this));
    m_keys = new SegmentFrame(*m_theme, this);
    m_keys->setMaxChecked(keysToday);
    for (const theory::PitchClass key : circleOfFourths) {
        const QString name = fromView(theory::flatName(key));
        QToolButton *button = m_keys->addButton(name, tr("조정 키 %1").arg(name));
        button->setProperty("value", static_cast<int>(key));
    }
    into->addWidget(m_keys);
}

void AdjustDialog::buildBlock(QVBoxLayout *into, const routine::ModuleDefinition &module)
{
    Block block;
    block.id = module.id;
    buildBlockTitle(block, into, module);
    buildModes(block, into, module);
    block.optionsHost = new QWidget(this);
    auto *options = new QVBoxLayout(block.optionsHost);
    options->setContentsMargins(0, 0, 0, 0);
    options->setSpacing(m_theme->spacing(theme::Spacing::Unit));
    into->addWidget(block.optionsHost);
    m_blocks.push_back(std::move(block));
}

/// [✓] 스케일 ............ 분 [10]
void AdjustDialog::buildBlockTitle(Block &block, QVBoxLayout *into, const routine::ModuleDefinition &module)
{
    const QString id = QString::fromStdString(module.id);
    auto *title = new QHBoxLayout();
    title->setSpacing(m_theme->spacing(theme::Spacing::Control));
    block.include = new QCheckBox(this);
    block.include->setAccessibleName(tr("조정 포함 %1").arg(id));
    block.include->setToolTip(tr("오늘 연습에 포함"));
    title->addWidget(block.include);
    title->addWidget(styled(QString::fromStdString(module.name), theme::TypeStyle::BodyStrong, *m_theme, false, this));
    title->addStretch();
    title->addWidget(styled(tr("분"), theme::TypeStyle::Caption, *m_theme, true, this));
    block.minutes = new QSpinBox(this);
    block.minutes->setRange(1, maxTimerMinutes);
    block.minutes->setAccessibleName(tr("조정 분 %1").arg(id));
    title->addWidget(block.minutes);
    into->addLayout(title);
    into->addWidget(makeDivider(*m_theme, this));
}

/// 모드: only when the module has more than one; a check builds that mode's options under it.
void AdjustDialog::buildModes(Block &block, QVBoxLayout *into, const routine::ModuleDefinition &module)
{
    if (module.modes.size() < 2) {
        return;
    }
    block.modes = new SegmentFrame(*m_theme, this);
    for (const routine::ModeDefinition &mode : module.modes) {
        addModeButton(block, module.id, mode);
    }
    addRow(into, tr("모드"), block.modes, *m_theme, this);
}

void AdjustDialog::addModeButton(Block &block, const std::string &moduleId, const routine::ModeDefinition &mode)
{
    const QString name = QString::fromStdString(mode.name);
    QToolButton *button = block.modes->addButton(name, tr("조정 모드 %1").arg(name));
    button->setProperty("value", QString::fromStdString(mode.id));
    connect(button, &QToolButton::toggled, this, [this, moduleId, modeId = mode.id](bool on) {
        if (on) {
            showMode(moduleId, modeId);
        }
    });
}

void AdjustDialog::showMode(const std::string &moduleId, const std::string &modeId)
{
    const auto block = std::ranges::find(m_blocks, moduleId, &Block::id);
    const auto def = std::ranges::find(m_session->definition().modules, moduleId, &routine::ModuleDefinition::id);
    if (block == m_blocks.end() || def == m_session->definition().modules.end()) {
        return;
    }
    const auto mode = std::ranges::find(def->modes, modeId, &routine::ModeDefinition::id);
    if (mode != def->modes.end()) {
        buildOptions(*block, *mode);
        loadBlock(*block);
    }
}

/// The mode's options as rows; module 01's "mode" becomes the two-choice 선법 with its pairing note.
void AdjustDialog::buildOptions(Block &block, const routine::ModeDefinition &mode)
{
    clearChildren(block.optionsHost);
    block.options.clear();
    block.shownMode = mode.id;
    if (block.id == scaleModuleId) {
        m_scaleModes = nullptr;
    }
    for (const auto &[name, values] : mode.options) {
        block.options[name] = addOptionRow(block, name, values);
    }
}

SegmentFrame *AdjustDialog::addOptionRow(Block &block, const std::string &name, const std::vector<std::string> &values)
{
    auto *layout = qobject_cast<QVBoxLayout *>(block.optionsHost->layout());
    const bool scale = block.id == scaleModuleId && name == scaleModeOption;
    auto *frame = new SegmentFrame(*m_theme, block.optionsHost);
    if (scale) {
        frame->setMaxChecked(keysToday);
        m_scaleModes = frame;
    }
    for (const std::string &value : values) {
        const QString label = optionLabel(name, value);
        QToolButton *button = frame->addButton(label, tr("조정 %1 %2").arg(optionTitle(name), label));
        button->setProperty("value", QString::fromStdString(value));
    }
    addRow(layout, optionTitle(name), frame, *m_theme, block.optionsHost);
    if (scale) {
        auto *note = styled(tr("두 개까지. 첫째 키는 첫째 선법, 둘째 키는 둘째 선법으로 연습합니다."),
                            theme::TypeStyle::Caption,
                            *m_theme,
                            true,
                            block.optionsHost);
        note->setContentsMargins(m_theme->spacing(theme::Spacing::TargetMin) * 2, 0, 0, 0);
        layout->addWidget(note);
    }
    return frame;
}

/// [요일 루틴으로] ........ [취소] [적용]
void AdjustDialog::buildFooter(QVBoxLayout *into)
{
    auto *footer = new QHBoxLayout();
    auto *plan = new QPushButton(tr("요일 루틴으로"), this);
    plan->setAccessibleName(tr("요일 루틴으로"));
    plan->setToolTip(tr("오늘 요일의 키와 선법"));
    connect(plan, &QPushButton::clicked, this, &AdjustDialog::loadPlan);
    footer->addWidget(plan);
    footer->addStretch();
    auto *cancel = new QPushButton(tr("취소"), this);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    footer->addWidget(cancel);
    auto *apply = new QPushButton(tr("적용"), this);
    apply->setAccessibleName(tr("조정 적용"));
    apply->setDefault(true);
    connect(apply, &QPushButton::clicked, this, &QDialog::accept);
    footer->addWidget(apply);
    into->addSpacing(m_theme->spacing(theme::Spacing::ContentArea));
    into->addLayout(footer);
}

/// The session's state and the two practice settings into the controls.
void AdjustDialog::loadFromState()
{
    const routine::RoutineState &state = m_session->state();
    for (std::size_t i = 0; i < state.keys.size() && i < keysToday; ++i) {
        checkValue(m_keys, QString::number(static_cast<int>(state.keys[i])));
    }
    const nlohmann::json enabled = m_settings->value(setting::Key::PracticeModuleEnabled);
    for (std::size_t i = 0; i < m_blocks.size(); ++i) {
        Block &block = m_blocks[i];
        block.include->setChecked(!enabled.is_array() || enabled.size() <= i || enabled[i].get<bool>());
        block.minutes->setValue(m_timer->lengthSeconds(static_cast<int>(i)) / secondsPerMinute);
        const std::string modeId = chosenMode(block);
        if (block.modes != nullptr) {
            checkValue(block.modes, QString::fromStdString(modeId)); // builds + loads the options
        } else if (const routine::ModuleDefinition *module = m_session->module(); module != nullptr) {
            const auto def =
                std::ranges::find(m_session->definition().modules, block.id, &routine::ModuleDefinition::id);
            buildOptions(block, def->modes.front());
            loadBlock(block);
        }
    }
}

/// The module's remembered mode, the live one for the current module, else its first.
std::string AdjustDialog::chosenMode(const Block &block) const
{
    const routine::RoutineState &state = m_session->state();
    if (const auto it = state.moduleModes.find(block.id); it != state.moduleModes.end()) {
        return it->second;
    }
    if (block.id == state.moduleId) {
        return state.modeId;
    }
    const auto def = std::ranges::find(m_session->definition().modules, block.id, &routine::ModuleDefinition::id);
    return def->modes.empty() ? std::string() : def->modes.front().id;
}

/// The shown mode's remembered options (the live ones for the current mode) into its rows.
void AdjustDialog::loadBlock(Block &block)
{
    const routine::RoutineState &state = m_session->state();
    std::map<std::string, std::string> values;
    if (const auto it = state.modeOptions.find(block.shownMode); it != state.modeOptions.end()) {
        values = it->second;
    }
    if (block.shownMode == state.modeId) {
        values = state.options;
    }
    for (auto &[name, frame] : block.options) {
        if (block.id == scaleModuleId && name == scaleModeOption) {
            const auto single = values.find(name);
            loadScaleModes(state.scaleModeByKey, single == values.end() ? std::string() : single->second);
        } else if (const auto value = values.find(name); value != values.end()) {
            checkValue(frame, QString::fromStdString(value->second));
        }
        if (frame->checkedButtons().empty() && !frame->buttons().empty()) {
            frame->buttons().front()->setChecked(true); // the definition's default is its first value
        }
    }
}

/// The pairing in key order; without one, the single remembered mode.
void AdjustDialog::loadScaleModes(const std::map<theory::PitchClass, std::string> &byKey, const std::string &single)
{
    if (m_scaleModes == nullptr) {
        return;
    }
    for (QToolButton *button : m_scaleModes->buttons()) {
        button->setChecked(false);
    }
    bool any = false;
    for (const theory::PitchClass key : checkedKeys()) {
        if (const auto it = byKey.find(key); it != byKey.end()) {
            checkValue(m_scaleModes, QString::fromStdString(it->second));
            any = true;
        }
    }
    if (!any && !single.empty()) {
        checkValue(m_scaleModes, QString::fromStdString(single));
    }
}

void AdjustDialog::loadPlan()
{
    const theory::WeekdayPlan &plan = m_session->todayPlan();
    for (QToolButton *button : m_keys->buttons()) {
        button->setChecked(false);
    }
    for (const theory::PitchClass key : plan.keys) {
        checkValue(m_keys, QString::number(static_cast<int>(key)));
    }
    if (!plan.review) {
        loadScaleModes({}, std::to_string(plan.mode));
    }
}

std::vector<theory::PitchClass> AdjustDialog::checkedKeys() const
{
    std::vector<theory::PitchClass> keys;
    for (const QToolButton *button : m_keys->checkedButtons()) {
        keys.push_back(static_cast<theory::PitchClass>(button->property("value").toInt()));
    }
    return keys;
}

/// Keys in check order; one scale mode serves both keys, two pair by position; each block's mode and the
/// shown mode's option values.
TodayAdjustment AdjustDialog::adjustment() const
{
    TodayAdjustment result;
    result.keys = checkedKeys();
    const std::vector<std::string> scaleModes = checkedValues(m_scaleModes);
    for (std::size_t i = 0; i < result.keys.size() && !scaleModes.empty(); ++i) {
        result.scaleModeByKey[result.keys[i]] = scaleModes[std::min(i, scaleModes.size() - 1)];
    }
    for (const Block &block : m_blocks) {
        blockAdjustment(block, result);
    }
    return result;
}

/// The block's mode and the first checked value of each of its option rows.
void AdjustDialog::blockAdjustment(const Block &block, TodayAdjustment &into)
{
    if (block.shownMode.empty()) {
        return;
    }
    into.moduleModes[block.id] = block.shownMode;
    for (const auto &[name, frame] : block.options) {
        const std::vector<std::string> values = checkedValues(frame);
        if (!values.empty()) {
            into.modeOptions[block.shownMode][name] = values.front();
        }
    }
}

void AdjustDialog::writeSettings() const
{
    nlohmann::json enabled = nlohmann::json::array();
    nlohmann::json minutes = nlohmann::json::array();
    for (const Block &block : m_blocks) {
        enabled.push_back(block.include->isChecked());
        minutes.push_back(block.minutes->value());
    }
    m_settings->setValue(setting::Key::PracticeModuleEnabled, enabled);
    m_settings->setValue(setting::Key::PracticeTimerMinutes, minutes);
}

void AdjustDialog::accept()
{
    m_session->applyAdjustment(adjustment());
    writeSettings();
    QDialog::accept();
}

SegmentFrame *AdjustDialog::keyFrame() const
{
    return m_keys;
}

SegmentFrame *AdjustDialog::scaleModeFrame() const
{
    return m_scaleModes;
}

const AdjustDialog::Block *AdjustDialog::blockOf(const std::string &moduleId) const
{
    const auto it = std::ranges::find(m_blocks, moduleId, &Block::id);
    return it == m_blocks.end() ? nullptr : &*it;
}

QCheckBox *AdjustDialog::includeBox(int module) const
{
    return m_blocks[static_cast<std::size_t>(module)].include;
}

QSpinBox *AdjustDialog::minutesBox(int module) const
{
    return m_blocks[static_cast<std::size_t>(module)].minutes;
}

SegmentFrame *AdjustDialog::modeFrame(const std::string &moduleId) const
{
    const Block *block = blockOf(moduleId);
    return block == nullptr ? nullptr : block->modes;
}

SegmentFrame *AdjustDialog::optionFrame(const std::string &moduleId, const std::string &name) const
{
    const Block *block = blockOf(moduleId);
    if (block == nullptr) {
        return nullptr;
    }
    const auto it = block->options.find(name);
    return it == block->options.end() ? nullptr : it->second;
}

} // namespace cc::ui
