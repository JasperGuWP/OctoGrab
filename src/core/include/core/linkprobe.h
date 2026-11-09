#pragma once

#include <core/provisioning.h>

class QTcpSocket;

namespace octograb {

// LinkProbe 的真实实现：对 youtube.com:443 做一次 TCP connect，2 秒内连不上即判
// 「原生链路不可达」。测试注入假件（LinkProbe 是接缝），所以这个类和 NetworkTransfer
// 一样不注入 socket、不为它单写测试——行为全在假件那一侧锁住。
//
// 探 youtube 而不探 api.github.com：国内 api.github.com 常常是通的、坏的是资产下载
// 那条边（票 11 实测），探它等于永远答「通」。youtube 是「国际链路开没开」的信号，
// 探测只定先试谁，误判由运行时换域名兜底（ADR-0008）。
class TcpLinkProbe : public LinkProbe
{
    Q_OBJECT
public:
    explicit TcpLinkProbe(QObject *parent = nullptr);

    void start() override;

private:
    // 恰好落地一次的结果：connected / 出错 / 超时三路都汇到这里。
    void settle(bool nativeReachable);

    QTcpSocket *m_socket;
    bool m_settled = false;
};

} // namespace octograb
