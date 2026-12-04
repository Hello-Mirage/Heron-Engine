#pragma once

#include <QApplication>
#include <QIcon>
#include <QColor>

namespace EditorStyle
{
    void ApplyTheme(QApplication& app);

    namespace Icons
    {
        QIcon Save(const QColor& color = QColor(215, 220, 230));
        QIcon Compile(const QColor& color = QColor(215, 220, 230));
        QIcon Play(const QColor& color = QColor(52, 211, 153));
        QIcon Stop(const QColor& color = QColor(248, 113, 113));
        QIcon Move(const QColor& color = QColor(215, 220, 230));
        QIcon Rotate(const QColor& color = QColor(215, 220, 230));
        QIcon Scale(const QColor& color = QColor(215, 220, 230));
        QIcon Add(const QColor& color = QColor(215, 220, 230));
    }
}
