/*
    SPDX-FileCopyrightText: 2026 Okular Contributors

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef _OKULAR_HIGHLIGHTTOOLBAR_H_
#define _OKULAR_HIGHLIGHTTOOLBAR_H_

#include "okularpart_export.h"

#include <QColor>
#include <QFrame>
#include <QList>

namespace Okular
{
class Annotation;
}

class QHBoxLayout;
class QToolButton;

/**
 * @short Compact floating toolbar shown when clicking an existing highlight
 * in Browse mode to add/edit a comment, change color, or delete it.
 */
class OKULARPART_EXPORT HighlightToolbarWidget : public QFrame
{
    Q_OBJECT

public:
    static QList<QColor> defaultPalette();
    static QList<QColor> presetColors();
    static QColor defaultColor();

    explicit HighlightToolbarWidget(QWidget *parent = nullptr);
    ~HighlightToolbarWidget() override = default;

    void reloadPalette();
    void showForAnnotation(Okular::Annotation *annot, int pageNumber, const QRect &annotViewportRect, const QRect &viewportBounds, bool canModify, bool canRemove);
    void reposition(const QRect &annotViewportRect, const QRect &viewportBounds);
    void clear();

    Okular::Annotation *annotation() const;
    int pageNumber() const;

Q_SIGNALS:
    void commentRequested(Okular::Annotation *annot, int pageNumber);
    void colorSelected(Okular::Annotation *annot, int pageNumber, const QColor &color);
    void deleteRequested(Okular::Annotation *annot, int pageNumber);

protected:
    void changeEvent(QEvent *event) override;

private:
    void updateThemeStyle();
    void updateSwatchSelection(const QColor &currentColor);

    Okular::Annotation *m_annotation = nullptr;
    int m_pageNumber = -1;
    QToolButton *m_commentBtn = nullptr;
    QHBoxLayout *m_swatchesLayout = nullptr;
    QList<QToolButton *> m_swatchBtns;
    QToolButton *m_deleteBtn = nullptr;
    bool m_canModify = true;
    bool m_updatingStyle = false;
};

#endif
