#pragma once

#include <optional>

#include <QList>
#include <QString>

#include <core/mediaentry.h>

namespace octograb {

// 媒体库。库目录是唯一物理事实来源，后端自己的输出目录一律视为临时区。
// entries() 一律按最近入库在前。
class MediaLibrary
{
public:
    explicit MediaLibrary(QString libraryDirectory);

    const QString &directory() const;
    const QList<MediaEntry> &entries() const;

    // 换库目录。只改指向、清空索引：文件一个都不动，新目录里有什么要靠 rebuild() 去读。
    void setDirectory(const QString &libraryDirectory);

    // 扫描库目录、读同主名 sidecar，重建内存索引（启动时由服务层调用）。
    // 没有 sidecar 的文件不进索引；sidecar 读不懂、或它指的媒体文件已经不在了，同样不进索引。
    // 三种情况都不报错、不猜测，库目录里的文件一律原样不动——重建只读不写。
    void rebuild();

    // 把临时区里的产物移入库目录、按统一模板重命名、写同主名 sidecar，然后登记为条目。
    // 移动或写 sidecar 失败时不登记，返回 std::nullopt（库目录里不留索引不到的孤儿文件）。
    std::optional<MediaEntry> ingest(const MediaEntry &candidate,
                                     const QString &stagedFilePath,
                                     const Provenance &provenance);

    // 删除条目：媒体文件与 sidecar 一起移除，然后从索引里去掉。
    // 媒体文件先删：它被占用（播放器开着）是最常见的失败，这时两个文件都不动、整条留着，
    // 界面上还能再试一次。万一媒体删掉了而 sidecar 删不掉，索引里这条会暂时指着一个
    // 不存在的文件——再点一次删除就能收尾（媒体已不在会直接跳过），重启后的重建也会跳过它。
    bool remove(const QString &libraryPath);

private:
    QString m_libraryDirectory;
    QList<MediaEntry> m_entries;
};

} // namespace octograb
