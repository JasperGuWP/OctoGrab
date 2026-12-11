#include <optional>

#include <QTcpServer>
#include <QTcpSocket>
#include <QSignalSpy>

#include <QtTest>

#include <core/proxyprobe.h>

using namespace octograb;

namespace {

// loopback 上的假代理/假源站（照 fakedtkserver 的「真起一个假后端」先例）：
// 三种角色按 mode 切换——origin（源站，直接应答 HTTP）、http-proxy（认绝对 URI 的
// HTTP 代理，可脚本 407 鉴权挑战）、socks5（真走一遍握手再当隧道应答 HTTP）。
// 收到的请求行记进 requests()，好断言「请求真经过了代理」而不是直连冒充。
class FakeProxyServer : public QObject
{
    Q_OBJECT
public:
    enum class Mode { Origin, HttpProxy, Socks5 };

    Mode mode = Mode::Origin;
    int status = 204;
    // 407 挑战：第一次没有 Proxy-Authorization 的请求回 407，带了就放行。
    bool requireAuth = false;
    // socks5 握手要求用户名/密码子协商（RFC 1929），验凭证真的递到了代理。
    bool socksAuth = false;
    bool silent = false; // 收下连接什么都不回：验超时路。
    QStringList requests;
    QStringList heads; // 完整请求头块：断言鉴权头真的带了没有。

    bool listen()
    {
        connect(&m_server, &QTcpServer::newConnection, this, &FakeProxyServer::onConnection);
        return m_server.listen(QHostAddress::LocalHost, 0);
    }

    quint16 port() const { return m_server.serverPort(); }

    QString url() const
    {
        return QStringLiteral("http://127.0.0.1:%1/generate_204").arg(port());
    }

private:
    void onConnection()
    {
        while (QTcpSocket *socket = m_server.nextPendingConnection()) {
            m_stage[socket] = mode == Mode::Socks5 ? Stage::SocksGreeting : Stage::Http;
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] { onRead(socket); });
            connect(socket, &QTcpSocket::disconnected, socket, [this, socket] {
                m_buffers.remove(socket);
                m_stage.remove(socket);
                socket->deleteLater();
            });
        }
    }

    enum class Stage { SocksGreeting, SocksAuth, SocksConnect, Http };

    void onRead(QTcpSocket *socket)
    {
        if (silent)
            return;
        QByteArray &buffer = m_buffers[socket];
        buffer.append(socket->readAll());
        Stage &stage = m_stage[socket];

        if (stage == Stage::SocksGreeting) {
            if (buffer.size() < 2 || buffer.size() < 2 + static_cast<quint8>(buffer[1]))
                return;
            const int methods = static_cast<quint8>(buffer[1]);
            buffer.remove(0, 2 + methods);
            if (socksAuth) {
                socket->write(QByteArray::fromHex("0502")); // 选用户名/密码子协商。
                stage = Stage::SocksAuth;
            } else {
                socket->write(QByteArray::fromHex("0500"));
                stage = Stage::SocksConnect;
            }
        }
        if (stage == Stage::SocksAuth) {
            if (buffer.size() < 2)
                return;
            const int userLen = static_cast<quint8>(buffer[1]);
            if (buffer.size() < 2 + userLen + 1)
                return;
            const int passLen = static_cast<quint8>(buffer[2 + userLen]);
            if (buffer.size() < 2 + userLen + 1 + passLen)
                return;
            requests.append(QStringLiteral("SOCKS5-AUTH %1:%2")
                                .arg(QString::fromUtf8(buffer.mid(2, userLen)),
                                     QString::fromUtf8(buffer.mid(3 + userLen, passLen))));
            buffer.remove(0, 2 + userLen + 1 + passLen);
            socket->write(QByteArray::fromHex("0100")); // 鉴权成功。
            stage = Stage::SocksConnect;
        }
        if (stage == Stage::SocksConnect) {
            if (buffer.size() < 5)
                return;
            int addressLen = 0;
            const char atyp = buffer[3];
            if (atyp == 0x01)
                addressLen = 4;
            else if (atyp == 0x03)
                addressLen = 1 + static_cast<quint8>(buffer[4]);
            else if (atyp == 0x04)
                addressLen = 16;
            if (buffer.size() < 4 + addressLen + 2)
                return;
            buffer.remove(0, 4 + addressLen + 2);
            socket->write(QByteArray::fromHex("05000001000000000000")); // 连上了。
            stage = Stage::Http;
        }
        if (stage == Stage::Http) {
            const int headEnd = buffer.indexOf("\r\n\r\n");
            if (headEnd < 0)
                return;
            const QByteArray head = buffer.left(headEnd);
            buffer.remove(0, headEnd + 4);
            heads.append(QString::fromUtf8(head));
            const QList<QByteArray> lines = head.split('\n');
            const QByteArray requestLine = lines.first().trimmed();
            requests.append(QString::fromUtf8(requestLine));

            // Qt 发的头名是小写（proxy-authorization），认头不分大小写。
            if (requireAuth && !head.toLower().contains("proxy-authorization:")) {
                socket->write("HTTP/1.1 407 Proxy Authentication Required\r\n"
                              "Proxy-Authenticate: Basic realm=\"octograb-test\"\r\n"
                              "Content-Length: 0\r\n\r\n");
                return;
            }
            const QByteArray reason = status == 204 ? "No Content" : "Service Unavailable";
            socket->write(QByteArrayLiteral("HTTP/1.1 ") + QByteArray::number(status)
                          + QByteArrayLiteral(" ") + reason + QByteArrayLiteral("\r\n")
                          + QByteArrayLiteral("Content-Length: 0\r\n\r\n"));
        }
    }

    // 声明序即析构逆序：server 最后声明、最先析构——它析构时删子 socket 会发
    // disconnected，那个 lambda 还要摸这两张哈希表，表必须先于 server 活着。
    QHash<QTcpSocket *, QByteArray> m_buffers;
    QHash<QTcpSocket *, Stage> m_stage;
    QTcpServer m_server;
};

// 等 tested 落地并取结论。探针是异步的（QNAM），超时给足但不等真 10s。
struct Outcome {
    bool ok;
    QString detail;
};

std::optional<Outcome> awaitTested(QSignalSpy &spy)
{
    if (spy.isEmpty() && !spy.wait(5000))
        return std::nullopt;
    const QList<QVariant> arguments = spy.takeFirst();
    return Outcome{arguments.at(0).toBool(), arguments.at(1).toString()};
}

} // namespace

class TstProxyProbe : public QObject
{
    Q_OBJECT

private slots:
    void direct204IsOk();
    void non204IsFailed();
    void unreachableProxyIsFailed();
    void httpProxyReallyCarriesTheRequest();
    void httpProxyAuthChallengeIsAnsweredWithCredentials();
    void httpProxyWrongCredentialsFailWithAuthReason();
    void socks5ProxyHandshakesAndTunnels();
    void socks5CredentialsReachTheProxy();
    void silenceTimesOutAsFailure();
    void staleConclusionDoesNotLandAfterRetest();
};

// 不配代理 = 直连探测：204 即连通。测试目标注入 loopback，不打真 YouTube。
void TstProxyProbe::direct204IsOk()
{
    FakeProxyServer server;
    QVERIFY(server.listen());
    ProxyProbe probe;
    QSignalSpy spy(&probe, &ProxyProbe::tested);
    probe.test(QString(), QUrl(server.url()));
    const auto outcome = awaitTested(spy);
    QVERIFY(outcome.has_value());
    QVERIFY(outcome->ok);
    QVERIFY(!outcome->detail.isEmpty());
    QCOMPARE(server.requests.size(), qsizetype{1});
    QVERIFY(server.requests.first().startsWith(QStringLiteral("GET /generate_204")));
}

void TstProxyProbe::non204IsFailed()
{
    FakeProxyServer server;
    server.status = 503;
    QVERIFY(server.listen());
    ProxyProbe probe;
    QSignalSpy spy(&probe, &ProxyProbe::tested);
    probe.test(QString(), QUrl(server.url()));
    const auto outcome = awaitTested(spy);
    QVERIFY(outcome.has_value());
    QVERIFY(!outcome->ok);
}

// 代理地址指着一个没人监听的端口：可读失败，不是崩溃也不是永远等。
void TstProxyProbe::unreachableProxyIsFailed()
{
    quint16 deadPort = 0;
    {
        QTcpServer placeholder;
        QVERIFY(placeholder.listen(QHostAddress::LocalHost, 0));
        deadPort = placeholder.serverPort();
    } // 关掉之后那个端口没人听。
    ProxyProbe probe(nullptr, 2000);
    QSignalSpy spy(&probe, &ProxyProbe::tested);
    probe.test(QStringLiteral("socks5://127.0.0.1:%1").arg(deadPort),
               QUrl(QStringLiteral("http://127.0.0.1:1/generate_204")));
    const auto outcome = awaitTested(spy);
    QVERIFY(outcome.has_value());
    QVERIFY(!outcome->ok);
    QVERIFY(outcome->detail.contains(QStringLiteral("代理")));
}

// HTTP 代理：QNAM 应把绝对 URI 的请求发给代理（而不是直连源站）。假代理直接应答，
// 请求行里的绝对 URI 就是「真走了代理」的证据。
void TstProxyProbe::httpProxyReallyCarriesTheRequest()
{
    FakeProxyServer server;
    server.mode = FakeProxyServer::Mode::HttpProxy;
    QVERIFY(server.listen());
    ProxyProbe probe;
    QSignalSpy spy(&probe, &ProxyProbe::tested);
    probe.test(QStringLiteral("http://127.0.0.1:%1").arg(server.port()),
               QUrl(QStringLiteral("http://example.invalid/generate_204")));
    const auto outcome = awaitTested(spy);
    QVERIFY(outcome.has_value());
    QVERIFY(outcome->ok);
    QCOMPARE(server.requests.size(), qsizetype{1});
    QVERIFY(server.requests.first().contains(QStringLiteral("http://example.invalid/generate_204")));
}

// 407 挑战 → 凭证自动应答 → 204：账密配在代理上，鉴权往返不用用户再做什么。
void TstProxyProbe::httpProxyAuthChallengeIsAnsweredWithCredentials()
{
    FakeProxyServer server;
    server.mode = FakeProxyServer::Mode::HttpProxy;
    server.requireAuth = true;
    QVERIFY(server.listen());
    ProxyProbe probe;
    QSignalSpy spy(&probe, &ProxyProbe::tested);
    probe.test(QStringLiteral("http://user:pass@127.0.0.1:%1").arg(server.port()),
               QUrl(QStringLiteral("http://example.invalid/generate_204")));
    const auto outcome = awaitTested(spy);
    QVERIFY(outcome.has_value());
    QVERIFY2(outcome->ok, qPrintable(outcome->detail + QStringLiteral(" | heads=%1")
                                                          .arg(server.heads.join(QStringLiteral(" || ")))));
    QCOMPARE(server.requests.size(), qsizetype{2});
}

// 凭证错（代理恒 407）：失败话术指向账号密码，不是「连不上」。
void TstProxyProbe::httpProxyWrongCredentialsFailWithAuthReason()
{
    FakeProxyServer server;
    server.mode = FakeProxyServer::Mode::HttpProxy;
    server.requireAuth = true;
    QVERIFY(server.listen());
    // 不带凭证：407 之后没有可应答的账密，必败。
    ProxyProbe probe;
    QSignalSpy spy(&probe, &ProxyProbe::tested);
    probe.test(QStringLiteral("http://127.0.0.1:%1").arg(server.port()),
               QUrl(QStringLiteral("http://example.invalid/generate_204")));
    const auto outcome = awaitTested(spy);
    QVERIFY(outcome.has_value());
    QVERIFY(!outcome->ok);
    QVERIFY(outcome->detail.contains(QStringLiteral("鉴权")));
}

// SOCKS5（默认类型）：真握手（greeting → connect → 隧道），HTTP 请求在隧道里以
// origin-form 出现——与 HTTP 代理的绝对 URI 区分开，两种类型各自的接线都被验到。
void TstProxyProbe::socks5ProxyHandshakesAndTunnels()
{
    FakeProxyServer server;
    server.mode = FakeProxyServer::Mode::Socks5;
    QVERIFY(server.listen());
    ProxyProbe probe;
    QSignalSpy spy(&probe, &ProxyProbe::tested);
    probe.test(QStringLiteral("socks5://127.0.0.1:%1").arg(server.port()),
               QUrl(QStringLiteral("http://example.invalid/generate_204")));
    const auto outcome = awaitTested(spy);
    QVERIFY(outcome.has_value());
    QVERIFY(outcome->ok);
    QCOMPARE(server.requests.size(), qsizetype{1});
    QVERIFY(server.requests.first().startsWith(QStringLiteral("GET /generate_204")));
}

// SOCKS5 用户名/密码子协商：凭证真的递到了代理（RFC 1929 那一轮）。
void TstProxyProbe::socks5CredentialsReachTheProxy()
{
    FakeProxyServer server;
    server.mode = FakeProxyServer::Mode::Socks5;
    server.socksAuth = true;
    QVERIFY(server.listen());
    ProxyProbe probe;
    QSignalSpy spy(&probe, &ProxyProbe::tested);
    probe.test(QStringLiteral("socks5://user:pass@127.0.0.1:%1").arg(server.port()),
               QUrl(QStringLiteral("http://example.invalid/generate_204")));
    const auto outcome = awaitTested(spy);
    QVERIFY(outcome.has_value());
    QVERIFY(outcome->ok);
    QVERIFY(server.requests.contains(QStringLiteral("SOCKS5-AUTH user:pass")));
}

// 收下连接什么都不回：超时是一条可读失败，不是永远「测试中…」。
void TstProxyProbe::silenceTimesOutAsFailure()
{
    FakeProxyServer server;
    server.silent = true;
    QVERIFY(server.listen());
    ProxyProbe probe(nullptr, 300);
    QSignalSpy spy(&probe, &ProxyProbe::tested);
    probe.test(QString(), QUrl(server.url()));
    const auto outcome = awaitTested(spy);
    QVERIFY(outcome.has_value());
    QVERIFY(!outcome->ok);
}

// 立刻重测：旧请求的结论不许落地（它说的是旧配置/旧请求）。旧回复被中止且被代际
// 守卫忽略，落地的只有新请求那一条 ok。
void TstProxyProbe::staleConclusionDoesNotLandAfterRetest()
{
    FakeProxyServer silent;
    silent.silent = true;
    QVERIFY(silent.listen());
    FakeProxyServer good;
    QVERIFY(good.listen());
    ProxyProbe probe(nullptr, 800);
    QSignalSpy spy(&probe, &ProxyProbe::tested);
    probe.test(QString(), QUrl(silent.url()));
    probe.test(QString(), QUrl(good.url()));
    const auto outcome = awaitTested(spy);
    QVERIFY(outcome.has_value());
    QVERIFY2(outcome->ok, qPrintable(outcome->detail));
    // 旧回复的中止/超时都不许再发第二条结论（800ms 超时落在观察窗内）。
    QTest::qWait(1200);
    QCOMPARE(spy.size(), 0);
}

QTEST_GUILESS_MAIN(TstProxyProbe)

#include "tst_proxyprobe.moc"