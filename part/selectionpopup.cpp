/*
    SPDX-FileCopyrightText: 2026 Okular Contributors

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "selectionpopup.h"

#include <KLocalizedString>
#include <QEvent>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QIcon>
#include <QPalette>
#include <QToolButton>
#include <QVBoxLayout>

SelectionPopupWidget::SelectionPopupWidget(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("SelectionPopupWidget"));
    setFocusPolicy(Qt::NoFocus);
    setAutoFillBackground(true);

    auto *shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(16);
    shadow->setOffset(0, 3);
    shadow->setColor(QColor(0, 0, 0, 70));
    setGraphicsEffect(shadow);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(6, 6, 6, 6);
    mainLayout->setSpacing(4);

    // Top row: quick comment + text markup buttons
    m_notesRow = new QWidget(this);
    auto *notesLayout = new QHBoxLayout(m_notesRow);
    notesLayout->setContentsMargins(0, 0, 0, 0);
    notesLayout->setSpacing(2);

    auto makeIconButton = [this](const QString &objectName, const QIcon &icon, const QString &tooltip, const QString &fallbackText) {
        auto *btn = new QToolButton(m_notesRow);
        btn->setObjectName(objectName);
        btn->setAutoRaise(true);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setIconSize(QSize(18, 18));
        btn->setFixedSize(30, 28);
        btn->setToolTip(tooltip);
        if (!icon.isNull()) {
            btn->setIcon(icon);
        } else {
            btn->setText(fallbackText);
        }
        return btn;
    };

    QToolButton *commentBtn = makeIconButton(
        QStringLiteral("SelectionPopupCommentBtn"),
        QIcon::fromTheme(QStringLiteral("edit-comment"), QIcon::fromTheme(QStringLiteral("document-edit"))),
        i18n("Add Comment"),
        QStringLiteral("💬"));
    connect(commentBtn, &QToolButton::clicked, this, &SelectionPopupWidget::addCommentRequested);
    notesLayout->addWidget(commentBtn);

    QToolButton *highlightBtn = makeIconButton(
        QStringLiteral("SelectionPopupHighlightBtn"),
        QIcon::fromTheme(QStringLiteral("draw-highlight")),
        i18n("Highlight"),
        QStringLiteral("H"));
    connect(highlightBtn, &QToolButton::clicked, this, [this]() { Q_EMIT addMarkupRequested(Okular::HighlightAnnotation::Highlight); });
    notesLayout->addWidget(highlightBtn);

    QToolButton *underlineBtn = makeIconButton(
        QStringLiteral("SelectionPopupUnderlineBtn"),
        QIcon::fromTheme(QStringLiteral("format-text-underline")),
        i18n("Underline"),
        QStringLiteral("U"));
    connect(underlineBtn, &QToolButton::clicked, this, [this]() { Q_EMIT addMarkupRequested(Okular::HighlightAnnotation::Underline); });
    notesLayout->addWidget(underlineBtn);

    QToolButton *strikeBtn = makeIconButton(
        QStringLiteral("SelectionPopupStrikeOutBtn"),
        QIcon::fromTheme(QStringLiteral("format-text-strikethrough")),
        i18n("Strikethrough"),
        QStringLiteral("S"));
    connect(strikeBtn, &QToolButton::clicked, this, [this]() { Q_EMIT addMarkupRequested(Okular::HighlightAnnotation::StrikeOut); });
    notesLayout->addWidget(strikeBtn);

    notesLayout->addStretch(1);
    mainLayout->addWidget(m_notesRow);

    m_divider = new QFrame(this);
    m_divider->setFrameShape(QFrame::HLine);
    m_divider->setFrameShadow(QFrame::Plain);
    mainLayout->addWidget(m_divider);

    // Bottom row: copy actions
    m_copyRow = new QWidget(this);
    auto *copyLayout = new QVBoxLayout(m_copyRow);
    copyLayout->setContentsMargins(0, 0, 0, 0);
    copyLayout->setSpacing(1);

    auto makeActionButton = [this](const QString &objectName, const QIcon &icon, const QString &text) {
        auto *btn = new QToolButton(m_copyRow);
        btn->setObjectName(objectName);
        btn->setAutoRaise(true);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        btn->setIconSize(QSize(16, 16));
        btn->setIcon(icon);
        btn->setText(text);
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        return btn;
    };

    QToolButton *copyBtn = makeActionButton(
        QStringLiteral("SelectionPopupCopyBtn"),
        QIcon::fromTheme(QStringLiteral("edit-copy")),
        i18n("Copy Text"));
    connect(copyBtn, &QToolButton::clicked, this, [this]() { Q_EMIT copyRequested(false); });
    copyLayout->addWidget(copyBtn);

    QToolButton *copyNoBreaksBtn = makeActionButton(
        QStringLiteral("SelectionPopupCopyNoLineBreaksBtn"),
        QIcon::fromTheme(QStringLiteral("edit-copy-without-line-breaks"), QIcon::fromTheme(QStringLiteral("edit-copy"))),
        i18n("Copy (no line breaks)"));
    connect(copyNoBreaksBtn, &QToolButton::clicked, this, [this]() { Q_EMIT copyRequested(true); });
    copyLayout->addWidget(copyNoBreaksBtn);

    mainLayout->addWidget(m_copyRow);

    updateThemeStyle();
    hide();
}

void SelectionPopupWidget::popupNear(const QRect &anchorViewportRect, const QRect &viewportBounds, bool allowNotes, bool allowCopy)
{
    if (!allowNotes && !allowCopy) {
        hide();
        return;
    }

    m_notesRow->setVisible(allowNotes);
    m_copyRow->setVisible(allowCopy);
    m_divider->setVisible(allowNotes && allowCopy);

    adjustSize();
    const QSize sz = sizeHint();
    resize(sz);

    constexpr int kMargin = 6;
    constexpr int kGap = 6;

    // Center near the end/center of the anchor rect, preferring right side like Adobe Reader
    int x = anchorViewportRect.right() - sz.width() / 2;
    int y = anchorViewportRect.bottom() + kGap;

    if (y + sz.height() > viewportBounds.bottom() - kMargin) {
        const int aboveY = anchorViewportRect.top() - sz.height() - kGap;
        if (aboveY >= viewportBounds.top() + kMargin) {
            y = aboveY;
        }
    }

    const int minX = viewportBounds.left() + kMargin;
    const int maxX = qMax(minX, viewportBounds.right() - sz.width() - kMargin);
    const int minY = viewportBounds.top() + kMargin;
    const int maxY = qMax(minY, viewportBounds.bottom() - sz.height() - kMargin);

    x = qBound(minX, x, maxX);
    y = qBound(minY, y, maxY);

    move(x, y);
    show();
    raise();
}

void SelectionPopupWidget::changeEvent(QEvent *event)
{
    QFrame::changeEvent(event);
    if (!m_updatingStyle && (event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange)) {
        updateThemeStyle();
    }
}

void SelectionPopupWidget::updateThemeStyle()
{
    if (m_updatingStyle) {
        return;
    }
    m_updatingStyle = true;
    const QPalette pal = palette();
    const QString bg = pal.color(QPalette::Window).name();
    const QString border = pal.color(QPalette::Mid).name();
    const QString text = pal.color(QPalette::WindowText).name();
    const QString hoverBg = pal.color(QPalette::Highlight).name();

    setStyleSheet(QStringLiteral(
        "SelectionPopupWidget {"
        "  background-color: %1;"
        "  border: 1px solid %2;"
        "  border-radius: 8px;"
        "}"
        "SelectionPopupWidget QToolButton {"
        "  color: %3;"
        "  border-radius: 4px;"
        "  padding: 3px 6px;"
        "  text-align: left;"
        "}"
        "SelectionPopupWidget QToolButton:hover {"
        "  background-color: rgba(%4, %5, %6, 40);"
        "}")
                      .arg(bg, border, text)
                      .arg(QColor(hoverBg).red())
                      .arg(QColor(hoverBg).green())
                      .arg(QColor(hoverBg).blue()));

    m_divider->setStyleSheet(QStringLiteral("color: %1; background-color: %1; max-height: 1px; border: none;").arg(border));
    m_updatingStyle = false;
}

#include "moc_selectionpopup.cpp"
