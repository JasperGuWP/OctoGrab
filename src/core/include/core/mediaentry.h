#pragma once

#include <optional>

#include <QDate>
#include <QString>
#include <QUrl>

#include <core/backendid.h>
#include <core/tier.h>

namespace octograb {

// 出处：实际完成下载的后端，以及是否无水印。回退发生时与路由选定的默认后端不同。
struct Provenance {
    BackendId backend;
    bool watermarkFree = false;

    friend bool operator==(const Provenance &, const Provenance &) = default;
};

// 条目：媒体库中的一条记录，一个可下载或已下载的媒体对象。
// 解析出来时尚未入库，provenance 与 libraryPath 为空；入库后两者才有值。
//
// 元数据字段一律 optional：后端没报就是没有，界面按「缺字段整段省略」处理，
// 不填零值、不显示「未知」。
struct MediaEntry {
    QString platform;
    QString contentId;
    QString title;
    QString author;
    QUrl sourceUrl;
    // 缩略图是平台上的远端地址，不是本地文件：条目行异步加载，取不到就停在骨架占位上。
    // 无效即「后端没报」，与下面那些 optional 字段同一个意思（QUrl 自己就有空态，不套 optional）。
    QUrl thumbnailUrl;

    MediaType mediaType = MediaType::Video;
    std::optional<qint64> durationSeconds;
    std::optional<qint64> sizeBytes;
    std::optional<int> resolutionHeight;
    std::optional<QDate> uploadDate;

    std::optional<Provenance> provenance;
    QString libraryPath;
};

} // namespace octograb
