#include "EditorStyle.h"
#include <QFont>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>

namespace EditorStyle
{
    static QPixmap CreateIconPixmap(int size = 32)
    {
        QPixmap pm(size, size);
        pm.fill(Qt::transparent);
        return pm;
    }

    static QIcon WrapPixmap(const QPixmap& pm)
    {
        QIcon icon;
        icon.addPixmap(pm, QIcon::Normal, QIcon::Off);
        icon.addPixmap(pm, QIcon::Normal, QIcon::On);
        icon.addPixmap(pm, QIcon::Active, QIcon::Off);
        icon.addPixmap(pm, QIcon::Active, QIcon::On);
        return icon;
    }

    namespace Icons
    {
        QIcon Save(const QColor& color)
        {
            QPixmap pm = CreateIconPixmap(32);
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing);
            QPen pen(color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            p.setPen(pen);

            // Outer disk shape with chamfered top-right corner
            QPainterPath path;
            path.moveTo(6, 5);
            path.lineTo(22, 5);
            path.lineTo(27, 10);
            path.lineTo(27, 27);
            path.lineTo(5, 27);
            path.lineTo(5, 6);
            path.closeSubpath();
            p.drawPath(path);

            // Top label slot
            p.drawRect(10, 5, 10, 7);
            // Bottom label area
            p.drawRect(9, 17, 14, 10);

            return WrapPixmap(pm);
        }

        QIcon Compile(const QColor& color)
        {
            QPixmap pm = CreateIconPixmap(32);
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing);
            QPen pen(color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            p.setPen(pen);

            // Clean code/build chevron brackets: < / >
            p.drawLine(11, 10, 5, 16);
            p.drawLine(5, 16, 11, 22);

            p.drawLine(21, 10, 27, 16);
            p.drawLine(27, 16, 21, 22);

            p.drawLine(18, 7, 14, 25);

            return WrapPixmap(pm);
        }

        QIcon Play(const QColor& color)
        {
            QPixmap pm = CreateIconPixmap(32);
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(color);

            QPolygonF tri;
            tri << QPointF(9, 6) << QPointF(26, 16) << QPointF(9, 26);
            p.drawPolygon(tri);

            return WrapPixmap(pm);
        }

        QIcon Stop(const QColor& color)
        {
            QPixmap pm = CreateIconPixmap(32);
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(color);

            p.drawRoundedRect(QRectF(7, 7, 18, 18), 2.5, 2.5);
            return WrapPixmap(pm);
        }

        QIcon Move(const QColor& color)
        {
            QPixmap pm = CreateIconPixmap(32);
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing);
            QPen pen(color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            p.setPen(pen);

            // Axes
            p.drawLine(16, 4, 16, 28);
            p.drawLine(4, 16, 28, 16);

            // Arrowheads
            p.drawLine(12, 8, 16, 4);
            p.drawLine(20, 8, 16, 4);

            p.drawLine(12, 24, 16, 28);
            p.drawLine(20, 24, 16, 28);

            p.drawLine(8, 12, 4, 16);
            p.drawLine(8, 20, 4, 16);

            p.drawLine(24, 12, 28, 16);
            p.drawLine(24, 20, 28, 16);

            return WrapPixmap(pm);
        }

        QIcon Rotate(const QColor& color)
        {
            QPixmap pm = CreateIconPixmap(32);
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing);
            QPen pen(color, 2.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            p.setPen(pen);

            // Circular arc (270 degrees)
            p.drawArc(QRectF(6, 6, 20, 20), 40 * 16, 280 * 16);

            // Arrowhead at top-right of arc
            p.drawLine(20, 5, 25, 10);
            p.drawLine(25, 10, 19, 11);

            return WrapPixmap(pm);
        }

        QIcon Scale(const QColor& color)
        {
            QPixmap pm = CreateIconPixmap(32);
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing);
            QPen pen(color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            p.setPen(pen);

            // Small inner box
            p.drawRect(5, 15, 12, 12);
            // Outer bounding corner + diagonal arrow
            p.drawLine(17, 15, 26, 6);
            p.drawLine(20, 6, 26, 6);
            p.drawLine(26, 6, 26, 12);

            return WrapPixmap(pm);
        }

        QIcon Add(const QColor& color)
        {
            QPixmap pm = CreateIconPixmap(32);
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing);
            QPen pen(color, 2.4, Qt::SolidLine, Qt::RoundCap);
            p.setPen(pen);

            p.drawLine(16, 7, 16, 25);
            p.drawLine(7, 16, 25, 16);

            return WrapPixmap(pm);
        }
    }

    void ApplyTheme(QApplication& app)
    {
        app.setStyle("Fusion");

        QFont uiFont("Segoe UI", 9);
        uiFont.setStyleStrategy(QFont::PreferAntialias);
        app.setFont(uiFont);

        QPalette p;
        p.setColor(QPalette::Window, QColor(24, 27, 33));
        p.setColor(QPalette::WindowText, QColor(229, 231, 235));
        p.setColor(QPalette::Base, QColor(18, 20, 25));
        p.setColor(QPalette::AlternateBase, QColor(28, 32, 39));
        p.setColor(QPalette::ToolTipBase, QColor(30, 34, 42));
        p.setColor(QPalette::ToolTipText, QColor(243, 244, 246));
        p.setColor(QPalette::Text, QColor(229, 231, 235));
        p.setColor(QPalette::Button, QColor(38, 43, 52));
        p.setColor(QPalette::ButtonText, QColor(229, 231, 235));
        p.setColor(QPalette::BrightText, QColor(248, 113, 113));
        p.setColor(QPalette::Link, QColor(59, 130, 246));
        p.setColor(QPalette::Highlight, QColor(37, 99, 235));
        p.setColor(QPalette::HighlightedText, QColor(255, 255, 255));
        p.setColor(QPalette::Disabled, QPalette::Text, QColor(107, 114, 128));
        p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(107, 114, 128));
        app.setPalette(p);

        const QString qss = R"(
            * {
                outline: none;
            }

            QMainWindow {
                background-color: #14161B;
            }

            QMainWindow::separator {
                background-color: #101216;
                width: 3px;
                height: 3px;
            }
            QMainWindow::separator:hover {
                background-color: #3B82F6;
            }

            /* === Menu Bar & Menus === */
            QMenuBar {
                background-color: #181B21;
                color: #D1D5DB;
                border-bottom: 1px solid #262B36;
                padding: 2px 4px;
                font-size: 12px;
            }
            QMenuBar::item {
                background: transparent;
                padding: 5px 10px;
                border-radius: 4px;
            }
            QMenuBar::item:selected {
                background-color: #262B36;
                color: #F9FAFB;
            }
            QMenuBar::item:pressed {
                background-color: #2563EB;
                color: #FFFFFF;
            }

            QMenu {
                background-color: #1D2129;
                color: #E5E7EB;
                border: 1px solid #2E3440;
                border-radius: 4px;
                padding: 4px;
            }
            QMenu::item {
                padding: 6px 24px 6px 14px;
                border-radius: 3px;
            }
            QMenu::item:selected {
                background-color: #2563EB;
                color: #FFFFFF;
            }
            QMenu::item:disabled {
                color: #6B7280;
            }
            QMenu::separator {
                height: 1px;
                background-color: #2D333F;
                margin: 4px 6px;
            }

            /* === Toolbar === */
            QToolBar {
                background-color: #1B1F26;
                border: none;
                border-bottom: 1px solid #282D38;
                padding: 4px 8px;
                spacing: 4px;
            }
            QToolBar::separator {
                background-color: #2D333F;
                width: 1px;
                margin: 4px 6px;
            }
            QToolButton {
                background-color: transparent;
                color: #D1D5DB;
                border: 1px solid transparent;
                border-radius: 4px;
                padding: 4px 10px;
                font-size: 12px;
                font-weight: 500;
            }
            QToolButton:hover {
                background-color: #282D38;
                border-color: #363D4B;
                color: #F9FAFB;
            }
            QToolButton:pressed {
                background-color: #20242D;
            }
            QToolButton:checked {
                background-color: #1E3A5F;
                border-color: #3B82F6;
                color: #FFFFFF;
            }
            QToolButton:disabled {
                color: #525866;
            }
            QToolButton[role="play"]:checked {
                background-color: #064E3B;
                border-color: #10B981;
                color: #ECFDF5;
            }

            /* === Dock Widgets === */
            QDockWidget {
                color: #E5E7EB;
                font-weight: 600;
                font-size: 11px;
            }
            QDockWidget::title {
                background-color: #181B21;
                border-bottom: 1px solid #262B36;
                padding: 6px 10px;
                text-align: left;
                color: #D1D5DB;
                font-weight: 600;
                letter-spacing: 0.3px;
            }
            QDockWidget::close-button, QDockWidget::float-button {
                border: none;
                background: transparent;
                padding: 2px;
                border-radius: 3px;
            }
            QDockWidget::close-button:hover, QDockWidget::float-button:hover {
                background-color: #2D333F;
            }

            /* === Viewport Header & Tabs === */
            #ViewportHeader {
                background-color: #181B21;
                border-bottom: 1px solid #262B36;
            }
            QTabBar {
                background-color: transparent;
            }
            QTabBar::tab {
                background-color: transparent;
                color: #9CA3AF;
                border: none;
                border-bottom: 2px solid transparent;
                padding: 6px 16px;
                font-size: 12px;
                font-weight: 600;
            }
            QTabBar::tab:hover {
                color: #E5E7EB;
                background-color: #20242D;
            }
            QTabBar::tab:selected {
                color: #F9FAFB;
                border-bottom: 2px solid #3B82F6;
                background-color: #1E222A;
            }

            /* === Status Bar === */
            QStatusBar {
                background-color: #16191F;
                color: #9CA3AF;
                border-top: 1px solid #262B36;
                font-size: 11px;
                padding: 2px 8px;
            }
            QStatusBar::item {
                border: none;
            }

            /* === Group Boxes (Component Cards) === */
            QGroupBox {
                background-color: #1F232B;
                border: 1px solid #2B313D;
                border-radius: 5px;
                margin-top: 12px;
                padding: 12px 10px 10px 10px;
                font-weight: 600;
                font-size: 12px;
                color: #E5E7EB;
            }
            QGroupBox::title {
                subcontrol-origin: margin;
                subcontrol-position: top left;
                left: 10px;
                padding: 0 6px;
                background-color: #1F232B;
                color: #93C5FD;
                font-weight: 600;
            }

            /* === Inputs === */
            QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox {
                background-color: #13161B;
                color: #E5E7EB;
                border: 1px solid #2B313D;
                border-radius: 4px;
                padding: 4px 7px;
                min-height: 20px;
                selection-background-color: #2563EB;
            }
            QLineEdit:hover, QSpinBox:hover, QDoubleSpinBox:hover, QComboBox:hover {
                border-color: #3E4656;
            }
            QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus {
                border-color: #3B82F6;
                background-color: #111419;
            }
            QComboBox::drop-down {
                border: none;
                width: 20px;
            }
            QComboBox QAbstractItemView {
                background-color: #1D2129;
                color: #E5E7EB;
                border: 1px solid #2E3440;
                selection-background-color: #2563EB;
                padding: 2px;
            }

            /* === Buttons === */
            QPushButton {
                background-color: #272C37;
                color: #E5E7EB;
                border: 1px solid #353C4A;
                border-radius: 4px;
                padding: 5px 12px;
                font-weight: 500;
                min-height: 20px;
            }
            QPushButton:hover {
                background-color: #313846;
                border-color: #465063;
            }
            QPushButton:pressed {
                background-color: #1E232C;
            }
            QPushButton:checked {
                background-color: #1E3A5F;
                border-color: #3B82F6;
                color: #FFFFFF;
            }
            QPushButton:disabled {
                background-color: #1C2027;
                border-color: #252932;
                color: #5B6270;
            }
            QPushButton[variant="primary"] {
                background-color: #2563EB;
                border-color: #3B82F6;
                color: #FFFFFF;
                font-weight: 600;
            }
            QPushButton[variant="primary"]:hover {
                background-color: #1D4ED8;
            }
            QPushButton[variant="danger"] {
                background-color: #7F1D1D;
                border-color: #991B1B;
                color: #FEE2E2;
                font-weight: 600;
            }
            QPushButton[variant="danger"]:hover {
                background-color: #991B1B;
                border-color: #DC2626;
            }

            /* === Checkboxes === */
            QCheckBox {
                color: #D1D5DB;
                spacing: 6px;
            }
            QCheckBox::indicator {
                width: 15px;
                height: 15px;
                border-radius: 3px;
                border: 1px solid #3E4656;
                background-color: #13161B;
            }
            QCheckBox::indicator:hover {
                border-color: #3B82F6;
            }
            QCheckBox::indicator:checked {
                background-color: #2563EB;
                border-color: #3B82F6;
            }

            /* === Sliders === */
            QSlider::groove:horizontal {
                height: 4px;
                background-color: #2B313D;
                border-radius: 2px;
            }
            QSlider::sub-page:horizontal {
                background-color: #3B82F6;
                border-radius: 2px;
            }
            QSlider::handle:horizontal {
                background-color: #E5E7EB;
                border: 1px solid #3B82F6;
                width: 12px;
                height: 12px;
                margin: -4px 0;
                border-radius: 6px;
            }
            QSlider::handle:horizontal:hover {
                background-color: #FFFFFF;
            }

            /* === Tree Views & Lists === */
            QTreeWidget, QTreeView {
                background-color: #181B21;
                color: #D1D5DB;
                border: none;
                outline: none;
                font-size: 12px;
            }
            QTreeWidget::item, QTreeView::item {
                padding: 4px 6px;
                border-radius: 3px;
                margin: 1px 4px;
            }
            QTreeWidget::item:hover, QTreeView::item:hover {
                background-color: #232833;
            }
            QTreeWidget::item:selected, QTreeView::item:selected {
                background-color: #1E3A5F;
                color: #FFFFFF;
            }
            QHeaderView::section {
                background-color: #181B21;
                color: #9CA3AF;
                border: none;
                border-bottom: 1px solid #262B36;
                padding: 4px 8px;
                font-weight: 600;
                font-size: 11px;
            }

            /* === Scroll Areas & Scroll Bars === */
            QScrollArea {
                background-color: #181B21;
                border: none;
            }
            QScrollBar:vertical {
                background: #14161B;
                width: 9px;
                margin: 0;
            }
            QScrollBar::handle:vertical {
                background: #2E3440;
                min-height: 24px;
                border-radius: 4px;
                margin: 2px;
            }
            QScrollBar::handle:vertical:hover {
                background: #434C5E;
            }
            QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
            QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
                height: 0;
                background: none;
            }
            QScrollBar:horizontal {
                background: #14161B;
                height: 9px;
                margin: 0;
            }
            QScrollBar::handle:horizontal {
                background: #2E3440;
                min-width: 24px;
                border-radius: 4px;
                margin: 2px;
            }
            QScrollBar::handle:horizontal:hover {
                background: #434C5E;
            }
            QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal,
            QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {
                width: 0;
                background: none;
            }

            QLabel {
                color: #D1D5DB;
            }
        )";

        app.setStyleSheet(qss);
    }
}
