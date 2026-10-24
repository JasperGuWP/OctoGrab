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

    // 把临时区里的产物移入库目录并登记为条目。移动失败时不登记，返回 std::nullopt。
    std::optional<MediaEntry> ingest(const MediaEntry &candidate,
                                     const QString &stagedFilePath,
                                     const Provenance &provenance);

private:
    QString m_libraryDirectory;
    QList<MediaEntry> m_entries;
};

} // namespace octograb
