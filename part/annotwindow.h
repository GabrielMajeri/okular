/*
    SPDX-FileCopyrightText: 2006 Chu Xiaodong <xiaodongchu@gmail.com>
    SPDX-FileCopyrightText: 2006 Pino Toscano <pino@kde.org>

    Work sponsored by the LiMux project of the city of Munich:
    SPDX-FileCopyrightText: 2017 Klarälvdalens Datakonsult AB a KDAB Group company <info@kdab.com>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef _ANNOTWINDOW_H_
#define _ANNOTWINDOW_H_

#include <QColor>
#include <QFrame>

namespace Okular
{
class Annotation;
class Document;
}

namespace GuiUtils
{
class LatexRenderer;
}

class KTextEdit;
class MovableTitle;
class QMenu;
class QPushButton;

class AnnotWindow : public QFrame
{
    Q_OBJECT
public:
    AnnotWindow(QWidget *parent, Okular::Annotation *annot, Okular::Document *document, int page, bool isNewComment = false);
    ~AnnotWindow() override;

    void reloadInfo();

    Okular::Annotation *annotation() const;
    int pageNumber() const;

    void updateAnnotation(Okular::Annotation *a);

    bool isUserMoved() const;
    void setUserMoved(bool moved);
    bool isNewComment() const;

    void commitAndClose();
    void cancelAndClose();

private:
    QWidget *m_accentBar = nullptr;
    MovableTitle *m_title = nullptr;
    KTextEdit *textEdit = nullptr;
    QPushButton *m_cancelBtn = nullptr;
    QPushButton *m_postBtn = nullptr;
    QColor m_color;
    GuiUtils::LatexRenderer *m_latexRenderer = nullptr;
    Okular::Annotation *m_annot = nullptr;
    Okular::Document *m_document = nullptr;
    int m_page = 0;
    QString m_initialContents;
    bool m_isNewComment = false;
    bool m_committed = false;
    bool m_userMoved = false;
    bool m_closing = false;
    bool m_updatingStyle = false;

public Q_SLOTS:
    void renderLatex(bool render);

protected:
    void showEvent(QShowEvent *event) override;
    void changeEvent(QEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private Q_SLOTS:
    void slotOptionBtn();
    void slotTextChanged();
    void slotHandleContentsChangedByUndoRedo(Okular::Annotation *annot, const QString &contents, int cursorPos, int anchorPos);

private:
    void updateThemeStyle();
    void updateButtonStates();

Q_SIGNALS:
    void containsLatex(bool);
    void deleteAnnotationRequested(Okular::Annotation *annot, int pageNumber);
    void changeColorRequested(Okular::Annotation *annot, int pageNumber, const QColor &color);
    void propertiesRequested(Okular::Annotation *annot, int pageNumber);
};

#endif
