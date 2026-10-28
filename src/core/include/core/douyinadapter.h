#pragma once

#include <QString>

#include <core/backendadapter.h>

class QProcess;

namespace octograb {

// douyin-downloader 的适配器：抖音的专用后端，单链接。进程外驱动上游的 Python CLI，
// 不链接、不 fork、不 vendoring（ADR-0001）；目录由用户自备（ADR-0003）。
//
// 两处与 yt-dlp 适配器不一样，都是上游的形态决定的：
//
// 1. **不能只解析不下载**（canResolve() 答 false）。上游的 CLI 一跑就是下载，没有「只取元数据」
//    那一步，让它解析等于偷偷替用户下了一次。所以抖音链接的解析让给通用后端，下载才轮到这里。
// 2. **退出码不可信**。单条失败时上游只打印失败、进程仍以 0 退出，所以成败一律看临时区里
//    有没有出现产物——与「库目录是唯一事实来源」同一个思路：认文件，不认后端怎么说。
class DouyinAdapter : public BackendAdapter
{
    Q_OBJECT
public:
    // 自备目录与 Python 解释器都由外面给：环境检测是票 07 的事，适配器不自己找。
    // 目录为空是合法状态（用户还没配），那时下载以一句可读的原因失败，服务层接着回退。
    DouyinAdapter(QString douyinDirectory,
                  QString pythonExecutable,
                  QString stagingDirectory,
                  QObject *parent = nullptr);

    BackendId id() const override;
    bool accepts(const QUrl &url) const override;
    bool canResolve() const override;
    Provenance provenanceFor(const QString &platform) const override;

    void resolve(const QUrl &url) override;
    // 档位这一票不翻译：上游的 video_quality（original / highest / 分档）与语义档位的对应
    // 关系是票 06 的事，这里让它用上游自己的默认值。
    void download(const MediaEntry &entry, const TierSelection &tier) override;

    // 用户在设置页换了自备目录、或那边刚建好 venv 时换掉这两个值。
    // 目录与解释器要一起换：解释器是按目录推出来的（.venv 在里面），只换一个就会跑错 Python。
    void setEnvironment(const QString &douyinDirectory, const QString &pythonExecutable);
    const QString &douyinDirectory() const;

private:
    QString m_douyinDirectory;
    QString m_pythonExecutable;
    QString m_stagingDirectory;
};

} // namespace octograb
