#include "fontsetup.h"

#include <QFont>
#include <QGuiApplication>
#include <QStringList>

void octograb::applyUiFont()
{
    QFont font = QGuiApplication::font();
    // 族名与 Theme.fontFamilyUi、ui.md「字体」表同源：这里必须在引擎加载前生效，读不到 QML，只能各写一份。
    font.setFamilies(QStringList{QStringLiteral("Segoe UI Variable"), QStringLiteral("Microsoft YaHei UI")});
    font.setStyleStrategy(QFont::ContextFontMerging);
    QGuiApplication::setFont(font);
}
