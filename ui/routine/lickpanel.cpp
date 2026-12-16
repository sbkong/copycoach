// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/lickpanel.h"

#include "ui/routine/licklibrary.h"
#include "ui/routine/optionnames.h"
#include "ui/theme/divider.h"
#include "ui/theme/ink.h"
#include "ui/theme/theme.h"

#include <QAction>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVBoxLayout>

namespace cc::ui
{

namespace
{

constexpr int keysPerMode = 12;
constexpr const char *viewLink = "view"; // the two links of the picked-patterns line
constexpr const char *clearLink = "clear";
constexpr int listRows = 6; // the list's height: this many licks, then it scrolls
constexpr int rhythmListRows = 10; // a page of the book is one row; there are a hundred of them

QLabel *secondary(const QString &text, const Theme &theme, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setFont(theme.font(theme::TypeStyle::Body));
    label->setWordWrap(true);
    bindInk(label, QPalette::WindowText, theme::Token::ContentColorSecondary, theme);
    return label;
}

/// A button that runs the action under a shorter word (the action keeps its full label for the menu and the
/// palette) and is available when the action is. Not setDefaultAction: that takes the action's text back
/// whenever the action changes.
QToolButton *actionButton(const QAction *action, const QString &text, QWidget *parent)
{
    auto *button = new QToolButton(parent);
    button->setText(text);
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    button->setEnabled(action->isEnabled());
    QObject::connect(button, &QToolButton::clicked, action, &QAction::trigger);
    QObject::connect(action, &QAction::enabledChanged, button, &QToolButton::setEnabled);
    return button;
}

/// "G 장조" / "E 단조": what the list and the key box call a key.
QString keyName(theory::PitchClass tonic, bool minor)
{
    return keyLabel(tonic) + (minor ? LickPanel::tr(" 단조") : LickPanel::tr(" 장조"));
}

} // namespace

LickPanel::LickPanel(const Theme &theme, LickLibrary &library, Actions actions, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_library(&library)
    , m_remove(actions.remove)
{
    auto *layout = new QVBoxLayout(this);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    layout->setContentsMargins(edge, edge, edge, theme.spacing(theme::Spacing::SurfaceEdge));
    layout->setSpacing(theme.spacing(theme::Spacing::Control));
    auto *title = new QLabel(rhythm() ? tr("리듬") : tr("릭"), this);
    title->setFont(theme.font(theme::TypeStyle::BodyStrong));
    layout->addWidget(title);
    layout->addWidget(makeTitleRule(theme, this));
    buildList(actions);
    buildPicked(actions);
    buildDetails();
    connect(m_library, &LickLibrary::changed, this, &LickPanel::sync);
    sync();
}

/// The empty sentence, the genre to list, the licks, and [등록…] [삭제].
void LickPanel::buildList(const Actions &actions)
{
    auto *layout = qobject_cast<QVBoxLayout *>(this->layout());
    m_empty =
        secondary(rhythm() ? tr("등록한 리듬이 없습니다. 리듬을 적은 Guitar Pro(.gp) 또는 MusicXML 파일을 등록합니다.")
                           : tr("등록한 릭이 없습니다. Guitar Pro(.gp) 또는 MusicXML 파일을 등록합니다."),
                  *m_theme,
                  this);
    layout->addWidget(m_empty);
    m_filter = new QComboBox(this);
    m_filter->setAccessibleName(rhythm() ? tr("리듬 장 보기") : tr("릭 장르 보기"));
    layout->addWidget(m_filter);
    m_list = new QListWidget(this);
    m_list->setAccessibleName(rhythm() ? tr("리듬 목록") : tr("릭 목록"));
    const int rows = rhythm() ? rhythmListRows : listRows;
    m_list->setFixedHeight((m_list->fontMetrics().height() + m_theme->spacing(theme::Spacing::Control)) * rows);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); // a long topic is cut short; its tip has all of it
    m_list->setTextElideMode(Qt::ElideMiddle);
    layout->addWidget(m_list);
    auto *buttons = new QHBoxLayout();
    buttons->addWidget(actionButton(actions.import, tr("등록…"), this));
    buttons->addWidget(actionButton(actions.remove, tr("삭제"), this));
    buttons->addStretch();
    layout->addLayout(buttons);
    connect(m_filter, &QComboBox::activated, this, &LickPanel::syncList);
    connect(m_list, &QListWidget::currentItemChanged, this, [this](const QListWidgetItem *item) {
        if (item != nullptr) {
            m_library->select(item->data(Qt::UserRole).toString().toStdString());
        }
    });
}

/// Rhythm: one line for the patterns picked on the score, ending in the word that forgets them (a link in the
/// sentence: a button at the row's end fell off a narrow inspector). Nothing picked: the sentence that says how.
void LickPanel::buildPicked(const Actions &actions)
{
    if (actions.unpick == nullptr) {
        return;
    }
    m_picked = secondary(QString(), *m_theme, this);
    m_picked->setTextFormat(Qt::RichText);
    // a rich-text label asks for the width of its longest line: it must wrap inside the inspector, not widen it
    m_picked->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_picked->setAccessibleName(tr("고른 패턴"));
    connect(m_picked, &QLabel::linkActivated, this, [actions](const QString &link) {
        QAction *action = link == QLatin1String(viewLink) ? actions.pickedView : actions.unpick;
        if (action != nullptr) {
            action->trigger();
        }
    });
    qobject_cast<QVBoxLayout *>(layout())->addWidget(m_picked);
    setPickedPatterns({});
}

/// "고른 패턴 2 · 4 · 모아 보기 · 비우기": the numbers, the word that shows them together (or goes back to the page)
/// and the word that forgets them.
void LickPanel::setPickedPatterns(const QStringList &numbers, bool shownTogether)
{
    if (m_picked == nullptr) {
        return;
    }
    m_pickedNumbers = numbers;
    if (numbers.isEmpty()) {
        m_picked->setText(
            tr("악보의 패턴 번호 선택 시 해당 패턴만 반복합니다. 다른 쪽의 패턴도 함께 고를 수 있습니다."));
        return;
    }
    const QString view = shownTogether ? tr("쪽 보기") : tr("모아 보기");
    m_picked->setText(tr("고른 패턴 %1 · <a href=\"%2\">%3</a> · <a href=\"%4\">비우기</a>")
                          .arg(numbers.join(tr(" · ")), QLatin1String(viewLink), view, QLatin1String(clearLink)));
}

QStringList LickPanel::pickedPatterns() const
{
    return m_pickedNumbers;
}

QLabel *LickPanel::pickedNote() const
{
    return m_picked;
}

/// 이름 · 장르 · 키 of the current lick; each edit is saved when it is finished.
void LickPanel::buildDetails()
{
    m_details = new QWidget(this);
    auto *form = new QFormLayout(m_details);
    form->setContentsMargins(0, 0, 0, 0);
    m_name = new QLineEdit(m_details);
    m_name->setAccessibleName(rhythm() ? tr("리듬 이름") : tr("릭 이름"));
    m_genre = new QLineEdit(m_details);
    m_genre->setAccessibleName(rhythm() ? tr("리듬 주제") : tr("릭 장르"));
    m_key = new QComboBox(m_details);
    m_key->setAccessibleName(tr("릭 키"));
    for (const bool minor : {false, true}) {
        for (int tonic = 0; tonic < keysPerMode; ++tonic) {
            m_key->addItem(keyName(static_cast<theory::PitchClass>(tonic), minor), tonic + (minor ? keysPerMode : 0));
        }
    }
    m_inferred = secondary(tr("추정"), *m_theme, m_details);
    auto *keyRow = new QHBoxLayout();
    keyRow->addWidget(m_key);
    keyRow->addWidget(m_inferred);
    keyRow->addStretch();
    form->addRow(secondary(tr("이름"), *m_theme, m_details), m_name);
    form->addRow(secondary(rhythm() ? tr("주제") : tr("장르"), *m_theme, m_details), m_genre);
    if (rhythm()) { // a pattern has no key of its own: the key being practised gives it one
        m_key->hide();
        m_inferred->hide();
        delete keyRow;
    } else {
        form->addRow(secondary(tr("키"), *m_theme, m_details), keyRow);
    }
    qobject_cast<QVBoxLayout *>(layout())->addWidget(m_details);
    connect(m_name, &QLineEdit::editingFinished, this, [this] {
        m_library->setName(m_name->text());
    });
    connect(m_genre, &QLineEdit::editingFinished, this, [this] {
        m_library->setGenre(m_genre->text());
    });
    connect(m_key, &QComboBox::activated, this, [this](int index) {
        const int value = m_key->itemData(index).toInt();
        m_library->setKey(static_cast<theory::PitchClass>(value % keysPerMode), value >= keysPerMode);
    });
}

void LickPanel::sync()
{
    const bool any = !m_library->licks().empty();
    m_empty->setVisible(!any);
    m_filter->setVisible(any);
    m_list->setVisible(any);
    const routine::Lick *current = m_library->current();
    const bool own = current != nullptr && !LickLibrary::isBuiltIn(*current); // the user's own: edit and remove
    m_remove->setEnabled(own);
    m_name->setReadOnly(!own);
    m_genre->setReadOnly(!own);
    syncFilter();
    syncList();
    syncDetails();
}

/// "전체" and the genres in use; the choice survives a reload when its genre is still there.
void LickPanel::syncFilter()
{
    const QSignalBlocker block(m_filter);
    const QString chosen = m_filter->currentData().toString();
    m_filter->clear();
    m_filter->addItem(tr("전체"), QString());
    for (const QString &genre : m_library->genres()) {
        m_filter->addItem(genre, genre);
    }
    m_filter->setCurrentIndex(std::max(0, m_filter->findData(chosen)));
}

void LickPanel::syncList()
{
    const QSignalBlocker block(m_list);
    const QString genre = m_filter->currentData().toString();
    const routine::Lick *current = m_library->current();
    m_list->clear();
    for (const routine::Lick &lick : m_library->licks()) {
        const bool listed = genre.isEmpty() || QString::fromStdString(lick.genre) == genre;
        if (!listed && &lick != current) {
            continue; // the current lick stays in sight whatever the genre shown
        }
        auto *item = new QListWidgetItem(rowText(lick), m_list);
        item->setToolTip(item->text());
        item->setData(Qt::UserRole, QString::fromStdString(lick.id));
        if (&lick == current) {
            m_list->setCurrentItem(item);
        }
    }
}

/// A lick by its name and key; a page of the app's rhythms by its topic and the numbers it holds ("8분음표 ·
/// 31~40", user 2026-12-16: the topic, not a number); a pattern the user registered by its number and topic.
QString LickPanel::rowText(const routine::Lick &lick) const
{
    const QString name = QString::fromStdString(lick.name);
    if (!rhythm()) {
        return tr("%1 · %2").arg(name, keyName(lick.key.tonic, lick.key.minor));
    }
    const std::string &second = LickLibrary::isBuiltIn(lick) ? lick.source : lick.genre;
    return tr("%1 · %2").arg(name, QString::fromStdString(second));
}

void LickPanel::syncDetails()
{
    const routine::Lick *lick = m_library->current();
    // a page that came with the app has nothing to edit: the list already says what it is
    m_details->setVisible(lick != nullptr && !LickLibrary::isBuiltIn(*lick));
    if (lick == nullptr) {
        return;
    }
    const QSignalBlocker blockName(m_name);
    const QSignalBlocker blockGenre(m_genre);
    const QSignalBlocker blockKey(m_key);
    m_name->setText(QString::fromStdString(lick->name));
    m_genre->setText(QString::fromStdString(lick->genre));
    m_key->setCurrentIndex(m_key->findData(static_cast<int>(lick->key.tonic) + (lick->key.minor ? keysPerMode : 0)));
    m_inferred->setVisible(!rhythm() && lick->key.inferred);
}

bool LickPanel::rhythm() const
{
    return m_library->kind() == routine::PhraseKind::Rhythm;
}

QListWidget *LickPanel::list() const
{
    return m_list;
}

QComboBox *LickPanel::genreFilter() const
{
    return m_filter;
}

QLineEdit *LickPanel::nameEdit() const
{
    return m_name;
}

QLineEdit *LickPanel::genreEdit() const
{
    return m_genre;
}

QComboBox *LickPanel::keyBox() const
{
    return m_key;
}

QLabel *LickPanel::emptyNote() const
{
    return m_empty;
}

QLabel *LickPanel::inferredNote() const
{
    return m_inferred;
}

} // namespace cc::ui
