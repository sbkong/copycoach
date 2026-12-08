// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/helpoverlay.h"

#include "core/theory/pitch.h"
#include "core/theory/tuning.h"
#include "generated/settingkeys.h"
#include "ui/routine/chorddiagram.h"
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
#include <string_view>
#include <utility>

namespace cc::ui
{

namespace
{

constexpr int cardWidth = 600; // the mockup's width; the diagram strip scrolls when the progression is long
constexpr int photoWidth = 540;
constexpr std::array<const char *, 2> photoExtensions{".png", ".jpg"};

QLabel *paragraph(const QString &text, const Theme &theme, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setWordWrap(true);
    label->setFont(theme.font(theme::TypeStyle::Body));
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}

RootDisplay rootDisplayOf(const HelpTopic &topic)
{
    return topic.example && topic.example->rootHidden ? RootDisplay::Hide : RootDisplay::Show;
}

/// The six open-string note names (high e first) for the diagram's left gutter, read from the live tuning.
std::array<QString, 6> stringNamesOf(const theory::Tuning &tuning)
{
    std::array<QString, 6> names;
    for (int string = 1; string <= 6 && string <= tuning.stringCount(); ++string) {
        const std::string_view name = theory::flatName(tuning.pitchClassAt(theory::StringFret{string, 0}));
        names[static_cast<std::size_t>(string - 1)] = QString::fromUtf8(name.data(), static_cast<int>(name.size()));
    }
    return names;
}

} // namespace

HelpOverlay::HelpOverlay(const Theme &theme,
                         const Settings &settings,
                         const RoutineSession &session,
                         std::filesystem::path photoDir,
                         QWidget *parent)
    : QFrame(parent, Qt::Popup | Qt::FramelessWindowHint)
    , m_theme(&theme)
    , m_settings(&settings)
    , m_session(&session)
    , m_photoDir(std::move(photoDir))
    , m_crumb(new QLabel(this))
    , m_title(new QLabel(this))
    , m_paragraphs(new QVBoxLayout())
{
    setFrameShape(QFrame::Box); // a plain card; the content layer's emphasis border frames it
    bindInk(this, QPalette::Window, theme::Token::BackgroundContentColor, theme);
    bindInk(this, QPalette::WindowText, theme::Token::ContentColorDefault, theme);
    setAutoFillBackground(true);
    auto *layout = new QVBoxLayout(this);
    const int edge = theme.spacing(theme::Spacing::SurfaceEdge);
    layout->setContentsMargins(edge, edge, edge, edge);
    layout->setSpacing(theme.spacing(theme::Spacing::Control));
    auto *head = new QHBoxLayout(); // title and crumb on one line (user 2026-12-07: denser than the window sample)
    head->setContentsMargins(0, 0, 0, 0); // a bare sub-layout keeps the style's ~9 px margin: it padded the top out
    m_title->setFont(theme.font(theme::TypeStyle::Subtitle));
    m_title->setAccessibleName(tr("도움말 제목"));
    m_title->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed); // else it balloons and pads the top out
    bindInk(m_title, QPalette::WindowText, theme::Token::ContentColorDefault, theme); // the primary ink, bold Subtitle
    head->addWidget(m_title);
    head->addStretch();
    m_crumb->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    m_crumb->setFont(theme.font(theme::TypeStyle::Caption));
    bindInk(m_crumb, QPalette::WindowText, theme::Token::ContentColorSecondary, theme);
    head->addWidget(m_crumb);
    layout->addLayout(head);
    layout->addWidget(makeTitleRule(theme, this));
    m_paragraphs->setContentsMargins(0, 0, 0, 0);
    m_paragraphs->setSpacing(theme.spacing(theme::Spacing::Unit));
    layout->addLayout(m_paragraphs);
    buildFigure(layout);
    buildButtons(layout);
    layout->addStretch(); // any slack pools at the bottom, so the content stays packed under the title
    setFixedWidth(cardWidth);
}

void HelpOverlay::buildFigure(QVBoxLayout *into)
{
    m_figure = new QWidget(this);
    auto *figure = new QVBoxLayout(m_figure);
    figure->setContentsMargins(0, 0, 0, 0);
    figure->setSpacing(m_theme->spacing(theme::Spacing::Unit));
    m_strip = new QHBoxLayout();
    m_strip->setContentsMargins(0, 0, 0, 0);
    m_strip->setSpacing(0);
    figure->addLayout(m_strip);
    into->addWidget(m_figure);
    m_photo = new QLabel(this);
    m_photo->setAccessibleName(tr("도움말 사진"));
    m_photo->setAlignment(Qt::AlignLeft);
    into->addWidget(m_photo);
}

void HelpOverlay::buildButtons(QVBoxLayout *into)
{
    into->addWidget(makeDivider(*m_theme, this)); // a rule between the figure and the controls (user 2026-12-07)
    auto *row = new QHBoxLayout();
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(m_theme->spacing(theme::Spacing::Control));
    m_listen = new QToolButton(this);
    m_listen->setIcon(Icons(*m_theme).icon(QStringLiteral("play")));
    m_listen->setText(tr("들어보기"));
    m_listen->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_listen->setProperty("accent", true); // the ▶ of the tray (2026-12-06)
    m_listen->setAccessibleName(tr("들어보기"));
    connect(m_listen, &QToolButton::clicked, this, &HelpOverlay::listenRequested);
    row->addWidget(m_listen);
    m_onBoard = new QToolButton(this);
    m_onBoard->setText(tr("지판에서 보기"));
    m_onBoard->setAccessibleName(tr("지판에서 보기"));
    connect(m_onBoard, &QToolButton::clicked, this, &HelpOverlay::showOnBoardRequested);
    row->addWidget(m_onBoard);
    row->addStretch();
    into->addLayout(row);
    m_related = new QHBoxLayout();
    m_related->setContentsMargins(0, 0, 0, 0);
    m_related->setSpacing(m_theme->spacing(theme::Spacing::Control));
    into->addLayout(m_related);
}

bool HelpOverlay::showTopic(const std::string &id)
{
    const auto topic = helpTopic(id);
    if (!topic) {
        return false;
    }
    m_topic = *topic;
    m_crumb->setText(m_topic.crumb);
    m_title->setText(m_topic.title.section(QLatin1Char(':'), 0, 0)); // the name; the crumb carries the context
    fillParagraphs();
    fillFigure();
    fillPhoto();
    fillRelated();
    adjustSize();
    return true;
}

void HelpOverlay::popUpOver(QWidget *host)
{
    adjustSize();
    const QWidget *over = host != nullptr ? host : parentWidget();
    if (over != nullptr) {
        const QPoint centre = over->mapToGlobal(over->rect().center());
        move(centre.x() - (width() / 2), centre.y() - (height() / 2));
    }
    show();
    raise();
    setFocus(Qt::OtherFocusReason);
}

void HelpOverlay::fillParagraphs()
{
    while (const QLayoutItem *item = m_paragraphs->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    for (const QString &text : m_topic.paragraphs) {
        m_paragraphs->addWidget(paragraph(text, *m_theme, this));
    }
}

std::vector<Slot> HelpOverlay::buildExample() const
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

/// One chord diagram: the slot's dots that the root display leaves on, coloured by the label/colour settings
/// (plain theme colours on the chart, not the wood's set), with the chord name above.
void HelpOverlay::addDiagram(const Slot &slot)
{
    const bool byDegree = m_settings->stringValue(setting::Key::ViewFretboardColor) == QStringLiteral("degree");
    const RootDisplay display = rootDisplayOf(m_topic);
    std::vector<DiagramDot> dots;
    for (const SlotNote &note : slot.notes) {
        if (!noteShown(note, display)) {
            continue;
        }
        const theme::Token token = byDegree || note.kind == DotKind::Scale ? note.degreeColor : slot.chordColor;
        dots.push_back(DiagramDot{note.position, noteLabel(note, *m_settings), m_theme->color(token)});
    }
    auto *column = new QWidget(m_figure);
    auto *layout = new QVBoxLayout(column);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    auto *name = new QLabel(slot.name, column);
    name->setFont(m_theme->font(theme::TypeStyle::BodyStrong));
    name->setAlignment(Qt::AlignCenter);
    layout->addWidget(name);
    auto *diagram = new ChordDiagram(*m_theme, column);
    diagram->setDots(std::move(dots));
    diagram->setStringNames(stringNamesOf(m_session->tuning()));
    layout->addWidget(diagram);
    m_strip->addWidget(column);
    m_diagrams.push_back(diagram);
}

void HelpOverlay::fillFigure()
{
    while (const QLayoutItem *item = m_strip->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    m_diagrams.clear();
    m_slots = buildExample();
    const bool shown = !m_slots.empty();
    m_figure->setVisible(shown);
    m_listen->setVisible(shown);
    m_onBoard->setVisible(shown);
    if (!shown) {
        return;
    }
    for (std::size_t i = 0; i < m_slots.size(); ++i) {
        addDiagram(m_slots[i]);
        if (i + 1 < m_slots.size()) { // an arrow between the boards: the shape moves to the next chord
            auto *arrow = new QLabel(QStringLiteral("→"), m_figure);
            arrow->setAlignment(Qt::AlignCenter);
            bindInk(arrow, QPalette::WindowText, theme::Token::ContentColorSecondary, *m_theme);
            m_strip->addWidget(arrow);
        }
    }
    m_strip->addStretch();
}

void HelpOverlay::fillPhoto()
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

void HelpOverlay::fillRelated()
{
    while (const QLayoutItem *item = m_related->takeAt(0)) {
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
            popUpOver(parentWidget());
        });
        m_related->addWidget(link);
    }
    m_related->addStretch();
}

const std::string &HelpOverlay::topicId() const
{
    return m_topic.id;
}

const std::vector<Slot> &HelpOverlay::exampleSlots() const
{
    return m_slots;
}

const HelpTopic &HelpOverlay::topic() const
{
    return m_topic;
}

const std::vector<ChordDiagram *> &HelpOverlay::diagrams() const
{
    return m_diagrams;
}

QLabel *HelpOverlay::photo() const
{
    return m_photo;
}

QToolButton *HelpOverlay::listenButton() const
{
    return m_listen;
}

QToolButton *HelpOverlay::boardButton() const
{
    return m_onBoard;
}

} // namespace cc::ui
