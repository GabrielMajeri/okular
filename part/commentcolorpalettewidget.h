/*
    SPDX-FileCopyrightText: 2026 Okular Contributors

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef OKULAR_COMMENTCOLORPALETTEWIDGET_H
#define OKULAR_COMMENTCOLORPALETTEWIDGET_H

#include <QColor>
#include <QList>
#include <QStringList>
#include <QWidget>

class QHBoxLayout;
class QToolButton;

/**
 * @short Settings widget to customize the comment and highlight color palette.
 */
class CommentColorPaletteWidget : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QStringList colors READ colors WRITE setColors NOTIFY changed USER true)

public:
    explicit CommentColorPaletteWidget(QWidget *parent = nullptr);
    ~CommentColorPaletteWidget() override = default;

    QStringList colors() const;
    void setColors(const QStringList &colorStrings);

Q_SIGNALS:
    void changed();

private:
    void rebuildSwatches();
    void updateButtonStates();

    QList<QColor> m_colors;
    QHBoxLayout *m_swatchesLayout = nullptr;
    QToolButton *m_addBtn = nullptr;
    QToolButton *m_removeBtn = nullptr;
    QToolButton *m_resetBtn = nullptr;
};

#endif
