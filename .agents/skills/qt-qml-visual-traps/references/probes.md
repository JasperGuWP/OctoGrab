# 复现这些结论的探针

全部在 Git Bash 里跑。`devenv.bat` 负责 MSVC + Qt + CMake 的 PATH；单独跑 Qt 工具时只要把
`C:\Qt\6.8.3\msvc2022_64\bin` 加进 PATH 就够。

`qml.exe` 是最快的探针通道：不用改 CMake、不用重新构建，写完 `.qml` 直接跑。
探针文件放 `build/probe/`（已 gitignore）。**根节点用 `QtObject` 就不会开窗口**；
用 `Item` / `Window` 会被 qml.exe 包一个窗口出来。跑完记得 `Qt.quit()`，否则进程挂着不退。

```bash
cd D:/Work/Dev/OctoGrab
PATH="/c/Qt/6.8.3/msvc2022_64/bin:$PATH" QT_FORCE_STDERR_LOGGING=1 \
    qml.exe -platform offscreen build/probe/probe.qml
```

## 颜色：8 位十六进制的顺序、Qt.transparent

```qml
import QtQuick

QtObject {
    readonly property color a: Qt.transparent
    readonly property color b: "#00000000"
    readonly property color c: Qt.rgba(0, 0, 0, 0)
    readonly property color d: "#ffffff00"
    Component.onCompleted: {
        console.log("Qt.transparent .a =", a.a)          // 1  ← 不透明黑
        console.log('"#00000000"   .a =', b.a)            // 0
        console.log("Qt.rgba(0,0,0,0) .a =", c.a)         // 0
        console.log('"#ffffff00"   .a =', d.a, d.r)       // 1 1  ← 按 #AARRGGBB 解析成不透明黄
        console.log(String(a))                            // "#000000" ← alpha 被丢掉
        console.log(Qt.colorEqual(a, b))                  // false
        Qt.quit()
    }
}
```

## 字体族能不能解析

`fontInfo.family` 给的是**匹配结果**，跟请求值一比就知道系统里有没有这个族。

```qml
import QtQuick

QtObject {
    readonly property Text t1: Text { text: "Aa"; font.family: "Segoe UI Variable Text" }
    readonly property Text t2: Text { text: "Aa"; font.family: "Segoe UI Variable" }
    readonly property Text t3: Text { text: "Aa"; font.family: "NoSuchFamilyXyz, Segoe UI" }
    Component.onCompleted: {
        console.log(t1.fontInfo.family, "|", t1.fontInfo.styleName)  // Tahoma | Regular  ← 实例名匹配不到
        console.log(t2.fontInfo.family, "|", t2.fontInfo.styleName)  // Segoe UI Variable | Regular
        console.log(t3.fontInfo.family)                              // Tahoma ← 逗号列表不生效
        Qt.quit()
    }
}
```

字重档位：同一个族开几个 `Text`，各设 `font.weight: 400/500/600/700`，读
`fontInfo.weight` / `fontInfo.bold` / `fontInfo.styleName`。YaHei UI 请求 600 会返回
`styleName: "Bold"`（实体 700），请求 500 返回 `styleName: "Regular"` + `bold: true`（合成）。

## offscreen 与真平台的差别

同一份探针分别跑 `-platform offscreen` 和 `-platform windows`（根是 `QtObject`，两边都不开窗）：

```qml
console.log(Qt.styleHints.colorScheme)      // offscreen 恒为 0；windows 上 1=Light 2=Dark
Qt.styleHints.colorScheme = Qt.ColorScheme.Dark
console.log(Qt.styleHints.colorScheme)      // offscreen 还是 0（写入被忽略）；windows 变 2
```

offscreen 还会打印 `QFontDatabase: Cannot find font directory ...`，此时任何族的
`fontInfo.family` 都是空字符串——这也正是 Theme 启动体检要先确认"连 Tahoma 都解析得到"
才敢判缺字体的原因，否则无头环境会被误判成缺字体而 `Qt.quit()`。

## 系统里有哪些字体族与字面（不经 Qt）

```powershell
pwsh -NoProfile -Command "Add-Type -AssemblyName PresentationCore; \
  [System.Windows.Media.Fonts]::SystemFontFamilies | % { \$_.Source } | ? { \$_ -match 'Segoe|YaHei|Cascadia' } | sort"
```

单个族的字面（含字重）：`FamilyTypefaces` 给出 `Style/Weight/Stretch`。
字形覆盖：`FamilyTypefaces[0].TryGetGlyphTypeface()` 拿 `GlyphTypeface`，
再查 `CharacterToGlyphMap.ContainsKey(0xE70D)`。仓库里的成品脚本见 `build/probe/glyphs.ps1`
（构建目录，不入库；要长期留就挪进 `tests/`）。

## QML 模块 import 失败怎么查

```bash
cd build/msvc-ninja
PATH="/c/Qt/6.8.3/msvc2022_64/bin:$PATH" QML_IMPORT_TRACE=1 QT_FORCE_STDERR_LOGGING=1 ./octograb.exe
```

看 `resolvePlugin` 那几行。纯 QML 模块忘写 `NO_PLUGIN` 时会出现
`Could not resolve dynamic plugin with base name "<target>plugin" in ":/qt/qml/<URI>"`，
紧接着报的却是**上层模块**加载失败。

## 构建产物里的模块副本给外部工具用

`build/<preset>/qt/qml/OctoGrab/UI/` 下有 qmldir 和全部 `.qml` 源文件。qmldir 里的
`prefer :/qt/qml/OctoGrab/UI/` 会把引擎指向资源副本，外部进程里没有那份资源就会失败：

```bash
cp -r build/msvc-ninja/qt/qml/OctoGrab/UI /tmp/imports/OctoGrab/UI
sed -i '/^prefer /d' /tmp/imports/OctoGrab/UI/qmldir
QML_IMPORT_PATH=/tmp/imports qml.exe some-page.qml
```

让测试可执行文件 `target_link_libraries(... octograb_ui)` 更省事：资源被链进来，
`prefer` 指的那份就在，不用改 qmldir。

## 跑测试时看清有没有真跑

```bash
cmd //c "scripts\\devenv.bat ctest --test-dir build/msvc-ninja -V" | grep -E "Totals|FAIL|SKIP"
```

只看 ctest 的 `Passed` 会漏掉"一个测试都没跑但退出码 0"的假绿。

跑完 GUI 进程没退会让下次链接失败（`LNK1168: 无法打开 octograb.exe 进行写入`）：

```bash
taskkill //F //IM octograb.exe
```
