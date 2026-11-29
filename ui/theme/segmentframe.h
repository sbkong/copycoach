// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QWidget>

#include <vector>

class QGridLayout;
class QToolButton;

// The one shape every exclusive choice takes (design review 2026-11-29, Fluent "one shape for interactive
// elements"): a rounded outline around flat buttons, the chosen one filled with the selection colour and set
// in Body Strong. Replaces the three looks the routine had (auto-raise pairs, a tab bar, loose inspector rows).
// One frame = one auto-exclusive group, so two frames never uncheck each other.
namespace cc::ui
{

class Theme;

class SegmentFrame : public QWidget
{
    Q_OBJECT
public:
    explicit SegmentFrame(const Theme &theme, QWidget *parent = nullptr);

    /// Buttons wrap after this many (0 = one row); set before the first addButton.
    void setColumns(int columns);
    /// A checkable, auto-exclusive button in the frame; `accessible` names it for tests and screen readers.
    QToolButton *addButton(const QString &text, const QString &accessible);
    [[nodiscard]] const std::vector<QToolButton *> &buttons() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    const Theme *m_theme;
    QGridLayout *m_grid;
    int m_columns = 0;
    std::vector<QToolButton *> m_buttons;
};

} // namespace cc::ui
