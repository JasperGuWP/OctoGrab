#include "pastedlink.h"

#include <QRegularExpression>

namespace octograb {

QString extractFirstHttpUrl(const QString &text)
{
    // 白名单只收 ASCII URL 字符：中文、全角标点、空格天然截断，分享口令里链接后面
    // 紧跟的推广文案不会粘进来。括号与引号不收——它们更常是文案的包裹符而不是 URL 的一部分。
    static const QRegularExpression re(
        QStringLiteral("https?://[A-Za-z0-9\\-._~:/?#@!$&*+,;=%]+"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = re.match(text);
    if (!match.hasMatch())
        return {};
    // 英文句尾标点（'https://x/a.' 的句点）不是 URL 的一部分；URL 自身以这些字符结尾极罕见。
    QString url = match.captured(0);
    while (!url.isEmpty() && QStringLiteral(".,;:!").contains(url.at(url.size() - 1)))
        url.chop(1);
    return url;
}

} // namespace octograb