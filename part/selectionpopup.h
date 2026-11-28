/*
    SPDX-FileCopyrightText: 2026 Okular Contributors

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef _OKULAR_SELECTIONPOPUP_H_
#define _OKULAR_SELECTIONPOPUP_H_

#include <QFrame>

#include "core/annotations.h"

class QToolButton;
class QWidget;

/**
 * @short Floating toolbar displayed near a text selection for quick commenting,
 * highlighting, markup, and copying actions.
 */
class SelectionPopupWidget : public QFrame
{
    Q_OBJECT

public:
    explicit SelectionPopupWidget(QWidget *parent = nullptr);
    ~SelectionPopupWidget() override = default;

    void popupNear(const QRect &anchorViewportRect, const QRect &viewportBounds, bool allowNotes, bool allowCopy);

Q_SIGNALS:
    void addCommentRequested();
    void addMarkupRequested(Okular::HighlightAnnotation::HighlightType type);
    void copyRequested(bool withoutLineBreaks);

protected:
    void changeEvent(QEvent *event) override;

private:
    void updateThemeStyle();

    QWidget *m_notesRow = nullptr;
    QFrame *m_divider = nullptr;
    QWidget *m_copyRow = nullptr;
    bool m_updatingStyle = false;
};

#endif
