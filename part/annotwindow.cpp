/*
    SPDX-FileCopyrightText: 2006 Chu Xiaodong <xiaodongchu@gmail.com>
    SPDX-FileCopyrightText: 2006 Pino Toscano <pino@kde.org>

    Work sponsored by the LiMux project of the city of Munich:
    SPDX-FileCopyrightText: 2017 Klarälvdalens Datakonsult AB a KDAB Group company <info@kdab.com>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "annotwindow.h"

// qt/kde includes
#include <KLocalizedString>
#include <KMessageBox>
#include <KTextEdit>
#include <QAction>
#include <QApplication>
#include <QBoxLayout>
#include <QClipboard>
#include <QColorDialog>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLayout>
#include <QList>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSizeGrip>
#include <QStyle>
#include <QTimer>
#include <QToolButton>

// local includes
#include "core/annotations.h"
#include "core/document.h"
#include "core/utils.h"
#include "highlighttoolbar.h"
#include "latexrenderer.h"
#include "settings.h"

namespace
{
QIcon createColorSwatchIcon(const QColor &color)
{
    QPixmap pix(14, 14);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(color.darker(140), 1));
    p.setBrush(color);
    p.drawEllipse(1, 1, 12, 12);
    return QIcon(pix);
}
}

class CloseButton : public QToolButton
{
    Q_OBJECT

public:
    explicit CloseButton(QWidget *parent = nullptr)
        : QToolButton(parent)
    {
        setObjectName(QStringLiteral("AnnotWindowCloseBtn"));
        setAutoRaise(true);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        setFixedSize(22, 22);
        setIconSize(QSize(14, 14));
        const QIcon closeIcon = QIcon::fromTheme(QStringLiteral("window-close"));
        setIcon(!closeIcon.isNull() ? closeIcon : style()->standardIcon(QStyle::SP_DockWidgetCloseButton));
        setToolTip(i18n("Close this note"));
        setCursor(Qt::ArrowCursor);
        setFocusPolicy(Qt::NoFocus);
    }
};

class MovableTitle : public QWidget
{
    Q_OBJECT

public:
    explicit MovableTitle(AnnotWindow *parent, int numberPreviousAnnotation = 0)
        : QWidget(parent)
        , m_annotWindow(parent)
    {
        countPreviousAnnotation = numberPreviousAnnotation;

        QVBoxLayout *mainlay = new QVBoxLayout(this);
        mainlay->setContentsMargins(0, 0, 0, 0);
        mainlay->setSpacing(4);

        // Header row: Author + Timestamp on the left, Options (...) and Close (x) on the right
        QHBoxLayout *headerLay = new QHBoxLayout();
        headerLay->setContentsMargins(0, 0, 0, 0);
        headerLay->setSpacing(6);

        authorAndDateLabel = new QLabel(this);
        authorAndDateLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        authorAndDateLabel->setCursor(Qt::SizeAllCursor);
        authorAndDateLabel->setTextFormat(Qt::RichText);
        headerLay->addWidget(authorAndDateLabel);

        optionButton = new QToolButton(this);
        optionButton->setObjectName(QStringLiteral("AnnotWindowOptionsBtn"));
        optionButton->setAutoRaise(true);
        optionButton->setFocusPolicy(Qt::NoFocus);
        optionButton->setFixedSize(22, 22);
        optionButton->setToolTip(i18n("Options"));
        const QIcon menuIcon = QIcon::fromTheme(QStringLiteral("overflow-menu"));
        if (!menuIcon.isNull()) {
            optionButton->setIcon(menuIcon);
            optionButton->setIconSize(QSize(14, 14));
        } else {
            optionButton->setText(QStringLiteral("⋯"));
        }
        headerLay->addWidget(optionButton);

        CloseButton *closeBtn = new CloseButton(this);
        connect(closeBtn, &QAbstractButton::clicked, parent, [parent]() {
            if (parent->isNewComment()) {
                parent->cancelAndClose();
            } else {
                parent->commitAndClose();
            }
        });
        headerLay->addWidget(closeBtn);

        mainlay->addLayout(headerLay);

        // Previous reply history (if any)
        QScrollArea *scrollArea = new QScrollArea(this);
        scrollArea->setWidgetResizable(true);
        scrollArea->setFrameStyle(QFrame::NoFrame);
        scrollArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        QWidget *scrollContainer = new QWidget(scrollArea);
        QVBoxLayout *scrollLayout = new QVBoxLayout(scrollContainer);
        scrollLayout->setContentsMargins(0, 0, 0, 0);
        scrollLayout->setSpacing(4);

        for (qsizetype i = 0; i < numberPreviousAnnotation; i++) {
            QLabel *newAuthorLabel = new QLabel(this);
            newAuthorLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
            listPreviousAuthorAndDateLabel.append(newAuthorLabel);
            scrollLayout->addWidget(newAuthorLabel);

            QLabel *newContentsLabel = new QLabel(this);
            newContentsLabel->setWordWrap(true);
            newContentsLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
            listPreviousContentLabel.append(newContentsLabel);
            scrollLayout->addWidget(newContentsLabel);

            QFrame *line = new QFrame(scrollContainer);
            line->setFrameShape(QFrame::HLine);
            line->setFrameShadow(QFrame::Plain);
            scrollLayout->addWidget(line);
        }

        scrollArea->setWidget(scrollContainer);
        if (numberPreviousAnnotation > 0) {
            mainlay->addWidget(scrollArea);
        } else {
            scrollArea->hide();
        }
        setScrollArea(scrollArea);

        // Optional LaTeX render toggle
        latexButton = new QToolButton(this);
        QString latextext = i18n("This annotation may contain LaTeX code.\nClick here to render.");
        latexButton->setText(latextext);
        latexButton->setAutoRaise(true);
        QSize s = QFontMetrics(latexButton->font()).boundingRect(0, 0, 260, 100, 0, latextext).size() + QSize(8, 8);
        latexButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        latexButton->setFixedSize(s);
        latexButton->setCheckable(true);
        latexButton->setVisible(false);
        connect(latexButton, &QToolButton::clicked, parent, &AnnotWindow::renderLatex);
        connect(parent, &AnnotWindow::containsLatex, latexButton, &QWidget::setVisible);
        mainlay->addWidget(latexButton);

        authorAndDateLabel->installEventFilter(this);
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched != authorAndDateLabel) {
            return false;
        }

        QMouseEvent *me = nullptr;
        switch (event->type()) {
        case QEvent::MouseButtonPress:
            me = static_cast<QMouseEvent *>(event);
            mousePressPos = me->pos();
            parentWidget()->raise();
            break;
        case QEvent::MouseButtonRelease:
            mousePressPos = QPoint();
            break;
        case QEvent::MouseMove: {
            if (mousePressPos.isNull()) {
                return false;
            }
            me = static_cast<QMouseEvent *>(event);

            const QWidget *container = parentWidget()->parentWidget();
            if (!container) {
                return false;
            }
            const QPoint topLeftPoint(0, 0);
            const int viewportHeight = container->height();
            const int viewportWidth = container->width();

            QPoint newPositionPoint = me->pos() - mousePressPos + parentWidget()->pos();
            const int annotHeight = parentWidget()->height();
            const int annotWidth = parentWidget()->width();

            if (newPositionPoint.x() < topLeftPoint.x()) {
                newPositionPoint.setX(topLeftPoint.x());
            } else if (newPositionPoint.x() + annotWidth > topLeftPoint.x() + viewportWidth) {
                newPositionPoint.setX(qMax(0, topLeftPoint.x() + viewportWidth - annotWidth));
            }

            if (newPositionPoint.y() < topLeftPoint.y()) {
                newPositionPoint.setY(topLeftPoint.y());
            } else if (newPositionPoint.y() + annotHeight > topLeftPoint.y() + viewportHeight) {
                newPositionPoint.setY(qMax(0, topLeftPoint.y() + viewportHeight - annotHeight));
            }

            m_annotWindow->setUserMoved(true);
            parentWidget()->move(newPositionPoint);
            break;
        }
        default:
            return false;
        }
        return true;
    }

    int numberPreviousAnnotation() const
    {
        return countPreviousAnnotation;
    }

    void setAuthorAndDate(const QString &author, const QDateTime &dt)
    {
        QString auth = author.trimmed();
        if (auth.isEmpty()) {
            auth = Okular::Settings::identityAuthor().trimmed();
        }
        if (auth.isEmpty()) {
            auth = i18n("Unknown author");
        }

        const QString dateTime = dt.isValid() ? QLocale().toString(dt.toLocalTime(), QLocale::ShortFormat) : QString();
        const QString mutedColor = palette().color(QPalette::PlaceholderText).name();

        if (dateTime.isEmpty()) {
            authorAndDateLabel->setText(QStringLiteral("<b>%1</b>").arg(auth.toHtmlEscaped()));
        } else {
            authorAndDateLabel->setText(QStringLiteral("<b>%1</b> <span style=\"color:%2; font-size:small;\">%3</span>").arg(auth.toHtmlEscaped(), mutedColor, dateTime.toHtmlEscaped()));
        }
    }

    void connectOptionButton(QObject *recv, const char *method)
    {
        connect(optionButton, SIGNAL(clicked()), recv, method);
    }

    void uncheckLatexButton()
    {
        latexButton->setChecked(false);
    }

    void setAuthorAndDateAtList(int index, const QString &author, const QDateTime &dt)
    {
        if (index < listPreviousAuthorAndDateLabel.size()) {
            const QString auth = (author.isNull() || author.isEmpty()) ? i18n("Unknown author") : author;
            const QString dateTime = dt.isValid() ? QLocale().toString(dt.toLocalTime(), QLocale::ShortFormat) : i18n("No date recognized");
            listPreviousAuthorAndDateLabel[index]->setText(QStringLiteral("> %1 (%2)").arg(auth, dateTime));
        }
    }

    void setContentAtList(int index, const QString &content)
    {
        if (index < listPreviousContentLabel.size()) {
            listPreviousContentLabel[index]->setText(content);
        }
    }

    void setScrollArea(QScrollArea *scrollArea)
    {
        scrollAr = scrollArea;
    }

    QScrollArea *scrollArea() const
    {
        return scrollAr;
    }

private:
    AnnotWindow *m_annotWindow = nullptr;
    int countPreviousAnnotation = 0;
    QList<QLabel *> listPreviousAuthorAndDateLabel;
    QList<QLabel *> listPreviousContentLabel;
    QLabel *authorAndDateLabel = nullptr;
    QPoint mousePressPos;
    QToolButton *optionButton = nullptr;
    QToolButton *latexButton = nullptr;
    QScrollArea *scrollAr = nullptr;
};

// Qt::SubWindow is needed to make QSizeGrip work
AnnotWindow::AnnotWindow(QWidget *parent, Okular::Annotation *annot, Okular::Document *document, int page, bool isNewComment)
    : QFrame(parent, Qt::SubWindow)
    , m_annot(annot)
    , m_document(document)
    , m_page(page)
    , m_initialContents(annot->contents())
    , m_isNewComment(isNewComment)
{
    setAutoFillBackground(true);
    setFrameStyle(NoFrame);
    setAttribute(Qt::WA_DeleteOnClose);
    setObjectName(QStringLiteral("AnnotWindow"));
    setMinimumSize(240, 150);
    installEventFilter(this);

    auto *shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(18);
    shadow->setOffset(0, 4);
    shadow->setColor(QColor(0, 0, 0, 75));
    setGraphicsEffect(shadow);

    const bool canEditAnnotation = m_document->canModifyPageAnnotation(annot);

    int countNumberPreviousAnnotation = 0;
    Okular::Annotation *currentAnnot = annot;
    while (currentAnnot) {
        Okular::Annotation *child = currentAnnot->previousAnnotation();
        if (child) {
            countNumberPreviousAnnotation++;
            currentAnnot = child;
        } else {
            break;
        }
    }

    QVBoxLayout *outerLay = new QVBoxLayout(this);
    outerLay->setContentsMargins(0, 0, 0, 0);
    outerLay->setSpacing(0);

    m_accentBar = new QWidget(this);
    m_accentBar->setFixedHeight(4);
    outerLay->addWidget(m_accentBar);

    QVBoxLayout *mainlay = new QVBoxLayout();
    mainlay->setContentsMargins(10, 8, 10, 6);
    mainlay->setSpacing(6);
    outerLay->addLayout(mainlay);

    m_title = new MovableTitle(this, countNumberPreviousAnnotation);
    mainlay->addWidget(m_title);

    textEdit = new KTextEdit(this);
    textEdit->setFrameStyle(QFrame::NoFrame);
    textEdit->setAcceptRichText(false);
    textEdit->setPlainText(m_initialContents);
    textEdit->setPlaceholderText(i18n("Add a comment…"));
    textEdit->installEventFilter(this);
    textEdit->setUndoRedoEnabled(true);
    textEdit->setMinimumHeight(68);

    connect(textEdit, &KTextEdit::textChanged, this, &AnnotWindow::slotTextChanged);
    connect(m_document, &Okular::Document::annotationContentsChangedByUndoRedo, this, &AnnotWindow::slotHandleContentsChangedByUndoRedo);

    if (!canEditAnnotation) {
        textEdit->setReadOnly(true);
    }

    mainlay->addWidget(textEdit, 1);

    QHBoxLayout *lowerlay = new QHBoxLayout();
    lowerlay->setContentsMargins(0, 2, 0, 0);
    lowerlay->setSpacing(6);

    lowerlay->addStretch(1);

    m_cancelBtn = new QPushButton(i18n("Cancel"), this);
    m_cancelBtn->setObjectName(QStringLiteral("AnnotWindowCancelBtn"));
    m_cancelBtn->setFlat(true);
    m_cancelBtn->setFocusPolicy(Qt::NoFocus);
    connect(m_cancelBtn, &QPushButton::clicked, this, &AnnotWindow::cancelAndClose);
    lowerlay->addWidget(m_cancelBtn);

    m_postBtn = new QPushButton(m_isNewComment || m_initialContents.isEmpty() ? i18n("Post") : i18n("Save"), this);
    m_postBtn->setObjectName(QStringLiteral("AnnotWindowPostBtn"));
    m_postBtn->setFocusPolicy(Qt::NoFocus);
    connect(m_postBtn, &QPushButton::clicked, this, &AnnotWindow::commitAndClose);
    lowerlay->addWidget(m_postBtn);

    QSizeGrip *sb = new QSizeGrip(this);
    lowerlay->addWidget(sb, 0, Qt::AlignBottom);

    if (!canEditAnnotation) {
        m_cancelBtn->hide();
        m_postBtn->hide();
    }

    mainlay->addLayout(lowerlay);

    m_latexRenderer = new GuiUtils::LatexRenderer();
    Q_EMIT containsLatex(GuiUtils::LatexRenderer::mightContainLatex(m_annot->contents())); // clazy:exclude=incorrect-emit

    m_title->connectOptionButton(this, SLOT(slotOptionBtn()));

    resize(300, 210);

    reloadInfo();
    updateButtonStates();

    QScrollArea *scrollArea = m_title->scrollArea();
    if (scrollArea && countNumberPreviousAnnotation > 0) {
        if (scrollArea->widget() && scrollArea->widget()->layout()) {
            int contentHeight = scrollArea->widget()->layout()->sizeHint().height();
            int finalHeight = qBound(5, contentHeight + 5, 110);
            scrollArea->setFixedHeight(finalHeight);
        }

        if (scrollArea->verticalScrollBar()) {
            QTimer::singleShot(20, this, [scrollArea]() { scrollArea->verticalScrollBar()->setValue(scrollArea->verticalScrollBar()->maximum()); });
        }
    }
}

AnnotWindow::~AnnotWindow()
{
    delete m_latexRenderer;
    delete textEdit;
}

Okular::Annotation *AnnotWindow::annotation() const
{
    return m_annot;
}

void AnnotWindow::updateAnnotation(Okular::Annotation *a)
{
    m_annot = a;
}

bool AnnotWindow::isUserMoved() const
{
    return m_userMoved;
}

void AnnotWindow::setUserMoved(bool moved)
{
    m_userMoved = moved;
}

bool AnnotWindow::isNewComment() const
{
    return m_isNewComment && !m_committed;
}

void AnnotWindow::commitAndClose()
{
    if (m_closing) {
        return;
    }

    const QString newContents = textEdit->toPlainText();
    if (m_isNewComment && !m_committed && newContents.trimmed().isEmpty()) {
        cancelAndClose();
        return;
    }

    m_closing = true;
    if (m_annot && m_document->canModifyPageAnnotation(m_annot) && newContents != m_annot->contents()) {
        const int cursorPos = textEdit->textCursor().position();
        m_document->editPageAnnotationContents(m_page, m_annot, newContents, cursorPos, 0, 0);
        m_committed = true;
        m_isNewComment = false;
        m_initialContents = newContents;
    } else if (!newContents.trimmed().isEmpty()) {
        m_committed = true;
        m_isNewComment = false;
    }

    close();
}

void AnnotWindow::cancelAndClose()
{
    if (m_closing) {
        return;
    }
    m_closing = true;

    if (m_isNewComment && !m_committed && m_annot && m_document->canRemovePageAnnotation(m_annot)) {
        Okular::Document *doc = m_document;
        Okular::Annotation *annotToRemove = m_annot;
        const int page = m_page;
        m_annot = nullptr;
        // removePageAnnotation triggers PageView::notifyPageChanged synchronously,
        // which removes and deletes this AnnotWindow from m_annowindows.
        doc->removePageAnnotation(page, annotToRemove);
        return;
    }

    close();
}

void AnnotWindow::reloadInfo()
{
    if (!m_annot) {
        return;
    }

    QColor newcolor;
    if (m_annot->subType() == Okular::Annotation::AText) {
        Okular::TextAnnotation *textAnn = static_cast<Okular::TextAnnotation *>(m_annot);
        if (textAnn->textType() == Okular::TextAnnotation::InPlace && textAnn->inplaceIntent() == Okular::TextAnnotation::TypeWriter) {
            newcolor = QColor(0xfd, 0xfd, 0x96);
        }
    }
    if (!newcolor.isValid()) {
        newcolor = m_annot->style().color().isValid() ? QColor(m_annot->style().color().red(), m_annot->style().color().green(), m_annot->style().color().blue(), 255) : HighlightToolbarWidget::defaultColor();
    }
    m_color = newcolor;
    updateThemeStyle();

    Okular::Annotation *parent = m_annot;
    Okular::Annotation *child = nullptr;
    int count = m_title->numberPreviousAnnotation() - 1;

    while (parent) {
        child = parent->previousAnnotation();
        if (child) {
            m_title->setAuthorAndDateAtList(count, child->author(), child->modificationDate());
            m_title->setContentAtList(count, child->contents());
            parent = child;
        } else {
            break;
        }
        count--;
    }

    m_title->setAuthorAndDate(m_annot->author(), m_annot->modificationDate());
}

int AnnotWindow::pageNumber() const
{
    return m_page;
}

void AnnotWindow::showEvent(QShowEvent *event)
{
    QFrame::showEvent(event);
    textEdit->setFocus();
}

void AnnotWindow::changeEvent(QEvent *event)
{
    QFrame::changeEvent(event);
    if (!m_updatingStyle && (event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange)) {
        updateThemeStyle();
        if (m_annot) {
            m_title->setAuthorAndDate(m_annot->author(), m_annot->modificationDate());
        }
    }
}

bool AnnotWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == this && event->type() == QEvent::MouseButtonPress) {
        raise();
    } else if (watched == textEdit) {
        if (event->type() == QEvent::ShortcutOverride) {
            QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
            const bool isCtrlEnter = (keyEvent->modifiers() & Qt::ControlModifier) && (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter);
            if (keyEvent->key() == Qt::Key_Escape || isCtrlEnter) {
                event->accept();
                return true;
            }
        } else if (event->type() == QEvent::KeyPress) {
            QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
            if ((keyEvent->modifiers() & Qt::ControlModifier) && (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter)) {
                commitAndClose();
                return true;
            } else if (keyEvent->key() == Qt::Key_Escape) {
                cancelAndClose();
                return true;
            }
        } else if (event->type() == QEvent::FocusIn) {
            raise();
        }
    }
    return QFrame::eventFilter(watched, event);
}

void AnnotWindow::slotOptionBtn()
{
    if (!m_annot) {
        return;
    }

    QMenu menu(this);
    const bool canEdit = m_document->canModifyPageAnnotation(m_annot);

    if (canEdit) {
        QMenu *colorMenu = menu.addMenu(i18n("Change Color"));
        const QList<QColor> colors = HighlightToolbarWidget::presetColors();
        for (const QColor &c : colors) {
            QAction *colorAct = colorMenu->addAction(createColorSwatchIcon(c), c.name());
            connect(colorAct, &QAction::triggered, this, [this, c]() { Q_EMIT changeColorRequested(m_annot, m_page, c); });
        }
        colorMenu->addSeparator();
        QAction *customColorAct = colorMenu->addAction(QIcon::fromTheme(QStringLiteral("color-picker"), QIcon::fromTheme(QStringLiteral("preferences-desktop-color"))), i18n("Custom Color…"));
        connect(customColorAct, &QAction::triggered, this, [this]() {
            if (!m_annot) {
                return;
            }
            const QColor chosen = QColorDialog::getColor(m_color.isValid() ? m_color : HighlightToolbarWidget::defaultColor(), this, i18n("Choose Annotation Color"));
            if (chosen.isValid() && m_annot) {
                Q_EMIT changeColorRequested(m_annot, m_page, chosen);
            }
        });
    }

    QAction *copyAct = menu.addAction(QIcon::fromTheme(QStringLiteral("edit-copy")), i18n("Copy Comment Text"));
    copyAct->setEnabled(!textEdit->toPlainText().isEmpty());
    connect(copyAct, &QAction::triggered, this, [this]() { QApplication::clipboard()->setText(textEdit->toPlainText(), QClipboard::Clipboard); });

    QAction *propsAct = menu.addAction(QIcon::fromTheme(QStringLiteral("configure")), i18n("Properties…"));
    connect(propsAct, &QAction::triggered, this, [this]() { Q_EMIT propertiesRequested(m_annot, m_page); });

    menu.addSeparator();

    QAction *deleteAct = menu.addAction(QIcon::fromTheme(QStringLiteral("edit-delete"), QIcon::fromTheme(QStringLiteral("list-remove"))), i18n("Delete"));
    deleteAct->setEnabled(m_document->isAllowed(Okular::AllowNotes) && m_document->canRemovePageAnnotation(m_annot));
    connect(deleteAct, &QAction::triggered, this, [this]() {
        if (m_annot) {
            Okular::Annotation *annotToDelete = m_annot;
            const int page = m_page;
            m_closing = true;
            m_annot = nullptr;
            Q_EMIT deleteAnnotationRequested(annotToDelete, page);
        }
    });

    menu.exec(QCursor::pos());
}

void AnnotWindow::slotTextChanged()
{
    Q_EMIT containsLatex(GuiUtils::LatexRenderer::mightContainLatex(textEdit->toPlainText()));
    updateButtonStates();
}

void AnnotWindow::renderLatex(bool render)
{
    if (render) {
        textEdit->setReadOnly(true);
        disconnect(textEdit, &KTextEdit::textChanged, this, &AnnotWindow::slotTextChanged);
        textEdit->setAcceptRichText(true);
        QString contents = textEdit->toPlainText();
        contents = Qt::convertFromPlainText(contents);
        QColor fontColor = textEdit->textColor();
        int fontSize = textEdit->fontPointSize();
        QString latexOutput;
        GuiUtils::LatexRenderer::Error errorCode = m_latexRenderer->renderLatexInHtml(contents, fontColor, fontSize, Okular::Utils::realDpi(nullptr).width(), latexOutput);
        switch (errorCode) {
        case GuiUtils::LatexRenderer::LatexNotFound:
            KMessageBox::error(this, i18n("Cannot find latex executable."), i18n("LaTeX rendering failed"));
            m_title->uncheckLatexButton();
            renderLatex(false);
            break;
        case GuiUtils::LatexRenderer::DvipngNotFound:
            KMessageBox::error(this, i18n("Cannot find dvipng executable."), i18n("LaTeX rendering failed"));
            m_title->uncheckLatexButton();
            renderLatex(false);
            break;
        case GuiUtils::LatexRenderer::LatexFailed:
            KMessageBox::detailedError(this, i18n("A problem occurred during the execution of the 'latex' command."), latexOutput, i18n("LaTeX rendering failed"));
            m_title->uncheckLatexButton();
            renderLatex(false);
            break;
        case GuiUtils::LatexRenderer::DvipngFailed:
            KMessageBox::error(this, i18n("A problem occurred during the execution of the 'dvipng' command."), i18n("LaTeX rendering failed"));
            m_title->uncheckLatexButton();
            renderLatex(false);
            break;
        case GuiUtils::LatexRenderer::NoError:
        default:
            textEdit->setHtml(contents);
            break;
        }
    } else {
        textEdit->setAcceptRichText(false);
        textEdit->setPlainText(m_annot ? m_annot->contents() : QString());
        connect(textEdit, &KTextEdit::textChanged, this, &AnnotWindow::slotTextChanged);
        textEdit->setReadOnly(!m_annot || !m_document->canModifyPageAnnotation(m_annot));
    }
}

void AnnotWindow::slotHandleContentsChangedByUndoRedo(Okular::Annotation *annot, const QString &contents, int cursorPos, int anchorPos)
{
    if (annot != m_annot) {
        return;
    }

    {
        const QSignalBlocker blocker(textEdit);
        textEdit->setPlainText(contents);
    }
    m_initialContents = contents;
    QTextCursor c = textEdit->textCursor();
    c.setPosition(qBound(0, anchorPos, contents.size()));
    c.setPosition(qBound(0, cursorPos, contents.size()), QTextCursor::KeepAnchor);
    textEdit->setTextCursor(c);
    textEdit->setFocus();
    Q_EMIT containsLatex(GuiUtils::LatexRenderer::mightContainLatex(contents));
    updateButtonStates();
}

void AnnotWindow::updateThemeStyle()
{
    if (m_updatingStyle) {
        return;
    }
    m_updatingStyle = true;
    const QPalette pal = palette();
    const QString bg = pal.color(QPalette::Base).name();
    const QString border = pal.color(QPalette::Mid).name();
    const QString textCol = pal.color(QPalette::Text).name();
    const QString accent = pal.color(QPalette::Highlight).name();
    const QString accentText = pal.color(QPalette::HighlightedText).name();
    const QString disabledBg = pal.color(QPalette::Button).name();
    const QString disabledText = pal.color(QPalette::Disabled, QPalette::ButtonText).name();
    const QString barColor = m_color.isValid() ? m_color.name() : HighlightToolbarWidget::defaultColor().name();

    setStyleSheet(QStringLiteral(
        "AnnotWindow {"
        "  background-color: %1;"
        "  border: 1px solid %2;"
        "  border-radius: 8px;"
        "}"
        "AnnotWindow KTextEdit {"
        "  background-color: %1;"
        "  color: %3;"
        "  border: 1px solid %2;"
        "  border-radius: 4px;"
        "  padding: 4px;"
        "}"
        "AnnotWindow KTextEdit:focus {"
        "  border: 1px solid %4;"
        "}"
        "AnnotWindow QPushButton#AnnotWindowPostBtn {"
        "  background-color: %4;"
        "  color: %5;"
        "  border: none;"
        "  border-radius: 4px;"
        "  padding: 4px 12px;"
        "  font-weight: bold;"
        "}"
        "AnnotWindow QPushButton#AnnotWindowPostBtn:disabled {"
        "  background-color: %6;"
        "  color: %7;"
        "}"
        "AnnotWindow QPushButton#AnnotWindowCancelBtn {"
        "  color: %3;"
        "  border: none;"
        "  border-radius: 4px;"
        "  padding: 4px 8px;"
        "}")
                      .arg(bg, border, textCol, accent, accentText, disabledBg, disabledText));

    if (m_accentBar) {
        m_accentBar->setStyleSheet(QStringLiteral("background-color: %1; border-top-left-radius: 7px; border-top-right-radius: 7px;").arg(barColor));
    }
    m_updatingStyle = false;
}

void AnnotWindow::updateButtonStates()
{
    if (!m_postBtn) {
        return;
    }

    const QString current = textEdit->toPlainText();
    if (isNewComment()) {
        m_postBtn->setText(i18n("Post"));
        m_postBtn->setEnabled(!current.trimmed().isEmpty());
    } else {
        m_postBtn->setText(m_initialContents.isEmpty() ? i18n("Post") : i18n("Save"));
        m_postBtn->setEnabled(current != m_initialContents);
    }
}

#include "annotwindow.moc"
#include "moc_annotwindow.cpp"
