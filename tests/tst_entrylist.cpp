#include <QSignalSpy>
#include <QUrl>
#include <QVariant>

#include <QtTest>

#include <core/backendid.h>
#include <core/mediaentry.h>
#include <core/tier.h>

#include "entrylistmodel.h"
#include "tierchoices.h"

using namespace octograb;

namespace {

const QString kPlatform = QStringLiteral("youtube");

MediaEntry entry(const QString &contentId, const QString &title)
{
    MediaEntry result;
    result.platform = kPlatform;
    result.contentId = contentId;
    result.title = title;
    result.sourceUrl = QUrl{QStringLiteral("https://www.youtube.com/watch?v=%1").arg(contentId)};
    return result;
}

// 入库后的那一份：出处与库路径只有入库才有值。
MediaEntry ingested(const MediaEntry &candidate)
{
    MediaEntry result = candidate;
    result.provenance = Provenance{BackendId::YtDlp, true};
    result.libraryPath = QStringLiteral("D:/Videos/OctoGrab/[youtube] %1 [%2].webm")
                             .arg(candidate.title, candidate.contentId);
    return result;
}

QVariant roleAt(const EntryListModel &model, int row, EntryListModel::Role role)
{
    return model.data(model.index(row), role);
}

} // namespace

// 第一屏的 QML 面前那一层：行集合、显示文本、进度落位、档位下标翻译。
// 这一层只依赖 QtCore，所以能在无 GUI 的测试里跑；QML_ELEMENT 只在 AppSession 上。
class TstEntryList : public QObject
{
    Q_OBJECT

private slots:
    void resolvedEntryBecomesARowWithDisplayTexts();
    void metadataTheBackendDidNotReportBecomesEmptyText();
    void longDurationCarriesHours();
    void ingestedEntryCarriesProvenanceAndLibraryPath();
    void newRowsAppendWithoutReorderingExistingOnes();
    void progressLandsOnTheRowItBelongsTo();
    void progressWithoutTotalStaysIndeterminate();
    void downloadingRowSurvivesANewResolve();
    void ingestClearsTheDownloadingState();
    void progressOnAnIngestedRowIsIgnored();
    void entryAtHandsBackWhatTheServiceNeeds();
    void tierLabelsFollowTheSpecOrder();
    void tierIndicesMapToCoreEnums();
    void defaultIndicesPointAtTheCoreDefaults();
};

void TstEntryList::resolvedEntryBecomesARowWithDisplayTexts()
{
    EntryListModel model;
    auto resolved = entry(QStringLiteral("dQw4w9WgXcQ"), QStringLiteral("Never Gonna Give You Up"));
    resolved.author = QStringLiteral("Rick Astley");
    resolved.durationSeconds = 213;
    resolved.sizeBytes = 243768398;
    resolved.resolutionHeight = 2160;
    resolved.thumbnailUrl = QUrl{QStringLiteral("https://i.ytimg.com/vi/dQw4w9WgXcQ/maxres.jpg")};

    model.sync({resolved}, {});

    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(roleAt(model, 0, EntryListModel::TitleRole).toString(), resolved.title);
    QCOMPARE(roleAt(model, 0, EntryListModel::AuthorRole).toString(), resolved.author);
    QCOMPARE(roleAt(model, 0, EntryListModel::DurationTextRole).toString(),
             QStringLiteral("3:33"));
    // 1024 进位、三位数不留小数：232.5 MB 的那个 .5 是噪音。
    QCOMPARE(roleAt(model, 0, EntryListModel::SizeTextRole).toString(), QStringLiteral("232 MB"));
    QCOMPARE(roleAt(model, 0, EntryListModel::ResolutionTextRole).toString(),
             QStringLiteral("2160p"));
    QCOMPARE(roleAt(model, 0, EntryListModel::ThumbnailUrlRole).toUrl(), resolved.thumbnailUrl);

    // 还没下载：待下载态、没有进度、没有出处。
    QCOMPARE(roleAt(model, 0, EntryListModel::DownloadStateRole).toString(),
             EntryListModel::statePending);
    QCOMPARE(roleAt(model, 0, EntryListModel::ProgressRole).toReal(), -1.0);
    QVERIFY(roleAt(model, 0, EntryListModel::BackendNameRole).toString().isEmpty());
    QVERIFY(roleAt(model, 0, EntryListModel::LibraryPathRole).toString().isEmpty());
}

// 界面靠空串判断「这段要不要显示」（ui.md：缺字段整段省略，分隔符只在两侧都有值时存在）。
// 这里若填了 "未知" 或 0，条目行就会出现「未知 · 未知 · 0p」。
void TstEntryList::metadataTheBackendDidNotReportBecomesEmptyText()
{
    EntryListModel model;
    model.sync({entry(QStringLiteral("abc"), QStringLiteral("标题"))}, {});

    QCOMPARE(model.rowCount(), 1);
    QVERIFY(roleAt(model, 0, EntryListModel::AuthorRole).toString().isEmpty());
    QVERIFY(roleAt(model, 0, EntryListModel::DurationTextRole).toString().isEmpty());
    QVERIFY(roleAt(model, 0, EntryListModel::SizeTextRole).toString().isEmpty());
    QVERIFY(roleAt(model, 0, EntryListModel::ResolutionTextRole).toString().isEmpty());
    QVERIFY(roleAt(model, 0, EntryListModel::ThumbnailUrlRole).toUrl().isEmpty());
    QCOMPARE(roleAt(model, 0, EntryListModel::WatermarkFreeRole).toBool(), false);
}

void TstEntryList::longDurationCarriesHours()
{
    EntryListModel model;
    auto longVideo = entry(QStringLiteral("abc"), QStringLiteral("长视频"));
    longVideo.durationSeconds = 3725;
    auto shortVideo = entry(QStringLiteral("def"), QStringLiteral("短视频"));
    shortVideo.durationSeconds = 59;

    model.sync({longVideo, shortVideo}, {});

    QCOMPARE(roleAt(model, 0, EntryListModel::DurationTextRole).toString(),
             QStringLiteral("1:02:05"));
    QCOMPARE(roleAt(model, 1, EntryListModel::DurationTextRole).toString(), QStringLiteral("0:59"));
}

void TstEntryList::ingestedEntryCarriesProvenanceAndLibraryPath()
{
    EntryListModel model;
    const auto resolved = entry(QStringLiteral("abc"), QStringLiteral("标题"));

    model.sync({resolved}, {ingested(resolved)});

    // 同一个键在两份输入里都有时只占一行，且以库那边为准。
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(roleAt(model, 0, EntryListModel::DownloadStateRole).toString(),
             EntryListModel::stateLibrary);
    QCOMPARE(roleAt(model, 0, EntryListModel::BackendNameRole).toString(),
             QStringLiteral("yt-dlp"));
    QCOMPARE(roleAt(model, 0, EntryListModel::WatermarkFreeRole).toBool(), true);
    QCOMPARE(roleAt(model, 0, EntryListModel::LibraryPathRole).toString(),
             ingested(resolved).libraryPath);
}

// 行号会跳的列表点不准：新来的接在后面，老行留在原处。
void TstEntryList::newRowsAppendWithoutReorderingExistingOnes()
{
    EntryListModel model;
    const auto first = entry(QStringLiteral("first"), QStringLiteral("第一条"));
    const auto second = entry(QStringLiteral("second"), QStringLiteral("第二条"));

    model.sync({first}, {});
    QCOMPARE(model.rowCount(), 1);

    // 第一条已入库、第二条是新解析出来的（用户又粘了一条链接）。
    model.sync({second}, {ingested(first)});

    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(roleAt(model, 0, EntryListModel::TitleRole).toString(), first.title);
    QCOMPARE(roleAt(model, 0, EntryListModel::DownloadStateRole).toString(),
             EntryListModel::stateLibrary);
    QCOMPARE(roleAt(model, 1, EntryListModel::TitleRole).toString(), second.title);
    QCOMPARE(roleAt(model, 1, EntryListModel::DownloadStateRole).toString(),
             EntryListModel::statePending);
}

void TstEntryList::progressLandsOnTheRowItBelongsTo()
{
    EntryListModel model;
    model.sync({entry(QStringLiteral("first"), QStringLiteral("第一条")),
                entry(QStringLiteral("second"), QStringLiteral("第二条"))},
               {});

    const QSignalSpy changed{&model, &QAbstractItemModel::dataChanged};
    model.applyProgress(DownloadProgress{kPlatform,
                                        QStringLiteral("second"),
                                        8,
                                        qint64{16},
                                        1024.0,
                                        1});

    QCOMPARE(changed.size(), 1);
    QCOMPARE(roleAt(model, 1, EntryListModel::DownloadStateRole).toString(),
             EntryListModel::stateDownloading);
    QCOMPARE(roleAt(model, 1, EntryListModel::ProgressRole).toReal(), 0.5);
    QCOMPARE(roleAt(model, 1, EntryListModel::SpeedTextRole).toString(),
             QStringLiteral("1.0 KB/s"));

    // 别的行不被牵动。
    QCOMPARE(roleAt(model, 0, EntryListModel::DownloadStateRole).toString(),
             EntryListModel::statePending);
    QCOMPARE(roleAt(model, 0, EntryListModel::ProgressRole).toReal(), -1.0);
}

// 分片与流式格式报不出总大小：这时进度条只能是不定态，不能显示成 0%。
void TstEntryList::progressWithoutTotalStaysIndeterminate()
{
    EntryListModel model;
    model.sync({entry(QStringLiteral("abc"), QStringLiteral("标题"))}, {});

    model.applyProgress(DownloadProgress{kPlatform, QStringLiteral("abc"), 4096, {}, 2048.0, {}});

    QCOMPARE(roleAt(model, 0, EntryListModel::ProgressRole).toReal(), -1.0);
    QCOMPARE(roleAt(model, 0, EntryListModel::SpeedTextRole).toString(),
             QStringLiteral("2.0 KB/s"));
    QCOMPARE(roleAt(model, 0, EntryListModel::DownloadStateRole).toString(),
             EntryListModel::stateDownloading);
}

// 下载中用户又粘了一条新链接：解析结果被换掉，但这一行的进度事件还在来，
// 删了行进度就没地方显示。
void TstEntryList::downloadingRowSurvivesANewResolve()
{
    EntryListModel model;
    model.sync({entry(QStringLiteral("abc"), QStringLiteral("标题"))}, {});
    model.markDownloading(0);

    model.sync({}, {});

    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(roleAt(model, 0, EntryListModel::DownloadStateRole).toString(),
             EntryListModel::stateDownloading);
}

void TstEntryList::ingestClearsTheDownloadingState()
{
    EntryListModel model;
    const auto resolved = entry(QStringLiteral("abc"), QStringLiteral("标题"));
    model.sync({resolved}, {});
    model.markDownloading(0);
    model.applyProgress(DownloadProgress{kPlatform, QStringLiteral("abc"), 8, qint64{16}, 1024.0, 1});

    model.sync({}, {ingested(resolved)});

    QCOMPARE(roleAt(model, 0, EntryListModel::DownloadStateRole).toString(),
             EntryListModel::stateLibrary);
    // 入库之后缩略图下沿那条进度 overlay 就该消失，不能停在最后一个数值上。
    QCOMPARE(roleAt(model, 0, EntryListModel::ProgressRole).toReal(), -1.0);
    QVERIFY(roleAt(model, 0, EntryListModel::SpeedTextRole).toString().isEmpty());
}

// 多格式合并时 yt-dlp 会分段报进度，入库之后还可能有迟到的行：不能把库里的条目拉回下载中。
void TstEntryList::progressOnAnIngestedRowIsIgnored()
{
    EntryListModel model;
    const auto resolved = entry(QStringLiteral("abc"), QStringLiteral("标题"));
    model.sync({}, {ingested(resolved)});

    model.applyProgress(DownloadProgress{kPlatform, QStringLiteral("abc"), 8, qint64{16}, 1024.0, 1});

    QCOMPARE(roleAt(model, 0, EntryListModel::DownloadStateRole).toString(),
             EntryListModel::stateLibrary);
    QCOMPARE(roleAt(model, 0, EntryListModel::ProgressRole).toReal(), -1.0);
}

void TstEntryList::entryAtHandsBackWhatTheServiceNeeds()
{
    EntryListModel model;
    const auto resolved = entry(QStringLiteral("abc"), QStringLiteral("标题"));
    model.sync({resolved}, {});

    // 下载要的是完整条目：服务层按 sourceUrl 重新路由，行号对它没有意义。
    const auto handed = model.entryAt(0);
    QVERIFY(handed.has_value());
    QCOMPARE(handed->sourceUrl, resolved.sourceUrl);
    QCOMPARE(handed->contentId, resolved.contentId);

    QVERIFY(!model.entryAt(1).has_value());
    QVERIFY(!model.entryAt(-1).has_value());
}

void TstEntryList::tierLabelsFollowTheSpecOrder()
{
    QCOMPARE(mediaTypeLabels(), (QStringList{QStringLiteral("视频"), QStringLiteral("音频")}));
    QCOMPARE(qualityTierLabels(),
             (QStringList{QStringLiteral("原始"),
                          QStringLiteral("最高可用"),
                          QStringLiteral("4K"),
                          QStringLiteral("1080p"),
                          QStringLiteral("720p")}));
}

void TstEntryList::tierIndicesMapToCoreEnums()
{
    // 下拉的默认落点就是 TierSelection 的默认值。
    QVERIFY(tierSelection(0, 1).has_value());
    const TierSelection defaults{};
    QVERIFY(*tierSelection(0, 1) == defaults);

    // 「4K」对着 Resolution2160：显示名是叫法，枚举是翻译时要拿去比的高度上限。
    // 期望值一律先具名再比：QVERIFY 是宏，构造参数里的逗号会被当成宏分隔符。
    const TierSelection fourK{MediaType::Video, QualityTier::Resolution2160};
    QVERIFY(*tierSelection(0, 2) == fourK);
    const TierSelection audio720{MediaType::Audio, QualityTier::Resolution720};
    QVERIFY(*tierSelection(1, 4) == audio720);

    // 界面递回来的下标是唯一输入，越界不能拿它去索引枚举表。
    QVERIFY(!tierSelection(-1, 0).has_value());
    QVERIFY(!tierSelection(0, -1).has_value());
    QVERIFY(!tierSelection(2, 0).has_value());
    QVERIFY(!tierSelection(0, 5).has_value());
}

void TstEntryList::defaultIndicesPointAtTheCoreDefaults()
{
    const auto selection = tierSelection(defaultMediaTypeIndex(), defaultQualityTierIndex());
    QVERIFY(selection.has_value());
    const TierSelection defaults{};
    QVERIFY(*selection == defaults);
}

QTEST_GUILESS_MAIN(TstEntryList)

#include "tst_entrylist.moc"
