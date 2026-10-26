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

// 音频条目：分类 tabs 要能把两种类型分开。
MediaEntry audio(const QString &contentId, const QString &title)
{
    MediaEntry result = entry(contentId, title);
    result.mediaType = MediaType::Audio;
    return result;
}

QVariant roleAt(const EntryListModel &model, int row, EntryListModel::Role role)
{
    return model.data(model.index(row), role);
}

} // namespace

// 第一屏与媒体库的 QML 面前那一层：行集合、显示文本、进度落位、档位下标翻译、分类与搜索。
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
    void categoryLabelsFollowTheFourCategories();
    void videoAndAudioCategoriesSplitTheList();
    void processedCategoryShowsOnlyLibraryRows();
    void searchMatchesTitleAndAuthorIgnoringCase();
    void searchNarrowsWithinTheCurrentCategory();
    void filterAppliesToRowsSyncedLater();
    void hiddenRowStillRecordsProgress();
    void deletedLibraryEntryDisappearsOnNextSync();
    void filterAndSearchStayCorrectAtLibraryScale();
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

// 四个分类：播放列表与频道在 v0.1 没有数据源（合集信息要等票 05 才进 sidecar），
// 没有数据源的 tab 不做——做出来就是两个永远为空的分类。
void TstEntryList::categoryLabelsFollowTheFourCategories()
{
    QCOMPARE(EntryListModel::categoryLabels(),
             (QStringList{QStringLiteral("全部"),
                          QStringLiteral("视频"),
                          QStringLiteral("音频"),
                          QStringLiteral("已处理")}));

    const auto all = EntryListModel::Category::All;
    const auto video = EntryListModel::Category::Video;
    const auto audioCategory = EntryListModel::Category::Audio;
    const auto processed = EntryListModel::Category::Processed;
    QVERIFY(EntryListModel::categoryAt(0) == all);
    QVERIFY(EntryListModel::categoryAt(1) == video);
    QVERIFY(EntryListModel::categoryAt(2) == audioCategory);
    QVERIFY(EntryListModel::categoryAt(3) == processed);

    // tab 的下标是唯一输入，越界不能拿它去索引枚举表。
    QVERIFY(!EntryListModel::categoryAt(-1).has_value());
    QVERIFY(!EntryListModel::categoryAt(4).has_value());

    QVERIFY(EntryListModel::categoryAt(EntryListModel::defaultCategoryIndex()) == all);
}

void TstEntryList::videoAndAudioCategoriesSplitTheList()
{
    EntryListModel model;
    model.sync({entry(QStringLiteral("v1"), QStringLiteral("一条视频")),
                audio(QStringLiteral("a1"), QStringLiteral("一条音频"))},
               {});
    QCOMPARE(model.rowCount(), 2);

    model.setCategory(EntryListModel::Category::Video);
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(roleAt(model, 0, EntryListModel::TitleRole).toString(),
             QStringLiteral("一条视频"));

    model.setCategory(EntryListModel::Category::Audio);
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(roleAt(model, 0, EntryListModel::TitleRole).toString(),
             QStringLiteral("一条音频"));

    model.setCategory(EntryListModel::Category::All);
    QCOMPARE(model.rowCount(), 2);
}

// 已处理 = 该内容已在媒体库里（CONTEXT.md）。解析出来还没下载的不算。
void TstEntryList::processedCategoryShowsOnlyLibraryRows()
{
    EntryListModel model;
    const auto inLibrary = entry(QStringLiteral("abc"), QStringLiteral("已入库"));
    const auto pending = entry(QStringLiteral("def"), QStringLiteral("还没下"));
    model.sync({pending}, {ingested(inLibrary)});
    QCOMPARE(model.rowCount(), 2);

    model.setCategory(EntryListModel::Category::Processed);
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(roleAt(model, 0, EntryListModel::TitleRole).toString(), inLibrary.title);
    QCOMPARE(roleAt(model, 0, EntryListModel::DownloadStateRole).toString(),
             EntryListModel::stateLibrary);
}

void TstEntryList::searchMatchesTitleAndAuthorIgnoringCase()
{
    EntryListModel model;
    auto rick = entry(QStringLiteral("abc"), QStringLiteral("Never Gonna Give You Up"));
    rick.author = QStringLiteral("Rick Astley");
    auto zoo = entry(QStringLiteral("def"), QStringLiteral("Me at the zoo"));
    zoo.author = QStringLiteral("jawed");
    model.sync({rick, zoo}, {});

    model.setSearchText(QStringLiteral("rick"));
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(roleAt(model, 0, EntryListModel::TitleRole).toString(), rick.title);

    model.setSearchText(QStringLiteral("NEVER"));
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(roleAt(model, 0, EntryListModel::TitleRole).toString(), rick.title);

    model.setSearchText(QStringLiteral("zoo"));
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(roleAt(model, 0, EntryListModel::TitleRole).toString(), zoo.title);

    model.setSearchText(QStringLiteral("查不到"));
    QCOMPARE(model.rowCount(), 0);

    // 清空搜索就全回来：搜索框里的退格要能一路退到完整列表。
    model.setSearchText(QString());
    QCOMPARE(model.rowCount(), 2);
}

// 分类与搜索是叠加的，不是二选一。
void TstEntryList::searchNarrowsWithinTheCurrentCategory()
{
    EntryListModel model;
    auto video = entry(QStringLiteral("v1"), QStringLiteral("同名词"));
    video.author = QStringLiteral("甲");
    auto sound = audio(QStringLiteral("a1"), QStringLiteral("同名词"));
    sound.author = QStringLiteral("乙");
    model.sync({video, sound}, {});

    model.setSearchText(QStringLiteral("同名词"));
    QCOMPARE(model.rowCount(), 2);

    model.setCategory(EntryListModel::Category::Audio);
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(roleAt(model, 0, EntryListModel::AuthorRole).toString(), QStringLiteral("乙"));
}

// 条件先设好、条目后到：启动时先恢复上次的 tab 与搜索词、再扫库，就是这个顺序。
void TstEntryList::filterAppliesToRowsSyncedLater()
{
    EntryListModel model;
    model.setSearchText(QStringLiteral("第二条"));

    model.sync({entry(QStringLiteral("a"), QStringLiteral("第一条")),
                entry(QStringLiteral("b"), QStringLiteral("第二条"))},
               {});

    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(roleAt(model, 0, EntryListModel::TitleRole).toString(),
             QStringLiteral("第二条"));
}

// 行被过滤掉时进度事件还在来：状态要记着（放开过滤时得是对的），
// 而且不能为看不见的行发 dataChanged——那个行号在界面上不存在。
void TstEntryList::hiddenRowStillRecordsProgress()
{
    EntryListModel model;
    model.sync({entry(QStringLiteral("keep"), QStringLiteral("留下的")),
                audio(QStringLiteral("hidden"), QStringLiteral("藏起来的"))},
               {});
    model.setCategory(EntryListModel::Category::Video);
    QCOMPARE(model.rowCount(), 1);

    const QSignalSpy changed{&model, &QAbstractItemModel::dataChanged};
    model.applyProgress(
        DownloadProgress{kPlatform, QStringLiteral("hidden"), 8, qint64{16}, 1024.0, 1});
    QCOMPARE(changed.size(), 0);

    model.setCategory(EntryListModel::Category::All);
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(roleAt(model, 1, EntryListModel::DownloadStateRole).toString(),
             EntryListModel::stateDownloading);
    QCOMPARE(roleAt(model, 1, EntryListModel::ProgressRole).toReal(), 0.5);
}

// 删除之后服务层发 libraryChanged、模型重新同步：库条目没了就得从列表里下去。
void TstEntryList::deletedLibraryEntryDisappearsOnNextSync()
{
    EntryListModel model;
    const auto inLibrary = entry(QStringLiteral("abc"), QStringLiteral("已入库"));
    model.sync({}, {ingested(inLibrary)});
    QCOMPARE(model.rowCount(), 1);

    model.sync({}, {});
    QCOMPARE(model.rowCount(), 0);
}

// 票面验收「百条规模下即时响应」：500 条上过滤与搜索的结果要是对的，
// QBENCHMARK 顺便把实测耗时打进 ctest 输出里。
void TstEntryList::filterAndSearchStayCorrectAtLibraryScale()
{
    EntryListModel model;
    QList<MediaEntry> library;
    for (int index = 0; index < 500; ++index) {
        auto item = entry(QStringLiteral("id%1").arg(index),
                          QStringLiteral("标题 %1").arg(index));
        item.author = QStringLiteral("作者 %1").arg(index % 7);
        if (index % 3 == 0)
            item.mediaType = MediaType::Audio;
        library.append(ingested(item));
    }
    model.sync({}, library);
    QCOMPARE(model.rowCount(), 500);

    QBENCHMARK {
        model.setSearchText(QStringLiteral("标题 25"));
        model.setCategory(EntryListModel::Category::Audio);
        model.setCategory(EntryListModel::Category::All);
        model.setSearchText(QString());
    }

    // 500 条里 i%3==0 的有 167 条。
    model.setCategory(EntryListModel::Category::Audio);
    QCOMPARE(model.rowCount(), 167);
    // 「标题 25」命中 标题 25 与 标题 250–259，共 11 条。
    model.setCategory(EntryListModel::Category::All);
    model.setSearchText(QStringLiteral("标题 25"));
    QCOMPARE(model.rowCount(), 11);
    // 作者 3 = i%7==3，共 71 条。
    model.setSearchText(QStringLiteral("作者 3"));
    QCOMPARE(model.rowCount(), 71);
}

QTEST_GUILESS_MAIN(TstEntryList)

#include "tst_entrylist.moc"
