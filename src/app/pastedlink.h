#pragma once

#include <QString>

namespace octograb {

// 从剪贴板文本里提取第一条 http(s) 链接（v0.2 票 01）。分享口令把链接夹在中文推广文案里，
// 整段递给 QUrl::fromUserInput 会判无效；这里只认 ASCII URL 字符，中文与全角标点天然截断。
// 多条链接只取第一条（v0.1 一次一条）；一条都提不出返回空串。
QString extractFirstHttpUrl(const QString &text);

} // namespace octograb