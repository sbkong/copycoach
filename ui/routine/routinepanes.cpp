// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/routinepanes.h"

#include "generated/settingkeys.h"
#include "ui/fretboard/fretboardview.h"
#include "ui/keyboard/keyboardstrip.h"
#include "ui/routine/routinescore.h"
#include "ui/routine/routinesession.h"
#include "ui/shell/settings.h"
#include "ui/theme/style.h"
#include "ui/theme/theme.h"

#include <QApplication>
#include <QDockWidget>
#include <QEvent>
#include <QPainter>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <array>

namespace cc::ui
{

namespace
{

constexpr int gripDotPx = 2;
constexpr int gripDotStepPx = 5;
constexpr int gripDotRows = 4;
constexpr int gripDotColumns = 2;

QString fromView(std::string_view view)
{
    return QString::fromUtf8(view.data(), static_cast<qsizetype>(view.size()));
}

/// The pane's handle: a column of dots in the gutter at its left edge. It handles no mouse event itself, so a
/// press on it reaches the dock widget, which is what moves the pane.
class PaneGrip final : public QWidget
{
public:
    PaneGrip(const Theme &theme, const QString &paneName, QWidget *parent)
        : QWidget(parent)
        , m_theme(&theme)
    {
        setCursor(Qt::SizeAllCursor);
        setToolTip(RoutinePanes::tr("끌어서 자리 변경"));
        setAccessibleName(RoutinePanes::tr("%1 옮기기").arg(paneName));
    }

    [[nodiscard]] QSize sizeHint() const override
    {
        return {m_theme->spacing(theme::Spacing::ContentArea), 0};
    }

    [[nodiscard]] QSize minimumSizeHint() const override
    {
        return sizeHint();
    }

protected:
    void paintEvent(QPaintEvent * /*event*/) override
    {
        QPainter painter(this);
        const QColor ink = m_theme->color(theme::Token::ContentColorSecondary);
        const int left = (width() - ((gripDotColumns - 1) * gripDotStepPx) - gripDotPx) / 2;
        const int top = (height() - ((gripDotRows - 1) * gripDotStepPx) - gripDotPx) / 2;
        for (int row = 0; row < gripDotRows; ++row) {
            for (int column = 0; column < gripDotColumns; ++column) {
                painter.fillRect(left + (column * gripDotStepPx),
                                 top + (row * gripDotStepPx),
                                 gripDotPx,
                                 gripDotPx,
                                 ink);
            }
        }
    }

private:
    const Theme *m_theme;
};

} // namespace

RoutinePanes::RoutinePanes(const Theme &theme,
                           Settings &settings,
                           RoutineSession &session,
                           Content content,
                           QWidget *parent)
    : QMainWindow(parent)
    , m_theme(&theme)
    , m_settings(&settings)
    , m_session(&session)
    , m_content(content)
{
    setWindowFlags(Qt::Widget); // a part of the shell's centre, not a window
    setProperty(wideSeparatorsProperty, true);
    QEvent restyle(QEvent::StyleChange); // the layout asked the style for its separators before the property was set
    QApplication::sendEvent(this, &restyle);
    setDockOptions(QMainWindow::AllowNestedDocks | QMainWindow::AnimatedDocks); // side by side, never tabbed
    auto *nothing = new QWidget(this); // the panes are the whole content: the centre stays empty and hidden
    setCentralWidget(nothing);
    nothing->hide();
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    m_content.score->setFreeHeight(true);
    addPane(panel::Id::PaneFretboard, m_content.fretboard, 0);
    addPane(panel::Id::PaneKeyboard, m_content.keyboard, 0);
    addPane(panel::Id::PaneScore, m_content.score, edge);
    connect(m_content.score, &RoutineScoreStrip::heightWanted, this, &RoutinePanes::fitScorePaneSoon);
    connect(m_settings, &Settings::valueChanged, this, [this](setting::Key key) {
        if (key == setting::Key::ViewScoreStrip || key == setting::Key::ViewKeyboardStrip) {
            applyVisibility();
        }
    });
    connect(m_session, &RoutineSession::slotsChanged, this, [this] {
        showModule(m_session->state().moduleId);
    });
    showModule(m_session->state().moduleId);
}

/// One pane: the dock that Qt moves, the grip as its title bar down the left edge, the content with the gutter on
/// its right.
QDockWidget *RoutinePanes::addPane(panel::Id id, QWidget *content, int verticalMargin)
{
    const QString name = fromView(panel::info(id).label);
    auto *dock = new QDockWidget(name, this);
    dock->setObjectName(fromView(panel::idOf(id))); // what a saved arrangement knows the pane by
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetVerticalTitleBar);
    dock->setAllowedAreas(Qt::AllDockWidgetAreas);
    dock->setTitleBarWidget(new PaneGrip(*m_theme, name, dock));
    auto *host = new QWidget(dock);
    auto *layout = new QVBoxLayout(host);
    layout->setContentsMargins(0, verticalMargin, m_theme->spacing(theme::Spacing::ContentArea), verticalMargin);
    layout->setSpacing(0);
    layout->addWidget(content);
    dock->setWidget(host);
    dock->installEventFilter(this);
    m_panes[id] = dock;
    return dock;
}

QDockWidget *RoutinePanes::pane(panel::Id id) const
{
    const auto it = m_panes.find(id);
    return it == m_panes.end() ? nullptr : it->second;
}

/// Leaves the old module's arrangement in the settings and puts up the new module's: its own when it has one that
/// still reads, else the default.
void RoutinePanes::showModule(const std::string &moduleId)
{
    if (moduleId == m_module) {
        return;
    }
    if (!m_module.empty()) {
        saveLayout();
    }
    m_module = moduleId;
    m_fitWanted = -1; // another arrangement: what the layout refused before may fit now
    const QByteArray saved = m_settings->paneState(moduleId);
    if (saved.isEmpty() || !restoreState(saved, layoutVersion)) {
        placeDefault();
        return;
    }
    m_sizePending = false;
    applyVisibility();
}

/// The pane the module is about: the score under a lick or a page of rhythms, the board otherwise. It is the one that
/// grows and shrinks with the window.
QDockWidget *RoutinePanes::mainPane() const
{
    return pane(m_session->onPhrase() ? panel::Id::PaneScore : panel::Id::PaneFretboard);
}

int RoutinePanes::ruleHeight() const
{
    return style()->pixelMetric(QStyle::PM_DockWidgetSeparatorExtent, nullptr, this);
}

/// Every pane on screen runs the whole width: the panes are one over the other.
bool RoutinePanes::inColumn() const
{
    return std::ranges::all_of(m_panes, [this](const auto &entry) {
        return entry.second->isHidden() || entry.second->width() == width();
    });
}

/// A pane's height is noted whenever it changes while this window keeps its size: the user dragged a rule, moved
/// a pane, or an arrangement was put up. A change that comes with the window's own resize is Qt sharing the
/// difference among all panes, which keepSidePanes then takes back.
bool RoutinePanes::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Resize && size() == m_lastSize && !m_sizePending) {
        if (auto *dock = qobject_cast<QDockWidget *>(watched)) {
            m_keptHeights[dock] = dock->height();
            fitScorePaneSoon();
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

/// Heights asked of the layout, and noted at once as the heights to keep: the layout only takes them on its next
/// pass, and a window resize may come first.
void RoutinePanes::setHeights(const QList<QDockWidget *> &docks, const QList<int> &heights)
{
    for (qsizetype i = 0; i < docks.size(); ++i) {
        m_keptHeights[docks[i]] = heights[i];
    }
    resizeDocks(docks, heights, Qt::Vertical);
}

/// The window got taller or shorter: in a column the difference is the main pane's alone, and the score line
/// and the keys keep the heights they had (Qt would stretch all three).
void RoutinePanes::keepSidePanes()
{
    QDockWidget *main = mainPane();
    if (main->isHidden() || !inColumn()) {
        return;
    }
    QList<QDockWidget *> docks;
    QList<int> sizes;
    int taken = 0;
    for (const auto &[id, dock] : m_panes) {
        const auto kept = m_keptHeights.find(dock);
        if (dock == main || dock->isHidden() || kept == m_keptHeights.end()) {
            continue;
        }
        docks.push_back(dock);
        sizes.push_back(kept->second);
        taken += kept->second + ruleHeight();
    }
    if (docks.isEmpty() || height() - taken < main->minimumSizeHint().height()) {
        return; // nothing to keep, or no room to keep it in: Qt's sharing stands
    }
    docks.push_back(main);
    sizes.push_back(height() - taken);
    setHeights(docks, sizes);
}

/// A column: the board, the keys, the score line; for the lick and the rhythm module the score first
/// (rhythm: user 2026-12-16 "릭처럼 위쪽에 악보").
void RoutinePanes::placeDefault()
{
    QDockWidget *score = pane(panel::Id::PaneScore);
    QDockWidget *board = pane(panel::Id::PaneFretboard);
    QDockWidget *keys = pane(panel::Id::PaneKeyboard);
    const std::array<QDockWidget *, 3> order =
        m_session->onPhrase() ? std::array{score, board, keys} : std::array{board, keys, score};
    for (QDockWidget *dock : order) {
        removeDockWidget(dock);
    }
    addDockWidget(Qt::TopDockWidgetArea, order[0]);
    splitDockWidget(order[0], order[1], Qt::Vertical);
    splitDockWidget(order[1], order[2], Qt::Vertical);
    for (QDockWidget *dock : order) {
        dock->show(); // removeDockWidget hid it
    }
    applyVisibility();
    sizeDefault();
}

/// The default heights: the keys their strip, and of the other two the one the module is about takes what is
/// left: the board over a one-line score, the score over a compact board for a lick.
void RoutinePanes::sizeDefault()
{
    if (!isVisible() || height() <= 0) {
        m_sizePending = true; // nothing is laid out yet: once there is a size
        return;
    }
    m_sizePending = false;
    QDockWidget *score = pane(panel::Id::PaneScore);
    QDockWidget *board = pane(panel::Id::PaneFretboard);
    QDockWidget *keys = pane(panel::Id::PaneKeyboard);
    const int scoreMargins = 2 * m_theme->spacing(theme::Spacing::ContentArea);
    const int keysHeight = keys->isHidden() ? 0 : m_content.keyboard->sizeHint().height();
    QList<QDockWidget *> docks;
    QList<int> sizes;
    if (!keys->isHidden()) {
        docks.push_back(keys);
        sizes.push_back(keysHeight);
    }
    const bool lick = m_session->onPhrase();
    QDockWidget *fixed = lick ? board : score; // the one with a height of its own
    QDockWidget *rest = lick ? score : board;
    // under a lick the board is the smaller of the two (user: "릭은 지판보다 악보가 커져야"): two fifths of the
    // room, or its least height when that is more
    const int boardHeight = std::max(m_content.fretboard->minimumSizeHint().height(), (height() - keysHeight) * 2 / 5);
    const int fixedHeight = lick ? boardHeight : m_content.score->wantedHeight() + scoreMargins;
    if (!fixed->isHidden()) {
        docks.push_back(fixed);
        sizes.push_back(fixedHeight);
    }
    if (!rest->isHidden()) {
        const int rules = static_cast<int>(docks.size()) * ruleHeight();
        const int taken = keysHeight + (fixed->isHidden() ? 0 : fixedHeight) + rules;
        docks.push_back(rest);
        sizes.push_back(std::max(height() - taken, 1));
    }
    setHeights(docks, sizes);
}

/// The one-line score is exactly as tall as its engraving (음표 to 오선보+TAB is a taller line, pick signs add a
/// row): a shorter pane would scroll one line of music, a taller one is empty paper. What the score gains the
/// board gives, and the other way round. Only in a column, where the height is the pane's own; a lick's score is the
/// user's to size. Decided after the layout has settled and no mouse button is down, so a drag is not fought while
/// it lasts (until 2026-12-15 this compared heights at the moment the engraving changed, which raced the layout
/// and left a scroll bar on a one-line score after a change of module).
void RoutinePanes::fitScorePane()
{
    m_fitQueued = false;
    QDockWidget *score = pane(panel::Id::PaneScore);
    const bool free = m_session->onPhrase() || score->isHidden() || !inColumn();
    if (m_sizePending || free || QApplication::mouseButtons() != Qt::NoButton) {
        return;
    }
    const int wanted = m_content.score->wantedHeight();
    const int had = m_content.score->height();
    if (had == wanted || (wanted == m_fitWanted && had == m_fitHad)) {
        return; // it fits, or the last try for this height changed nothing
    }
    m_fitWanted = wanted;
    m_fitHad = had;
    QDockWidget *board = pane(panel::Id::PaneFretboard);
    const int boardHeight = board->height() - (wanted - had);
    if (board->isHidden() || boardHeight < board->minimumSizeHint().height()) {
        setHeights({score}, {score->height() + wanted - had});
        return;
    }
    setHeights({score, board}, {score->height() + wanted - had, boardHeight});
}

/// Once, after the events that are already waiting (the layout's among them).
void RoutinePanes::fitScorePaneSoon()
{
    if (!m_fitQueued) {
        m_fitQueued = true;
        QTimer::singleShot(0, this, &RoutinePanes::fitScorePane);
    }
}

/// The end of a drag on a rule between panes arrives here (the rules are the main window's own area).
bool RoutinePanes::event(QEvent *event)
{
    const bool handled = QMainWindow::event(event);
    if (event->type() == QEvent::MouseButtonRelease) {
        fitScorePaneSoon();
    }
    return handled;
}

void RoutinePanes::applyVisibility()
{
    pane(panel::Id::PaneScore)->setVisible(m_settings->boolValue(setting::Key::ViewScoreStrip));
    pane(panel::Id::PaneFretboard)->setVisible(m_instrumentShown);
    pane(panel::Id::PaneKeyboard)
        ->setVisible(m_instrumentShown && m_settings->boolValue(setting::Key::ViewKeyboardStrip));
}

void RoutinePanes::saveLayout()
{
    if (!m_module.empty()) {
        m_settings->setPaneState(m_module, saveState(layoutVersion));
    }
}

void RoutinePanes::resetLayouts()
{
    m_settings->clearPaneStates();
    placeDefault();
}

void RoutinePanes::setInstrumentShown(bool shown)
{
    m_instrumentShown = shown;
    applyVisibility();
}

bool RoutinePanes::instrumentShown() const
{
    return m_instrumentShown;
}

void RoutinePanes::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (m_sizePending) {
        QTimer::singleShot(0, this, &RoutinePanes::sizeDefault); // after the layout has taken the new size
    } else if (m_lastSize.isValid() && m_lastSize.height() != height()) {
        m_fitWanted = -1;
        keepSidePanes();
    }
    m_lastSize = size();
}

void RoutinePanes::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    if (m_sizePending) {
        QTimer::singleShot(0, this, &RoutinePanes::sizeDefault);
    }
}

} // namespace cc::ui
