#include <core/linkprobe.h>

#include <QTcpSocket>
#include <QTimer>

namespace octograb {

namespace {
// 2 秒：连得上通常一两百毫秒内就连上了；连不上的（丢包）等多久都一样，
// 2 秒是「启动时值得为探测停留」的上限（ADR-0008）。
constexpr int kProbeTimeoutMs = 2000;
} // namespace

TcpLinkProbe::TcpLinkProbe(QObject *parent)
    : LinkProbe(parent), m_socket(new QTcpSocket(this))
{
    connect(m_socket, &QTcpSocket::connected, this, [this] { settle(true); });
    // 拒绝、DNS 解不出、TLS 前的任何 socket 错误都算「不可达」：探测分不出也不该分
    // 失败的种类，它只回答先试哪边。
    connect(m_socket, &QAbstractSocket::errorOccurred, this, [this] { settle(false); });
}

void TcpLinkProbe::start()
{
    QTimer::singleShot(kProbeTimeoutMs, this, [this] {
        if (m_settled)
            return;
        m_socket->abort();
        settle(false);
    });
    m_socket->connectToHost(QStringLiteral("youtube.com"), 443);
}

void TcpLinkProbe::settle(bool nativeReachable)
{
    if (m_settled)
        return;
    m_settled = true;
    m_socket->abort(); // 结果已定，连接本身用不着了
    emit finished(nativeReachable);
}

} // namespace octograb
