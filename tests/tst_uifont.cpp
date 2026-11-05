#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QGlyphRun>
#include <QRawFont>
#include <QStringList>
#include <QTest>
#include <QTextLayout>

#include "../src/app/fontsetup.h"

// 中文到底画在哪个族上，QML 问不出来（fontInfo.family 只报主族），只有把文本排一遍、
// 看每个 glyph run 的 rawFont 才说实话。这里锁的是 fontsetup 给的多族列表真的生效：
// 拉丁留在 UI 族，Han 落到 Microsoft YaHei UI，而不是 Qt 对 Han 的默认回退 SimSun。
class TestUiFont : public QObject
{
    Q_OBJECT

private:
    static QStringList familiesFor(const QString &text)
    {
        QFont font = QGuiApplication::font();
        font.setPixelSize(14);

        QTextLayout layout(text, font);
        layout.beginLayout();
        QTextLine line = layout.createLine();
        if (line.isValid())
            line.setLineWidth(100000);
        layout.endLayout();

        QStringList families;
        const auto runs = layout.glyphRuns();
        for (const QGlyphRun &run : runs)
            families << run.rawFont().familyName();
        return families;
    }

private slots:
    void initTestCase()
    {
        octograb::applyUiFont();
        if (QFontDatabase::families().isEmpty())
            QFAIL("没有字体库（-platform offscreen 之类）：本测试要真平台，否则回退验不到");
    }

    void test_latin_stays_in_ui_family()
    {
        QCOMPARE(familiesFor(QStringLiteral("Video ready 12.3 MB")),
                 QStringList{QStringLiteral("Segoe UI Variable")});
    }

    void test_han_lands_in_yahei_not_simsun()
    {
        QCOMPARE(familiesFor(QStringLiteral("下载中 已完成")),
                 QStringList{QStringLiteral("Microsoft YaHei UI")});
    }

    void test_mixed_keeps_both_families()
    {
        const QStringList families = familiesFor(QStringLiteral("Video 下载 12.3 MB"));
        QVERIFY(families.contains(QStringLiteral("Segoe UI Variable")));
        QVERIFY(families.contains(QStringLiteral("Microsoft YaHei UI")));
        QVERIFY(!families.contains(QStringLiteral("SimSun")));
    }
};

QTEST_MAIN(TestUiFont)

#include "tst_uifont.moc"
