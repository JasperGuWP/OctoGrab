#include <core/networktransfer.h>

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

namespace octograb {

NetworkTransfer::NetworkTransfer(QObject *parent)
    : HttpTransfer(parent), m_manager(new QNetworkAccessManager(this))
{
}

void NetworkTransfer::get(const QUrl &url)
{
    if (m_inFlight.contains(url) && m_inFlight.value(url))
        return;

    QNetworkRequest request(url);
    // GitHub 的 API 要求带 User-Agent，否则一律 403。
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("OctoGrab/0.1"));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    // 发行资产的下载地址会跳到 CDN，跳转期间也要有进度，不然 37MB 的下载在界面上
    // 会先停一会儿在 0%。
    request.setAttribute(QNetworkRequest::HttpPipeliningAllowedAttribute, false);

    QNetworkReply *reply = m_manager->get(request);
    m_inFlight.insert(url, reply);

    connect(reply, &QNetworkReply::downloadProgress, this, [this, url](qint64 received,
                                                                      qint64 total) {
        emit progressed(url, received, total);
    });

    connect(reply, &QNetworkReply::finished, this, [this, url, reply] {
        m_inFlight.remove(url);
        reply->deleteLater();

        if (reply->error() != QNetworkReply::NoError) {
            emit finished(url, QByteArray(), reply->errorString());
            return;
        }
        const int status =
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        // 3xx 已经被重定向策略跟掉了；4xx/5xx 时 body 是上游的错误页，不是资产。
        if (status != 0 && (status < 200 || status >= 300)) {
            emit finished(url,
                          QByteArray(),
                          QStringLiteral("上游返回了 HTTP %1").arg(status));
            return;
        }
        emit finished(url, reply->readAll(), QString());
    });
}

} // namespace octograb
