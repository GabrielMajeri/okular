/*
    SPDX-FileCopyrightText: 2026 Okular Contributors

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "commentcolorpalettewidget.h"

#include "highlighttoolbar.h"

#include <KColorButton>
#include <KLocalizedString>

#include <QColorDialog>
#include <QHBoxLayout>
#include <QIcon>
#include <QMenu>
#include <QToolButton>

namespace
{
constexpr int kMaxPaletteColors = 10;
}

CommentColorPaletteWidget::CommentColorPaletteWidget(QWidget *parent)
    : QWidget(parent)
    , m_colors(HighlightToolbarWidget::defaultPalette())
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    m_swatchesLayout = new QHBoxLayout();
    m_swatchesLayout->setContentsMargins(0, 0, 0, 0);
    m_swatchesLayout->setSpacing(4);
    layout->addLayout(m_swatchesLayout);

    m_addBtn = new QToolButton(this);
    m_addBtn->setObjectName(QStringLiteral("AddPaletteColorBtn"));
    m_addBtn->setIcon(QIcon::fromTheme(QStringLiteral("list-add")));
    m_addBtn->setToolTip(i18n("Add color"));
    m_addBtn->setAutoRaise(true);
    connect(m_addBtn, &QToolButton::clicked, this, [this]() {
        if (m_colors.size() >= kMaxPaletteColors) {
            return;
        }
        const QColor chosen = QColorDialog::getColor(HighlightToolbarWidget::defaultColor(), this, i18n("Add Palette Color"));
        if (!chosen.isValid()) {
            return;
        }
        m_colors.append(chosen);
        rebuildSwatches();
        Q_EMIT changed();
    });
    layout->addWidget(m_addBtn);

    m_removeBtn = new QToolButton(this);
    m_removeBtn->setObjectName(QStringLiteral("RemovePaletteColorBtn"));
    m_removeBtn->setIcon(QIcon::fromTheme(QStringLiteral("list-remove")));
    m_removeBtn->setToolTip(i18n("Remove last color"));
    m_removeBtn->setAutoRaise(true);
    connect(m_removeBtn, &QToolButton::clicked, this, [this]() {
        if (m_colors.size() <= 1) {
            return;
        }
        m_colors.removeLast();
        rebuildSwatches();
        Q_EMIT changed();
    });
    layout->addWidget(m_removeBtn);

    m_resetBtn = new QToolButton(this);
    m_resetBtn->setObjectName(QStringLiteral("ResetPaletteColorsBtn"));
    m_resetBtn->setIcon(QIcon::fromTheme(QStringLiteral("edit-undo")));
    m_resetBtn->setToolTip(i18n("Reset to Adobe Reader default palette"));
    m_resetBtn->setAutoRaise(true);
    connect(m_resetBtn, &QToolButton::clicked, this, [this]() {
        const QList<QColor> defaults = HighlightToolbarWidget::defaultPalette();
        if (m_colors == defaults) {
            return;
        }
        m_colors = defaults;
        rebuildSwatches();
        Q_EMIT changed();
    });
    layout->addWidget(m_resetBtn);

    layout->addStretch(1);

    rebuildSwatches();
}

QStringList CommentColorPaletteWidget::colors() const
{
    QStringList result;
    result.reserve(m_colors.size());
    for (const QColor &c : m_colors) {
        result.append(c.name());
    }
    return result;
}

void CommentColorPaletteWidget::setColors(const QStringList &colorStrings)
{
    QList<QColor> parsed;
    parsed.reserve(colorStrings.size());
    for (const QString &str : colorStrings) {
        const QColor c = QColor::fromString(str.trimmed());
        if (c.isValid()) {
            parsed.append(c);
        }
        if (parsed.size() >= kMaxPaletteColors) {
            break;
        }
    }
    if (parsed.isEmpty()) {
        parsed = HighlightToolbarWidget::defaultPalette();
    }
    if (parsed == m_colors) {
        return;
    }

    m_colors = parsed;
    rebuildSwatches();
    Q_EMIT changed();
}

void CommentColorPaletteWidget::rebuildSwatches()
{
    while (QLayoutItem *item = m_swatchesLayout->takeAt(0)) {
        delete item->widget();
        delete item;
    }

    for (int i = 0; i < m_colors.size(); ++i) {
        const QColor &c = m_colors.at(i);
        auto *btn = new KColorButton(c, this);
        btn->setObjectName(QStringLiteral("PaletteColorButton_%1").arg(i));
        btn->setAlphaChannelEnabled(false);
        btn->setFixedSize(30, 26);
        btn->setToolTip(i == 0 ? i18n("%1 (Default comment & highlight color)", c.name()) : i18n("%1 (Right-click to reorder or remove)", c.name()));
        btn->setContextMenuPolicy(Qt::CustomContextMenu);

        connect(btn, &KColorButton::changed, this, [this, i, btn](const QColor &newColor) {
            if (!newColor.isValid() || i >= m_colors.size()) {
                return;
            }
            if (m_colors.at(i) == newColor) {
                return;
            }
            m_colors[i] = newColor;
            btn->setToolTip(i == 0 ? i18n("%1 (Default comment & highlight color)", newColor.name()) : i18n("%1 (Right-click to reorder or remove)", newColor.name()));
            Q_EMIT changed();
        });

        connect(btn, &QWidget::customContextMenuRequested, this, [this, i, btn](const QPoint &pos) {
            QMenu menu(btn);
            QAction *makeDefaultAct = menu.addAction(i18n("Set as Default (Move First)"));
            makeDefaultAct->setEnabled(i > 0 && i < m_colors.size());
            connect(makeDefaultAct, &QAction::triggered, this, [this, i]() {
                if (i > 0 && i < m_colors.size()) {
                    m_colors.move(i, 0);
                    rebuildSwatches();
                    Q_EMIT changed();
                }
            });

            QAction *removeAct = menu.addAction(QIcon::fromTheme(QStringLiteral("list-remove")), i18n("Remove Color"));
            removeAct->setEnabled(m_colors.size() > 1 && i < m_colors.size());
            connect(removeAct, &QAction::triggered, this, [this, i]() {
                if (m_colors.size() > 1 && i < m_colors.size()) {
                    m_colors.removeAt(i);
                    rebuildSwatches();
                    Q_EMIT changed();
                }
            });

            menu.exec(btn->mapToGlobal(pos));
        });

        m_swatchesLayout->addWidget(btn);
    }

    updateButtonStates();
}

void CommentColorPaletteWidget::updateButtonStates()
{
    m_addBtn->setEnabled(m_colors.size() < kMaxPaletteColors);
    m_removeBtn->setEnabled(m_colors.size() > 1);
    m_resetBtn->setEnabled(m_colors != HighlightToolbarWidget::defaultPalette());
}

#include "moc_commentcolorpalettewidget.cpp"
