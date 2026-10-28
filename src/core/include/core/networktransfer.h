#pragma once

#include <QHash>
#include <QPointer>

#include <core/provisioning.h>

class QNetworkAccessManager;
class QNetworkReply;

namespace octograb {

// HttpTransfer 的真实实现。测试注入假件，所以供给这条链的断言一条都不走网络（spec 的要求）。
//
// 放在 core 而不是 app：接缝与它的真实实现该在一个地方，否则换掉实现要跨两个模块。
// 代价是 octograb_core 多链一个 Qt6::Network——它不是 GUI/QML 模块，无 GUI 的测试照样跑。
class NetworkTransfer : public HttpTransfer
{
    Q_OBJECT
public:
    explicit NetworkTransfer(QObject *parent = nullptr);

    void get(const QUrl &url) override;

private:
    QNetworkAccessManager *m_manager;
    // 同一个 URL 上已经有一次在飞就不再起第二次：两张卡上的按钮都能点。
    QHash<QUrl, QPointer<QNetworkReply>> m_inFlight;
};

} // namespace octograb
