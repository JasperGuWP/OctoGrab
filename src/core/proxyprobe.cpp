#include <core/proxyprobe.h>

#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>

namespace octograb {

ProxyProbe::ProxyProbe(QObject *parent, int timeoutMs)
    : QObject(parent),
      m_manager(new QNetworkAccessManager(this)),
      m_timeoutMs(timeoutMs),
      m_deadline(new QTimer(this))
{
    m_deadline->setSingleShot(true);
    connect(m_deadline, &QTimer::timeout, this, [this] {
        if (m_reply)
            m_reply->abort();
    });
}

QUrl ProxyProbe::defaultTarget()
{
    return QUrl{QStringLiteral("https://www.youtube.com/generate_204")};
}

void ProxyProbe::test(const QString &proxyUrl, const QUrl &target)
{
    ++m_generation;
    const int generation = m_generation;
    // 重测即中止旧回复：它的 finished 仍会发，但代际不符被忽略，不覆盖新状态。
    if (m_reply)
        m_reply->abort();

    QNetworkProxy proxy(QNetworkProxy::NoProxy);
    if (!proxyUrl.isEmpty()) {
        const QUrl url(proxyUrl);
        // http/https 都走 Qt 的 HttpProxy 类型（https 代理是 TLS-in-proxy 的口语说法，
        // Qt 按目标 scheme 决定隧道与否）；socks5 走 Socks5Proxy，握手与鉴权 Qt 自己做。
        const QNetworkProxy::ProxyType type = url.scheme().toLower() == QLatin1StringView{"socks5"}
                                                  ? QNetworkProxy::Socks5Proxy
                                                  : QNetworkProxy::HttpProxy;
        proxy = QNetworkProxy(type, url.host(), static_cast<quint16>(url.port()),
                              url.userName(), url.password());
    }
    m_manager->setProxy(proxy);

    QNetworkRequest request(target);
    request.setTransferTimeout(m_timeoutMs);
    QNetworkReply *reply = m_manager->get(request);
    m_reply = reply;
    m_deadline->start(m_timeoutMs);
    const bool viaProxy = !proxyUrl.isEmpty();
    connect(reply, &QNetworkReply::finished, this, [this, reply, viaProxy, generation] {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        m_reply = nullptr;
        m_deadline->stop();
        const QNetworkReply::NetworkError error = reply->error();
        const int status =
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        if (error == QNetworkReply::NoError && status == 204) {
            emit tested(true,
                        viaProxy ? QStringLiteral("已连通：代理可达，YouTube 探针通过。")
                                 : QStringLiteral("已连通：YouTube 探针通过。"));
            return;
        }
        // 话术照 ui.md：<出了什么>。<你可以怎么办>，两句封顶，不贴错误码。
        // OperationCanceledError 只来自上面的截止定时器（重测中止已被代际守卫拦掉）。
        if (error == QNetworkReply::OperationCanceledError) {
            emit tested(false,
                        viaProxy ? QStringLiteral("连接代理超时。检查代理是否正常运行。")
                                 : QStringLiteral("连接 YouTube 超时。检查网络之后再试一次。"));
            return;
        }
        if (error == QNetworkReply::ProxyAuthenticationRequiredError || status == 407) {
            emit tested(false, QStringLiteral("代理鉴权没通过。检查账号与密码。"));
            return;
        }
        switch (error) {
        case QNetworkReply::ProxyConnectionRefusedError:
        case QNetworkReply::ProxyConnectionClosedError:
        case QNetworkReply::ProxyNotFoundError:
        case QNetworkReply::ProxyTimeoutError:
            emit tested(false,
                        QStringLiteral("连不上代理服务器。检查地址与端口，确认代理正在运行。"));
            return;
        default:
            break;
        }
        if (error != QNetworkReply::NoError) {
            emit tested(false,
                        viaProxy
                            ? QStringLiteral("经代理连不上 YouTube。检查代理能否访问外网。")
                            : QStringLiteral("连不上 YouTube。检查网络之后再试一次。"));
            return;
        }
        emit tested(false,
                    viaProxy
                        ? QStringLiteral("代理可达，但 YouTube 探针没有通过。检查代理的转发规则。")
                        : QStringLiteral("YouTube 探针没有通过。稍后再试一次。"));
    });
}

} // namespace octograb