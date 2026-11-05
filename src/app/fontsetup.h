#pragma once

namespace octograb {

// 中英混排的多族列表只能在 C++ 侧给：QML 的 font 值类型只有单值 family，逗号列表不生效。
// Qt 对 Han 的系统回退是 SimSun（实测，见 docs/design/ui.md「字体」），不显式给第二族，
// 界面上的中文就掉宋体。所以应用默认字体带 [UI 族, 中文族]，QML 一律不写 font.family、靠继承拿。
// 必须在 QGuiApplication 构造之后、任何窗口创建之前调用。
void applyUiFont();

}
