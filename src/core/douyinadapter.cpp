#include <core/douyinadapter.h>

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>

#include <core/douyinoutput.h>
#include <core/platform.h>

namespace octograb {

namespace {

// 设置页是这两个目录的唯一编辑处，所以原因里指的是设置页而不是环境变量名：
// 环境变量还在（OCTOGRAB_DOUYIN），但它是覆盖用的，不该出现在给用户看的那一句里。
const QString kReasonNoDirectory =
    QStringLiteral("还没指向 douyin-downloader 目录。到设置页选一个它的仓库根目录。");
const QString kReasonNotStarted = QStringLiteral("douyin-downloader 没能启动。"
                                                 "到设置页看它的状态卡缺什么，补齐再试一次。");
const QString kReasonStagingFailed = QStringLiteral("临时区建不出来。清一清磁盘再试一次。");
const QString kConfigFileName = QStringLiteral("config.yml");

// 只认视频扩展名。附件开关在生成的配置里都关了，但上游换个版本就可能多落几个 .json / .jpg，
// 那些不是产物，认错了会把一张封面图入库当视频。
bool isProductFile(const QString &filePath)
{
    const QString suffix = QFileInfo(filePath).suffix().toLower();
    return suffix == QLatin1StringView{"mp4"} || suffix == QLatin1StringView{"mov"}
           || suffix == QLatin1StringView{"mkv"} || suffix == QLatin1StringView{"webm"}
           || suffix == QLatin1StringView{"m4v"} || suffix == QLatin1StringView{"flv"}
           || suffix == QLatin1StringView{"avi"};
}

// 上游按它自己的 filename_template 与目录层级落文件，我们不替它决定名字，
// 所以认产物的办法是「跑完之后这个目录里有哪些视频」。多于一个时取最新的：
// 目录每次跑之前都清空过，剩下的都是这一次的，最新的那个就是它最后写完的。
QString findProductFile(const QString &runDirectory)
{
    QString newest;
    QDateTime newestModified;

    QDirIterator iterator(runDirectory, QDir::Files, QDirIterator::Subdirectories);
    while (iterator.hasNext()) {
        const QString path = iterator.next();
        if (!isProductFile(path))
            continue;

        const QFileInfo info(path);
        if (newest.isEmpty() || info.lastModified() > newestModified) {
            newest = path;
            newestModified = info.lastModified();
        }
    }
    return newest;
}

// 内容 ID 是后端解析出来的，不是我们自己造的，所以拿它拼路径之前先把字母数字以外的东西全去掉：
// 一个 "../" 就能让产物落到临时区外面。
QString runDirectoryName(const QString &contentId)
{
    QString name;
    name.reserve(contentId.size());
    for (const QChar character : contentId) {
        if (character.isLetterOrNumber() || character == QLatin1Char('-')
            || character == QLatin1Char('_'))
            name.append(character);
    }
    return QStringLiteral("douyin-") + (name.isEmpty() ? QStringLiteral("run") : name);
}

} // namespace

DouyinAdapter::DouyinAdapter(QString douyinDirectory,
                             QString pythonExecutable,
                             QString stagingDirectory,
                             QObject *parent)
    : BackendAdapter(parent),
      m_douyinDirectory(std::move(douyinDirectory)),
      m_pythonExecutable(std::move(pythonExecutable)),
      m_stagingDirectory(std::move(stagingDirectory))
{
}

BackendId DouyinAdapter::id() const
{
    return BackendId::DouyinDownloader;
}

void DouyinAdapter::setEnvironment(const QString &douyinDirectory,
                                   const QString &pythonExecutable)
{
    m_douyinDirectory = douyinDirectory;
    m_pythonExecutable = pythonExecutable;
}

const QString &DouyinAdapter::douyinDirectory() const
{
    return m_douyinDirectory;
}

bool DouyinAdapter::accepts(const QUrl &url) const
{
    return platformForUrl(url) == platforms::kDouyin;
}

bool DouyinAdapter::canResolve() const
{
    return false;
}

Provenance DouyinAdapter::provenanceFor(const QString &platform) const
{
    Q_UNUSED(platform);
    // 上游一律先挑 watermark=0 的地址：无水印是它的默认行为而不是一个开关，所以这里恒为 true。
    //
    // 已知的缺口，写明而不是藏起来：全部无水印地址都取不到时上游会退回带水印候选，而我们不看
    // 它究竟退没退，于是那种情况下徽章会说「无水印」而文件其实带水印。要如实反映得读上游落下的
    // 作品 JSON，v0.1 不做。
    return Provenance{BackendId::DouyinDownloader, true};
}

TierSupport DouyinAdapter::supportsMediaType(MediaType mediaType) const
{
    return douyin::mediaTypeSupport(mediaType);
}

TierSupport DouyinAdapter::supportsQuality(QualityTier quality) const
{
    return douyin::qualitySupport(quality);
}

void DouyinAdapter::resolve(const QUrl &url)
{
    // canResolve() 答 false，服务层不会走到这里。真被调用了也要收尾：
    // 什么都不发的话界面会永远停在「正在解析…」。
    emit resolveFailed(ResolveFailure{
        url,
        QStringLiteral("douyin-downloader 只能下载、不能只解析。改用通用后端解析这条链接。"),
    });
}

void DouyinAdapter::download(const MediaEntry &entry, const TierSelection &tier)
{
    if (m_douyinDirectory.isEmpty()) {
        emit downloadFailed(
            DownloadFailure{entry.platform, entry.contentId, kReasonNoDirectory});
        return;
    }

    // 一次下载一个自己的子目录，跑之前整个清掉：认产物靠的是「目录里出现了什么视频」，
    // 上一次留下的文件会让这一次认错人。这个目录在临时区里，是我们自己造的，清它是安全的。
    const QString runDirectory =
        QDir(m_stagingDirectory).absoluteFilePath(runDirectoryName(entry.contentId));
    QDir(runDirectory).removeRecursively();
    if (!QDir().mkpath(runDirectory)) {
        qWarning() << "临时区建不出来:" << runDirectory;
        emit downloadFailed(
            DownloadFailure{entry.platform, entry.contentId, kReasonStagingFailed});
        return;
    }

    const QString configPath = QDir(runDirectory).filePath(kConfigFileName);
    {
        QFile config(configPath);
        if (!config.open(QIODevice::WriteOnly | QIODevice::Text)) {
            qWarning() << "配置文件写不出来:" << configPath;
            emit downloadFailed(
                DownloadFailure{entry.platform, entry.contentId, kReasonStagingFailed});
            return;
        }
        config.write(douyin::configYaml(entry.sourceUrl.toString(),
                                        runDirectory,
                                        douyin::videoQualityFor(tier.quality))
                         .toUtf8());
    }

    auto *process = new QProcess(this);
    process->setProgram(m_pythonExecutable);
    process->setArguments(douyin::downloadArguments(m_douyinDirectory, configPath));
    // 工作目录设成自备目录：上游按相对路径找它自己的 config/cookies.json 与模块。
    process->setWorkingDirectory(m_douyinDirectory);

    // 上游打印的失败原因是中文，而 Python 在 Windows 上把 stdout 重定向进管道时默认按本地
    // 代码页编码（简中系统是 GBK），我们这边按 UTF-8 读就是乱码，特征串一个也匹配不上——
    // 于是每一次风控命中都会被翻译成「检查目录与依赖」那句没用的兜底话。
    // PYTHONUTF8=1 打开 Python 的 UTF-8 模式（3.7 起，上游要求 3.9+），
    // 顺带让它读我们写的那份 UTF-8 配置时也按 UTF-8 解，路径里有中文才不会被吃掉。
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("PYTHONUTF8"), QStringLiteral("1"));
    process->setProcessEnvironment(environment);

    connect(process,
            &QProcess::finished,
            this,
            [this, entry, runDirectory, process](int, QProcess::ExitStatus) {
                // 退出码不看：上游单条失败也以 0 退出。后端自己说的话只进日志与原因翻译。
                const QString backendOutput =
                    (QString::fromUtf8(process->readAllStandardOutput()) + QLatin1Char('\n')
                     + QString::fromUtf8(process->readAllStandardError()))
                        .trimmed();
                process->deleteLater();

                const QString stagedFilePath = findProductFile(runDirectory);
                if (stagedFilePath.isEmpty()) {
                    qWarning() << "douyin-downloader 没产出文件:" << entry.sourceUrl.toString()
                               << backendOutput;
                    emit downloadFailed(DownloadFailure{entry.platform,
                                                        entry.contentId,
                                                        douyin::failureReason(backendOutput)});
                    return;
                }

                emit downloadCompleted(DownloadOutcome{
                    entry.platform,
                    entry.contentId,
                    stagedFilePath,
                    provenanceFor(entry.platform),
                });
            });

    // 进程起不来时 finished 不会发（只有 errorOccurred），同样要收尾。
    connect(process,
            &QProcess::errorOccurred,
            this,
            [this, entry, process](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart)
                    return;
                qWarning() << "douyin-downloader 起不来:" << process->program()
                           << process->errorString();
                process->deleteLater();
                emit downloadFailed(
                    DownloadFailure{entry.platform, entry.contentId, kReasonNotStarted});
            });

    process->start();
}

} // namespace octograb
