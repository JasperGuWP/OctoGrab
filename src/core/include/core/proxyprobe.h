#pragma once

#include <QObject>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

namespace octograb {

// 下载代理的连通探针（v0.3 票 08，定案 2）：QNAM + QNetworkProxy 按已提交字段配代理，
// GET YouTube 自家的连通探针（generate_204，返回 204 零页面开销）——测的正是 yt-dlp
// 要打的域。10s 超时。局限如实说：测「代理可达 + 鉴权通过」，不是 yt-dlp 进程端到端
//（yt-dlp 自带 HTTP 栈）；真 --simulate 探针最忠实但秒级慢、还得选「永远在」的探针视频，不值。
//
// 与微信代理完全两层：那是抓包用的系统代理（注册表 ProxyEnable/ProxyServer），
// 这里只配本探针自己的 QNAM，不碰系统代理。
class ProxyProbe : public QObject
{
    Q_OBJECT
public:
    // timeoutMs 注入是给测试的（照 DtkAdapter 先例）；生产默认 10s。
    explicit ProxyProbe(QObject *parent = nullptr, int timeoutMs = 10000);

    // 生产探针目标。测试注入 loopback 假源站/假代理，不打真 YouTube。
    static QUrl defaultTarget();

    // proxyUrl 是 ytdlp::proxyUrlFor 产出的形状（scheme://[user:pass@]host:port）；
    // 空串 = 直连探测。结论恰好落地一次（tested），超时也是一条可读失败。
    void test(const QString &proxyUrl, const QUrl &target = defaultTarget());

signals:
    void tested(bool ok, const QString &detail);

private:
    QNetworkAccessManager *m_manager;
    int m_timeoutMs;
    // 代际守卫：重测即中止旧回复，旧回复迟到的 finished 认代际不符就忽略——
    // 旧结论说的是旧请求，不许覆盖新状态（照服务层过期解析同一道理）。
    int m_generation = 0;
    QNetworkReply *m_reply = nullptr;
    // 总时长截止：setTransferTimeout 是空闲超时（有字节即重置），慢滴答响应能拖过
    // 10s；这颗定时器到点中止，保证「10s 超时」是总时长口径。
    QTimer *m_deadline;
};

} // namespace octograb