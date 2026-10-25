#include <QQuickStyle>
#include <QtQuickTest/quicktest.h>

// 样张页与断言页都从这里进。sourceDir 由 CMake 传源码目录，跑测试时不依赖当前工作目录。
int main(int argc, char **argv)
{
    // 与 src/app/main.cpp 同一基线：不显式钉 Basic，样张里 ScrollView 这类没覆写的控件会走
    // 平台默认 style，看起来像"我们的控件坏了"。
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    return quick_test_main(argc, argv, "tst_visualfoundation", OCTOGRAB_QML_SOURCE_DIR);
}
