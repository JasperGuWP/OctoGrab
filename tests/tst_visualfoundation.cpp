#include <QQuickStyle>
#include <QtQuickTest>

#include "../src/app/fontsetup.h"

// 样张页与断言页都从这里进。源码目录由 CMake 经 QUICK_TEST_SOURCE_DIR 传进来，跑测试时不依赖当前工作目录。
class VisualFoundationSetup : public QObject
{
    Q_OBJECT

public slots:
    // 与 src/app/main.cpp 同一基线，两件事都必须在 QML 引擎之前：
    // 不显式钉 Basic，样张里 ScrollView 这类没覆写的控件会走平台默认 style，看起来像"我们的控件坏了"；
    // 不给应用默认字体带上多族列表，继承字体的控件中文就掉 SimSun，样张与断言都验不到真应用的样子。
    void applicationAvailable()
    {
        QQuickStyle::setStyle(QStringLiteral("Basic"));
        octograb::applyUiFont();
    }
};

QUICK_TEST_MAIN_WITH_SETUP(tst_visualfoundation, VisualFoundationSetup)

#include "tst_visualfoundation.moc"
