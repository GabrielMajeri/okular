/*
    SPDX-FileCopyrightText: 2026 Okular Contributors

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "highlighttoolbar.h"

#include "core/annotations.h"
#include "settings.h"

#include <KLocalizedString>
#include <QEvent>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QIcon>
#include <QPalette>
#include <QToolButton>

QList<QColor> HighlightToolbarWidget::defaultPalette()
{
    return {
        QColor(0xff, 0xe5, 0x90), // Adobe Reader Yellow
        QColor(0xa6, 0xf4, 0x9e), // Mint Green
        QColor(0x9b, 0xf7, 0xfe), // Light Blue / Cyan
        QColor(0xff, 0xb0, 0xc8), // Soft Pink
        QColor(0xff, 0xc7, 0x8e), // Soft Orange
    };
}

QList<QColor> HighlightToolbarWidget::presetColors()
{
    const QStringList configured = Okular::Settings::commentColorPalette();
    QList<QColor> colors;
    colors.reserve(configured.size());
    for (const QString &str : configured) {
        const QColor c = QColor::fromString(str.trimmed());
        if (c.isValid()) {
            colors.append(c);
        }
    }
    if (colors.isEmpty()) {
        return defaultPalette();
    }
    return colors;
}

QColor HighlightToolbarWidget::defaultColor()
{
    return presetColors().first();
}

HighlightToolbarWidget::HighlightToolbarWidget(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("HighlightToolbarWidget"));
    setFocusPolicy(Qt::NoFocus);
    setAutoFillBackground(true);

    auto *shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(14);
    shadow->setOffset(0, 2);
    shadow->setColor(QColor(0, 0, 0, 70));
    setGraphicsEffect(shadow);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(4);

    m_commentBtn = new QToolButton(this);
    m_commentBtn->setObjectName(QStringLiteral("HighlightToolbarCommentBtn"));
    m_commentBtn->setAutoRaise(true);
    m_commentBtn->setFocusPolicy(Qt::NoFocus);
    m_commentBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_commentBtn->setIconSize(QSize(16, 16));
    m_commentBtn->setIcon(QIcon::fromTheme(QStringLiteral("edit-comment"), QIcon::fromTheme(QStringLiteral("document-edit"))));
    connect(m_commentBtn, &QToolButton::clicked, this, [this]() {
        if (m_annotation) {
            Q_EMIT commentRequested(m_annotation, m_pageNumber);
        }
    });
    layout->addWidget(m_commentBtn);

    auto addSeparator = [this, layout]() {
        auto *sep = new QFrame(this);
        sep->setFrameShape(QFrame::VLine);
        sep->setFrameShadow(QFrame::Plain);
        sep->setFixedWidth(1);
        layout->addWidget(sep);
    };

    addSeparator();

    m_swatchesLayout = new QHBoxLayout();
    m_swatchesLayout->setContentsMargins(0, 0, 0, 0);
    m_swatchesLayout->setSpacing(4);
    layout->addLayout(m_swatchesLayout);

    reloadPalette();

    addSeparator();

    m_deleteBtn = new QToolButton(this);
    m_deleteBtn->setObjectName(QStringLiteral("HighlightToolbarDeleteBtn"));
    m_deleteBtn->setAutoRaise(true);
    m_deleteBtn->setFocusPolicy(Qt::NoFocus);
    m_deleteBtn->setIconSize(QSize(16, 16));
    m_deleteBtn->setFixedSize(26, 26);
    m_deleteBtn->setIcon(QIcon::fromTheme(QStringLiteral("edit-delete"), QIcon::fromTheme(QStringLiteral("list-remove"))));
    m_deleteBtn->setToolTip(i18n("Delete Annotation"));
    connect(m_deleteBtn, &QToolButton::clicked, this, [this]() {
        if (m_annotation) {
            Q_EMIT deleteRequested(m_annotation, m_pageNumber);
        }
    });
    layout->addWidget(m_deleteBtn);

    updateThemeStyle();
    hide();
}

void HighlightToolbarWidget::reloadPalette()
{
    if (!m_swatchesLayout) {
        return;
    }

    for (QToolButton *swatch : std::as_const(m_swatchBtns)) {
        m_swatchesLayout->removeWidget(swatch);
        delete swatch;
    }
    m_swatchBtns.clear();

    const QList<QColor> colors = presetColors();
    for (int i = 0; i < colors.size(); ++i) {
        const QColor &c = colors.at(i);
        auto *swatch = new QToolButton(this);
        swatch->setObjectName(QStringLiteral("HighlightColorSwatch_%1").arg(i));
        swatch->setFocusPolicy(Qt::NoFocus);
        swatch->setFixedSize(20, 20);
        swatch->setProperty("swatchColor", c);
        swatch->setToolTip(c.name());
        swatch->setEnabled(m_canModify);
        connect(swatch, &QToolButton::clicked, this, [this, c]() {
            if (m_annotation) {
                Q_EMIT colorSelected(m_annotation, m_pageNumber, c);
            }
        });
        m_swatchBtns.append(swatch);
        m_swatchesLayout->addWidget(swatch);
    }

    updateSwatchSelection(m_annotation ? m_annotation->style().color() : QColor());
    adjustSize();
    resize(sizeHint());
}

void HighlightToolbarWidget::showForAnnotation(Okular::Annotation *annot, int pageNumber, const QRect &annotViewportRect, const QRect &viewportBounds, bool canModify, bool canRemove)
{
    m_annotation = annot;
    m_pageNumber = pageNumber;
    m_canModify = canModify;
    if (!annot) {
        hide();
        return;
    }

    const bool hasComment = !annot->contents().trimmed().isEmpty();
    m_commentBtn->setText(hasComment ? i18n("Edit Comment") : i18n("Add Comment"));
    m_commentBtn->setToolTip(m_commentBtn->text());

    for (QToolButton *swatch : std::as_const(m_swatchBtns)) {
        swatch->setEnabled(canModify);
    }
    updateSwatchSelection(annot->style().color());

    m_deleteBtn->setEnabled(canRemove);

    adjustSize();
    resize(sizeHint());
    reposition(annotViewportRect, viewportBounds);
}

void HighlightToolbarWidget::reposition(const QRect &annotViewportRect, const QRect &viewportBounds)
{
    if (!m_annotation || !annotViewportRect.intersects(viewportBounds)) {
        hide();
        return;
    }

    const QSize sz = size();
    constexpr int kMargin = 6;
    constexpr int kGap = 6;

    int x = annotViewportRect.center().x() - sz.width() / 2;
    int y = annotViewportRect.top() - sz.height() - kGap;
    if (y < viewportBounds.top() + kMargin) {
        y = annotViewportRect.bottom() + kGap;
    }

    const int minX = viewportBounds.left() + kMargin;
    const int maxX = qMax(minX, viewportBounds.right() - sz.width() - kMargin);
    const int minY = viewportBounds.top() + kMargin;
    const int maxY = qMax(minY, viewportBounds.bottom() - sz.height() - kMargin);

    move(qBound(minX, x, maxX), qBound(minY, y, maxY));
    show();
    raise();
}

void HighlightToolbarWidget::clear()
{
    m_annotation = nullptr;
    m_pageNumber = -1;
    hide();
}

Okular::Annotation *HighlightToolbarWidget::annotation() const
{
    return m_annotation;
}

int HighlightToolbarWidget::pageNumber() const
{
    return m_pageNumber;
}

void HighlightToolbarWidget::changeEvent(QEvent *event)
{
    QFrame::changeEvent(event);
    if (!m_updatingStyle && (event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange)) {
        updateThemeStyle();
        if (m_annotation) {
            updateSwatchSelection(m_annotation->style().color());
        }
    }
}

void HighlightToolbarWidget::updateThemeStyle()
{
    if (m_updatingStyle) {
        return;
    }
    m_updatingStyle = true;
    const QPalette pal = palette();
    const QString bg = pal.color(QPalette::Window).name();
    const QString border = pal.color(QPalette::Mid).name();
    const QString text = pal.color(QPalette::WindowText).name();
    const QColor highlight = pal.color(QPalette::Highlight);

    setStyleSheet(QStringLiteral(
        "HighlightToolbarWidget {"
        "  background-color: %1;"
        "  border: 1px solid %2;"
        "  border-radius: 8px;"
        "}"
        "HighlightToolbarWidget QToolButton {"
        "  color: %3;"
        "  border-radius: 4px;"
        "  padding: 2px 5px;"
        "}"
        "HighlightToolbarWidget QToolButton:hover {"
        "  background-color: rgba(%4, %5, %6, 40);"
        "}")
                      .arg(bg, border, text)
                      .arg(highlight.red())
                      .arg(highlight.green())
                      .arg(highlight.blue()));
    m_updatingStyle = false;
}

void HighlightToolbarWidget::updateSwatchSelection(const QColor &currentColor)
{
    const QColor activeRing = palette().color(QPalette::Highlight);
    const QColor subtleBorder = palette().color(QPalette::Mid);

    for (QToolButton *swatch : std::as_const(m_swatchBtns)) {
        const QColor c = swatch->property("swatchColor").value<QColor>();
        const bool isCurrent = currentColor.isValid() && currentColor.rgb() == c.rgb();
        const QString ringColor = isCurrent ? activeRing.name() : subtleBorder.name();
        const int borderWidth = isCurrent ? 2 : 1;

        swatch->setStyleSheet(QStringLiteral(
            "QToolButton {"
            "  background-color: %1;"
            "  border: %2px solid %3;"
            "  border-radius: 10px;"
            "  padding: 0px;"
            "}"
            "QToolButton:hover {"
            "  border: 2px solid %4;"
            "}")
                                  .arg(c.name())
                                  .arg(borderWidth)
                                  .arg(ringColor, activeRing.name()));
    }
}

#include "moc_highlighttoolbar.cpp"
