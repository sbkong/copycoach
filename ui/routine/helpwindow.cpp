// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/helpwindow.h"

#include "generated/settingkeys.h"
#include "ui/fretboard/fretboardview.h"
#include "ui/routine/notelabel.h"
#include "ui/routine/routinesession.h"
#include "ui/shell/settings.h"
#include "ui/theme/divider.h"
#include "ui/theme/icons.h"
#include "ui/theme/ink.h"
#include "ui/theme/theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <utility>

namespace cc::ui
{

namespace
{

constexpr int windowWidth = 560; // the mockup's width; the texts wrap, the board follows
constexpr int photoWidth = 520;
constexpr std::array<const char *, 2> photoExtensions{".png", ".jpg"};

QLabel *paragraph(const QString &text, const Theme &theme, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setWordWrap(true);
    label->setFont(theme.font(theme::TypeStyle::Body));
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}

/// The example's root display: drop 2 hides the roots, everything else shows them.
RootDisplay rootDisplayOf(const HelpTopic &topic)
{
    return topic.example && topic.example->rootHidden ? RootDisplay::Hide : RootDisplay::Show;
}

/// One dot of the board: the shown slot's note in its own colour, a later slot's note faint in the chord colour.
FretDot dotFor(const SlotNote &note, const QColor &fill, const QString &label, bool shown)
{
    FretDot dot;
    dot.position = note.position;
    dot.label = label;
    dot.fill = fill;
    dot.shape = note.kind == DotKind::Upper ? DotShape::Diamond : DotShape::Circle;
    dot.emphasized = shown && note.altered;
    dot.faint = !shown;
    return dot;
}

/// The fret under a chord's name: its root, else its lowest note.
int rootFretOf(const Slot &slot)
{
    const auto root = std::ranges::find_if(slot.notes, &SlotNote::isRoot);
    const SlotNote &note = root == slot.notes.end() ? slot.notes.front() : *root;
    return note.position.fret;
}

} // namespace

HelpWindow::HelpWindow(const Theme &theme,
                       const Settings &settings,
                       const RoutineSession &session,
                       std::filesystem::path photoDir,
                       QWidget *parent)
    : QDialog(parent)
    , m_theme(&theme)
    , m_settings(&settings)
    , m_session(&session)
    , m_photoDir(std::move(photoDir))
    , m_crumb(new QLabel(this))
    , m_title(new QLabel(this))
    , m_paragraphs(new QVBoxLayout())
{
    setWindowTitle(tr("도움말"));
    setModal(false);
    auto *layout = new QVBoxLayout(this);
    const int edge = theme.spacing(theme::Spacing::SurfaceEdge);
    layout->setContentsMargins(edge, edge, edge, edge);
    layout->setSpacing(theme.spacing(theme::Spacing::Control));
    m_crumb->setFont(theme.font(theme::TypeStyle::Caption));
    bindInk(m_crumb, QPalette::WindowText, theme::Token::ContentColorSecondary, theme);
    layout->addWidget(m_crumb);
    m_title->setFont(theme.font(theme::TypeStyle::Title));
    m_title->setAccessibleName(tr("도움말 제목"));
    layout->addWidget(m_title);
    layout->addWidget(makeTitleRule(theme, this));
    m_paragraphs->setSpacing(theme.spacing(theme::Spacing::Unit));
    layout->addLayout(m_paragraphs);
    buildFigure(layout);
    buildButtons(layout);
    layout->addStretch();
    resize(windowWidth, sizeHint().height());
}

/// The board with its caption and, under it, the photo (both hidden until a topic needs them).
void HelpWindow::buildFigure(QVBoxLayout *into)
{
    m_figure = new QWidget(this);
    auto *figure = new QVBoxLayout(m_figure);
    figure->setContentsMargins(0, 0, 0, 0);
    figure->setSpacing(m_theme->spacing(theme::Spacing::Unit));
    m_board = new FretboardView(*m_theme, m_figure);
    m_board->setWood(woodNamed(m_settings->stringValue(setting::Key::AppearanceFretboardWood)));
    m_board->setMinimumHeight(m_board->sizeHint().height());
    figure->addWidget(m_board);
    m_figureCaption = new QLabel(m_figure);
    m_figureCaption->setFont(m_theme->font(theme::TypeStyle::Caption));
    bindInk(m_figureCaption, QPalette::WindowText, theme::Token::ContentColorSecondary, *m_theme);
    figure->addWidget(m_figureCaption);
    into->addWidget(m_figure);
    m_photo = new QLabel(this);
    m_photo->setAccessibleName(tr("도움말 사진"));
    m_photo->setAlignment(Qt::AlignCenter);
    into->addWidget(m_photo);
}

void HelpWindow::buildButtons(QVBoxLayout *into)
{
    auto *row = new QHBoxLayout();
    row->setSpacing(m_theme->spacing(theme::Spacing::Control));
    m_listen = new QToolButton(this);
    m_listen->setIcon(Icons(*m_theme).icon(QStringLiteral("play")));
    m_listen->setText(tr("들어보기"));
    m_listen->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_listen->setProperty("accent", true); // the ▶ of the tray (2026-12-06)
    m_listen->setAccessibleName(tr("들어보기"));
    connect(m_listen, &QToolButton::clicked, this, &HelpWindow::listenRequested);
    row->addWidget(m_listen);
    m_onBoard = new QToolButton(this);
    m_onBoard->setText(tr("지판에서 보기"));
    m_onBoard->setAccessibleName(tr("지판에서 보기"));
    connect(m_onBoard, &QToolButton::clicked, this, &HelpWindow::showOnBoardRequested);
    row->addWidget(m_onBoard);
    row->addStretch();
    into->addLayout(row);
    m_related = new QHBoxLayout();
    m_related->setSpacing(m_theme->spacing(theme::Spacing::Control));
    into->addLayout(m_related);
}

bool HelpWindow::showTopic(const std::string &id)
{
    const auto topic = helpTopic(id);
    if (!topic) {
        return false;
    }
    m_topic = *topic;
    m_crumb->setText(m_topic.crumb);
    m_title->setText(m_topic.title);
    fillParagraphs();
    fillFigure();
    fillPhoto();
    fillRelated();
    return true;
}

void HelpWindow::fillParagraphs()
{
    while (QLayoutItem *item = m_paragraphs->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    for (const QString &text : m_topic.paragraphs) {
        m_paragraphs->addWidget(paragraph(text, *m_theme, this));
    }
}

/// The example run in the session's current key, the topic's slots of it.
std::vector<Slot> HelpWindow::buildExample() const
{
    std::vector<Slot> shown;
    if (!m_topic.example) {
        return shown;
    }
    const HelpExample &example = *m_topic.example;
    routine::RoutineState state = m_session->state();
    state.moduleId = example.moduleId;
    state.modeId = example.modeId;
    state.options = example.options;
    const std::vector<Slot> all = buildSlots(state, m_session->tuning());
    for (int i = 0; i < example.slotCount; ++i) {
        const int at = example.firstSlot + i;
        if (at >= 0 && std::cmp_less(at, all.size())) {
            shown.push_back(all[static_cast<std::size_t>(at)]);
        }
    }
    return shown;
}

void HelpWindow::fillFigure()
{
    m_slots = buildExample();
    const bool shown = !m_slots.empty();
    m_figure->setVisible(shown);
    m_listen->setVisible(shown);
    m_onBoard->setVisible(shown);
    if (!shown) {
        return;
    }
    m_board->setWood(woodNamed(m_settings->stringValue(setting::Key::AppearanceFretboardWood)));
    m_board->setScene(sceneFor(m_slots));
    QStringList names;
    for (const Slot &slot : m_slots) {
        names.push_back(slot.name);
    }
    m_figureCaption->setText(names.join(QStringLiteral(" → ")));
}

/// The first slot solid in its own colours, the later ones faint in their chord colour with the name under the
/// board at the root (the whole-progression picture of the central board, without the lines).
void HelpWindow::appendSlotDots(FretboardScene &scene, const Slot &slot, bool shown) const
{
    const bool dark = FretboardView::isDarkWood(m_board->wood());
    const bool byDegree = m_settings->stringValue(setting::Key::ViewFretboardColor) == QStringLiteral("degree");
    const RootDisplay display = rootDisplayOf(m_topic);
    const QColor chord = m_theme->onBoard(slot.chordColor, dark);
    for (const SlotNote &note : slot.notes) {
        if (!noteShown(note, display)) {
            continue;
        }
        const theme::Token token = byDegree || note.kind == DotKind::Scale ? note.degreeColor : slot.chordColor;
        const QColor fill = shown ? m_theme->onBoard(token, dark) : chord;
        scene.dots.push_back(dotFor(note, fill, noteLabel(note, *m_settings), shown));
    }
}

FretboardScene HelpWindow::sceneFor(const std::vector<Slot> &shownSlots) const
{
    FretboardScene scene;
    const bool dark = FretboardView::isDarkWood(m_board->wood());
    for (std::size_t i = shownSlots.size(); i-- > 0;) { // later slots first: the shown one paints on top
        const Slot &slot = shownSlots[i];
        const bool shown = i == 0;
        appendSlotDots(scene, slot, shown);
        if (shownSlots.size() > 1 && !slot.isScaleRun && !slot.notes.empty()) {
            const QColor chord = m_theme->onBoard(slot.chordColor, dark);
            scene.names.push_back(FretName{rootFretOf(slot), static_cast<int>(i % 2), slot.name, chord, shown});
        }
    }
    return scene;
}

/// data/help/<topic>.png or .jpg, scaled to the window's width; no file = no photo row (user 2026-12-07).
void HelpWindow::fillPhoto()
{
    for (const char *extension : photoExtensions) {
        const std::filesystem::path file = m_photoDir / (m_topic.id + extension);
        if (std::filesystem::exists(file)) {
            const QPixmap pixmap(QString::fromStdWString(file.wstring()));
            m_photo->setPixmap(pixmap.scaledToWidth(photoWidth, Qt::SmoothTransformation));
            m_photo->show();
            return;
        }
    }
    m_photo->clear();
    m_photo->hide();
}

/// "관련:" and a flat button per related topic, each opening it in this window.
void HelpWindow::fillRelated()
{
    while (QLayoutItem *item = m_related->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    if (m_topic.related.empty()) {
        return;
    }
    auto *label = new QLabel(tr("관련:"), this);
    label->setFont(m_theme->font(theme::TypeStyle::Caption));
    bindInk(label, QPalette::WindowText, theme::Token::ContentColorSecondary, *m_theme);
    m_related->addWidget(label);
    for (const std::string &id : m_topic.related) {
        const auto related = helpTopic(id);
        if (!related) {
            continue;
        }
        auto *link = new QToolButton(this);
        link->setAutoRaise(true);
        link->setText(related->title.section(QLatin1Char(':'), 0, 0)); // the name before the colon
        link->setAccessibleName(tr("관련 %1").arg(QString::fromStdString(id)));
        connect(link, &QToolButton::clicked, this, [this, id] {
            showTopic(id);
        });
        m_related->addWidget(link);
    }
    m_related->addStretch();
}

const std::string &HelpWindow::topicId() const
{
    return m_topic.id;
}

const std::vector<Slot> &HelpWindow::exampleSlots() const
{
    return m_slots;
}

const HelpTopic &HelpWindow::topic() const
{
    return m_topic;
}

FretboardView *HelpWindow::board() const
{
    return m_board;
}

QLabel *HelpWindow::photo() const
{
    return m_photo;
}

QToolButton *HelpWindow::listenButton() const
{
    return m_listen;
}

QToolButton *HelpWindow::boardButton() const
{
    return m_onBoard;
}

} // namespace cc::ui
