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
    , m_scoreWanted(content.score->wantedHeight())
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
    connect(m_content.score, &RoutineScoreStrip::heightWanted, this, &RoutinePanes::followScore);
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
    const QByteArray saved = m_settings->paneState(moduleId);
    if (saved.isEmpty() || !restoreState(saved, layoutVersion)) {
        placeDefault();
        return;
    }
    m_sizePending = false;
    applyVisibility();
}

/// The pane the module is about: the score under a lick, the board otherwise. It is the one that grows and
/// shrinks with the window.
QDockWidget *RoutinePanes::mainPane() const
{
    return pane(m_session->onLick() ? panel::Id::PaneScore : panel::Id::PaneFretboard);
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

/// A column: the board, the keys, the score line; for the lick module the score first.
void RoutinePanes::placeDefault()
{
    QDockWidget *score = pane(panel::Id::PaneScore);
    QDockWidget *board = pane(panel::Id::PaneFretboard);
    QDockWidget *keys = pane(panel::Id::PaneKeyboard);
    const std::array<QDockWidget *, 3> order =
        m_session->onLick() ? std::array{score, board, keys} : std::array{board, keys, score};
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
    const bool lick = m_session->onLick();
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

/// The score line follows its engraving (음표 to 오선보+TAB is a taller line) as long as it is still the height
/// the engraving last asked for; a pane the user dragged to another height keeps it. A lick's pane is the user's.
void RoutinePanes::followScore(int wanted)
{
    const bool following = m_content.score->height() == m_scoreWanted;
    m_scoreWanted = wanted;
    QDockWidget *score = pane(panel::Id::PaneScore);
    if (!following || m_session->onLick() || score->isHidden() || m_sizePending) {
        return;
    }
    // what the score line gains the board gives, and the other way round: asked of the score alone, the
    // difference would come out of all three
    const int height = wanted + (2 * m_theme->spacing(theme::Spacing::ContentArea));
    QDockWidget *board = pane(panel::Id::PaneFretboard);
    const int boardHeight = board->height() - (height - score->height());
    if (board->isHidden() || boardHeight <= 0) {
        setHeights({score}, {height});
        return;
    }
    setHeights({score, board}, {height, boardHeight});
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
