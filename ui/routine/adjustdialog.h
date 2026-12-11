// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "ui/routine/routinesession.h"

#include <QDialog>

#include <map>
#include <string>
#include <vector>

class QCheckBox;
class QLabel;
class QScrollArea;
class QVBoxLayout;

// 루틴 편집 (user 2026-12-06 as 오늘 조정; mockup routine-chalk-3.html #adjust): one page that sets today's keys (two),
// and per module whether it is in today (practice.module-enabled), its minutes (practice.timer-minutes), its
// mode and that mode's options. Module 01's scale mode is one choice (2026-12-06 night). It holds for today
// only: on another day the app returns to the
// weekday plan (RoutineSession::applyTodayPlan). The fourth dialog kind, by the user's request.
namespace cc::routine
{
struct ModeDefinition;
struct ModuleDefinition;
} // namespace cc::routine

namespace cc::ui
{

class MinutesButton;
class RoutineTimerController;
class SegmentFrame;
class Settings;
class Theme;

class AdjustDialog final : public QDialog
{
    Q_OBJECT
public:
    AdjustDialog(const Theme &theme,
                 Settings &settings,
                 RoutineSession &session,
                 RoutineTimerController &timer,
                 QWidget *parent = nullptr);

    /// What the controls hold right now (what 적용 would apply).
    [[nodiscard]] TodayAdjustment adjustment() const;
    [[nodiscard]] SegmentFrame *keyFrame() const;
    [[nodiscard]] SegmentFrame *scaleModeFrame() const; // module 01's 선법, or nullptr before it is built
    [[nodiscard]] QCheckBox *includeBox(int module) const;
    [[nodiscard]] MinutesButton *minutesBox(int module) const;
    [[nodiscard]] SegmentFrame *modeFrame(const std::string &moduleId) const; // nullptr with one mode
    [[nodiscard]] SegmentFrame *optionFrame(const std::string &moduleId, const std::string &name) const;
    /// [되돌리기]: the plan's keys and scale mode into the controls; the rest stays.
    void loadPlan();
    void accept() override; // applies to the session and the settings

private:
    struct Block {
        std::string id;
        QCheckBox *include = nullptr;
        QWidget *details = nullptr; // the mode row and the option rows: hidden while the module is not included
        MinutesButton *minutes = nullptr; // "10:00" with a dashed underline and its menu, as in the dock
        SegmentFrame *modes = nullptr;
        QWidget *optionsHost = nullptr;
        std::map<std::string, SegmentFrame *> options; // of the mode shown
        std::string shownMode;
    };

    void buildHead(QVBoxLayout *into);
    QVBoxLayout *buildBody(QVBoxLayout *into); // the scrolling part: keys and module blocks
    void fitBody();
    void buildKeys(QVBoxLayout *into);
    void buildBlock(QVBoxLayout *into, const routine::ModuleDefinition &module);
    void buildBlockTitle(Block &block, QVBoxLayout *into, const routine::ModuleDefinition &module);
    void buildModes(Block &block, QVBoxLayout *into, const routine::ModuleDefinition &module);
    void addModeButton(Block &block, const std::string &moduleId, const routine::ModeDefinition &mode);
    void showMode(const std::string &moduleId, const std::string &modeId); // the mode's options into its block
    void buildOptions(Block &block, const routine::ModeDefinition &mode);
    SegmentFrame *addOptionRow(Block &block, const std::string &name, const std::vector<std::string> &values);
    void buildFooter(QVBoxLayout *into);
    void loadFromState();
    void loadBlock(Block &block);
    void loadScaleModes(const std::map<theory::PitchClass, std::string> &byKey, const std::string &single);
    [[nodiscard]] std::string chosenMode(const Block &block) const;
    [[nodiscard]] const Block *blockOf(const std::string &moduleId) const;
    [[nodiscard]] std::vector<theory::PitchClass> checkedKeys() const;
    static void blockAdjustment(const Block &block, TodayAdjustment &into);
    void writeSettings() const;

    const Theme *m_theme;
    Settings *m_settings;
    RoutineSession *m_session;
    RoutineTimerController *m_timer;
    SegmentFrame *m_keys = nullptr;
    QScrollArea *m_body = nullptr;
    SegmentFrame *m_scaleModes = nullptr;
    std::vector<Block> m_blocks;
};

} // namespace cc::ui
