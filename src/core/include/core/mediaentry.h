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

    MediaType mediaType = MediaType::Video;
    std::optional<qint64> durationSeconds;
    std::optional<qint64> sizeBytes;
    std::optional<int> resolutionHeight;
    std::optional<QDate> uploadDate;

    std::optional<Provenance> provenance;
    QString libraryPath;
};

} // namespace octograb
