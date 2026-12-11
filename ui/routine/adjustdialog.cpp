// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/adjustdialog.h"

#include "core/routine/definition.h"
#include "core/theory/pitch.h"
#include "generated/settingkeys.h"
#include "ui/routine/modulesettings.h"
#include "ui/routine/optionnames.h"
#include "ui/routine/routinetimer.h"
#include "ui/routine/todaypanel.h"
#include "ui/shell/settings.h"
#include "ui/theme/divider.h"
#include "ui/theme/ink.h"
#include "ui/theme/segmentframe.h"
#include "ui/theme/theme.h"

#include <QCheckBox>
#include <QDate>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <array>

namespace cc::ui
{

namespace
{

constexpr int secondsPerMinute = 60;
constexpr int keysToday = 2;
constexpr int dialogWidth = 680;
constexpr int fallbackScreenHeight = 720; // the window's design height (PLAN section 4-3), when no screen is known
constexpr int windowFrameAllowance = 56; // the title bar and a little air under the dialog
constexpr int minBodyHeight = 240;
constexpr const char *scaleModuleId = "01";
constexpr const char *scaleModeOption = "mode";
constexpr std::array<theory::PitchClass, 12> circleOfFourths{0, 5, 10, 3, 8, 1, 6, 11, 4, 9, 2, 7};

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
    // a title of three words keeps its first two together ("낮은 줄" + "음"): three lines do not fit the row
    QString text = label;
    if (text.count(QLatin1Char(' ')) >= 2) {
        text.replace(text.indexOf(QLatin1Char(' ')), 1, QChar(QChar::Nbsp));
    }
    QLabel *name = styled(text, theme::TypeStyle::Body, theme, true, parent);
    name->setMinimumWidth(theme.spacing(theme::Spacing::TargetMin) * 2);
    row->addWidget(name, 0, Qt::AlignTop);
    row->addWidget(segment);
    row->addStretch();
    into->addLayout(row);
}

/// Every row of the host: the row layouts (their widgets are not freed with them) and then the widgets, which
/// otherwise stayed painted under the next mode's rows (user 2026-12-06 screenshot).
void clearChildren(const QWidget *host)
{
    while (const QLayoutItem *child = host->layout()->takeAt(0)) {
        delete child;
    }
    for (const QWidget *widget : host->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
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
    setWindowTitle(tr("루틴 편집"));
    setMinimumWidth(dialogWidth + style()->pixelMetric(QStyle::PM_ScrollBarExtent));
    auto *layout = new QVBoxLayout(this);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    layout->setContentsMargins(edge, edge, edge, edge);
    layout->setSpacing(theme.spacing(theme::Spacing::Control));
    buildHead(layout);
    QVBoxLayout *body = buildBody(layout);
    buildKeys(body);
    for (const routine::ModuleDefinition &module : m_session->definition().modules) {
        buildBlock(body, module);
    }
    body->addStretch(); // a mode with fewer rows leaves the gap at the bottom, not between rows (user 2026-12-06)
    buildFooter(layout);
    loadFromState();
    fitBody();
}

/// The keys and the module blocks scroll between the title and the buttons: with four modules the dialog was taller
/// than the 720 px window it belongs to (2026-12-10), and more modules are coming.
QVBoxLayout *AdjustDialog::buildBody(QVBoxLayout *into)
{
    m_body = new QScrollArea(this);
    m_body->setFrameShape(QFrame::NoFrame);
    m_body->setWidgetResizable(true);
    m_body->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_body->viewport()->setAutoFillBackground(false);
    auto *content = new QWidget(m_body);
    content->setAutoFillBackground(false);
    auto *body = new QVBoxLayout(content);
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(m_theme->spacing(theme::Spacing::Control));
    m_body->setWidget(content);
    into->addWidget(m_body, 1);
    return body;
}

/// The body as tall as its content, up to what the screen leaves for the dialog; past that it scrolls.
void AdjustDialog::fitBody()
{
    if (m_body == nullptr) {
        return; // a check toggled while the dialog is still being built
    }
    const QScreen *shown = screen() != nullptr ? screen() : QGuiApplication::primaryScreen();
    const int available = shown != nullptr ? shown->availableGeometry().height() : fallbackScreenHeight;
    m_body->setMinimumHeight(0); // measured afresh: a module checked or unchecked changes the content's height
    layout()->activate();
    m_body->widget()->layout()->activate();
    const int chrome = sizeHint().height() - m_body->sizeHint().height(); // the title, the buttons, the margins
    const int room = available - windowFrameAllowance - chrome;
    m_body->setMinimumHeight(std::clamp(m_body->widget()->sizeHint().height(), 0, std::max(room, minBodyHeight)));
    // wide enough for the content beside a scroll bar: the bar must not cover the minutes at the right edge
    const QMargins edges = layout()->contentsMargins();
    const int scrollBar = style()->pixelMetric(QStyle::PM_ScrollBarExtent);
    const int needed = m_body->widget()->minimumSizeHint().width() + scrollBar + edges.left() + edges.right();
    setMinimumWidth(std::max(dialogWidth + scrollBar, needed));
    if (isVisible()) {
        resize(width(), sizeHint().height()); // follow the content both ways, not only when it grows
    }
}

/// "루틴 편집": the title line.
void AdjustDialog::buildHead(QVBoxLayout *into)
{
    into->addWidget(styled(tr("루틴 편집"), theme::TypeStyle::Title, *m_theme, false, this));
    // no "오늘만 적용됩니다" line (user 2026-12-07): the title alone
}

/// 키: the twelve keys in fourths, up to two circled; the first checked is today's first key.
void AdjustDialog::buildKeys(QVBoxLayout *into)
{
    auto *title = new QHBoxLayout();
    title->setSpacing(m_theme->spacing(theme::Spacing::Control));
    title->addWidget(styled(tr("키"), theme::TypeStyle::BodyStrong, *m_theme, false, this));
    title->addStretch();
    into->addLayout(title);
    into->addWidget(makeDivider(*m_theme, this));
    m_keys = new SegmentFrame(*m_theme, this);
    m_keys->setMaxChecked(keysToday);
    for (const theory::PitchClass key : circleOfFourths) {
        const QString name = keyLabel(key);
        QToolButton *button = m_keys->addButton(name, tr("편집 키 %1").arg(name));
        button->setProperty("value", static_cast<int>(key));
    }
    into->addWidget(m_keys);
}

void AdjustDialog::buildBlock(QVBoxLayout *into, const routine::ModuleDefinition &module)
{
    Block block;
    block.id = module.id;
    buildBlockTitle(block, into, module);
    // the mode and its options: shown only for a module that is in the routine (user 2026-12-11), so the dialog
    // lists every module but spends its height on the ones being practised
    block.details = new QWidget(this);
    auto *details = new QVBoxLayout(block.details);
    details->setContentsMargins(0, 0, 0, 0);
    details->setSpacing(into->spacing());
    buildModes(block, details, module);
    block.optionsHost = new QWidget(block.details);
    auto *options = new QVBoxLayout(block.optionsHost);
    options->setContentsMargins(0, 0, 0, 0);
    options->setSpacing(m_theme->spacing(theme::Spacing::Unit));
    details->addWidget(block.optionsHost);
    into->addWidget(block.details);
    connect(block.include,
            &QCheckBox::toggled,
            this,
            [this, details = block.details, minutes = block.minutes](bool on) {
                details->setVisible(on);
                minutes->setVisible(on);
                fitBody();
            });
    m_blocks.push_back(std::move(block));
}

/// [✓] 스케일 ............ 분 [10]
void AdjustDialog::buildBlockTitle(Block &block, QVBoxLayout *into, const routine::ModuleDefinition &module)
{
    const QString id = QString::fromStdString(module.id);
    auto *title = new QHBoxLayout();
    title->setSpacing(m_theme->spacing(theme::Spacing::Control));
    block.include = new QCheckBox(this);
    block.include->setAccessibleName(tr("편집 포함 %1").arg(id));
    block.include->setToolTip(tr("오늘 연습에 포함"));
    title->addWidget(block.include);
    title->addWidget(styled(QString::fromStdString(module.name), theme::TypeStyle::BodyStrong, *m_theme, false, this));
    title->addStretch();
    block.minutes = new MinutesButton(*m_theme, this); // the dock's dashed number + menu (user 2026-12-07)
    block.minutes->setAccessibleName(tr("편집 분 %1").arg(id));
    connect(block.minutes->menu(), &QMenu::triggered, block.minutes, [button = block.minutes](const QAction *action) {
        button->setMinutes(action->data().toInt());
    });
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
    addRow(into, module.id == scaleModuleId ? tr("운지 패턴") : tr("모드"), block.modes, *m_theme, this);
}

void AdjustDialog::addModeButton(Block &block, const std::string &moduleId, const routine::ModeDefinition &mode)
{
    const QString name = QString::fromStdString(mode.name);
    QToolButton *button = block.modes->addButton(name, tr("편집 모드 %1").arg(name));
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
        m_scaleModes = frame; // one mode for the day (user 2026-12-06: "선법은 한 개만"), one row: the dialog is wide
    }
    for (const std::string &value : values) {
        const QString label = optionLabel(name, value);
        QToolButton *button = frame->addButton(label, tr("편집 %1 %2").arg(optionTitle(name), label));
        button->setProperty("value", QString::fromStdString(value));
    }
    addRow(layout, optionTitle(name), frame, *m_theme, block.optionsHost);
    return frame;
}

/// [되돌리기] ........ [취소] [적용]
void AdjustDialog::buildFooter(QVBoxLayout *into)
{
    auto *footer = new QHBoxLayout();
    auto *plan = new QPushButton(tr("되돌리기"), this); // 되돌리기, not 요일 루틴으로 (user 2026-12-07)
    plan->setAccessibleName(tr("되돌리기"));
    plan->setToolTip(tr("오늘 요일의 키와 선법으로"));
    connect(plan, &QPushButton::clicked, this, &AdjustDialog::loadPlan);
    footer->addWidget(plan);
    footer->addStretch();
    auto *cancel = new QPushButton(tr("취소"), this);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    footer->addWidget(cancel);
    auto *apply = new QPushButton(tr("적용"), this);
    apply->setAccessibleName(tr("편집 적용"));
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
    for (std::size_t i = 0; i < m_blocks.size(); ++i) {
        Block &block = m_blocks[i];
        block.include->setChecked(moduleEnabled(*m_settings, static_cast<int>(i)));
        block.details->setVisible(block.include->isChecked()); // an unchecked box emits nothing on load
        block.minutes->setVisible(block.include->isChecked());
        block.minutes->setMinutes(m_timer->lengthSeconds(static_cast<int>(i)) / secondsPerMinute);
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

/// The remembered mode; a pairing saved by an older state gives the first key's mode.
void AdjustDialog::loadScaleModes(const std::map<theory::PitchClass, std::string> &byKey, const std::string &single)
{
    if (m_scaleModes == nullptr) {
        return;
    }
    std::string mode = single;
    for (const theory::PitchClass key : checkedKeys()) {
        if (const auto it = byKey.find(key); it != byKey.end() && mode.empty()) {
            mode = it->second;
        }
    }
    if (!mode.empty()) {
        checkValue(m_scaleModes, QString::fromStdString(mode));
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

/// Keys in check order; each block's mode and the shown mode's option values (the scale mode is module 01's
/// "mode" row, one for the day; no pairing by key since 2026-12-06 night).
TodayAdjustment AdjustDialog::adjustment() const
{
    TodayAdjustment result;
    result.keys = checkedKeys();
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
    for (std::size_t i = 0; i < m_blocks.size(); ++i) {
        setModuleEnabled(*m_settings, static_cast<int>(i), m_blocks[i].include->isChecked());
        setModuleMinutes(*m_settings, static_cast<int>(i), m_blocks[i].minutes->minutes());
    }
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

MinutesButton *AdjustDialog::minutesBox(int module) const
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
