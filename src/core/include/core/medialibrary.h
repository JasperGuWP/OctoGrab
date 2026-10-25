#pragma once

#include <optional>

#include <QList>
#include <QString>

#include <core/mediaentry.h>

namespace octograb {

// 媒体库。库目录是唯一物理事实来源，后端自己的输出目录一律视为临时区。
class MediaLibrary
{
public:
    explicit MediaLibrary(QString libraryDirectory);

    const QString &directory() const;
    const QList<MediaEntry> &entries() const;

    // 把临时区里的产物移入库目录、按统一模板重命名、写同主名 sidecar，然后登记为条目。
    // 移动或写 sidecar 失败时不登记，返回 std::nullopt（库目录里不留索引不到的孤儿文件）。
    std::optional<MediaEntry> ingest(const MediaEntry &candidate,
                                     const QString &stagedFilePath,
                                     const Provenance &provenance);

private:
    QString m_libraryDirectory;
    QList<MediaEntry> m_entries;
};

} // namespace octograb
