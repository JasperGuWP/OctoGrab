#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>

#include <QtTest>

#include <core/douyinenvironment.h>

using namespace octograb;

namespace {

QByteArray readFixture(const char *relativePath)
{
    QFile file{
        QDir{QStringLiteral(OCTOGRAB_FIXTURE_DIR)}.filePath(QString::fromUtf8(relativePath))};
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

void writeFile(const QString &path, const QByteArray &content)
{
    QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
    file.close();
}

// 在临时目录里搭一个形状正确的 douyin-downloader 仓库根。文件内容只要能被静态检查看见即可：
// 检测认的是"这些文件在不在"，不是"上游的代码写得对不对"。
struct FakeUpstream {
    QTemporaryDir directory;
    QString root;

    explicit FakeUpstream(bool withVenv = true)
    {
        QVERIFY(directory.isValid());
        root = directory.path();
        writeFile(QDir(root).filePath(QStringLiteral("run.py")), "#!/usr/bin/env python3\n");
        writeFile(QDir(root).filePath(QStringLiteral("pyproject.toml")),
                  readFixture("douyin-env/pyproject.toml"));
        writeFile(QDir(root).filePath(QStringLiteral("requirements.txt")),
                  readFixture("douyin-env/requirements.txt"));
        writeFile(QDir(root).filePath(QStringLiteral("tools/cookie_fetcher.py")),
                  "def main():\n    return 0\n");
        if (withVenv)
            writeFile(QDir(root).filePath(QStringLiteral(".venv/Scripts/python.exe")), "stub");
    }

    void addCookie()
    {
        writeFile(QDir(root).filePath(QStringLiteral("config/cookies.json")),
                  R"({"sessionid": "假 cookie"})");
    }
};

const EnvironmentCheck *findCheck(const DouyinEnvironment &environment, const QString &item)
{
    for (const EnvironmentCheck &check : environment.checks) {
        if (check.item == item)
            return &check;
    }
    return nullptr;
}

} // namespace

class TstDouyinEnvironment : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QTemporaryDir probe;
        QVERIFY2(probe.isValid(), qPrintable(probe.errorString()));
    }

    void parsesDistributionNamesFromRecordedRequirements();
    void requirementsParsingStripsExtrasCommentsAndMarkers();
    void readsUpstreamVersionFromRecordedPyproject();
    void versionFromOtherSectionIsNotTheProjectVersion();

    void unsetDirectorySaysSoInsteadOfListingMissingItems();
    void directoryWithoutRunPyIsNotAnUpstreamRoot();
    void completeDirectoryReportsUsableEnvironment();
    void missingCookieReadsAsNeverLoggedIn();
    void missingCookieFetcherDisablesTheLoginEntry();
    void loginEntryNeedsTheVenvNotJustAnyPython();
    void setupCommandsPreferUvWhenAvailable();
    void setupCommandsOnlyCoverWhatIsMissing();

    void cookieLoginScriptRunsFetcherFromUpstreamRoot();
    void preferredPythonChoosesTheVenvInsideTheDirectory();

    void probeInterpretationReportsFailureWithoutJson();
    void probeScriptRunByRealPythonProducesUsableResult();
};

// requirements.txt 里写的是发行名，探针按 importlib.metadata 查的也是发行名，
// 所以这张表不能"顺手翻译"成导入名（pyyaml → yaml）：翻译了就一个也查不到。
void TstDouyinEnvironment::parsesDistributionNamesFromRecordedRequirements()
{
    const QStringList names = parseRequirements(readFixture("douyin-env/requirements.txt"));
    QVERIFY(names.contains(QStringLiteral("aiohttp")));
    QVERIFY(names.contains(QStringLiteral("pyyaml")));
    QVERIFY(names.contains(QStringLiteral("imageio-ffmpeg")));
    QVERIFY(!names.contains(QStringLiteral("yaml")));
    // 2026-10-28 录的那份是 9 个依赖。数目写死是有意的：上游加减依赖时这条会红，
    // 那时该重录 fixture，而不是把断言放宽。
    QCOMPARE(names.size(), 9);
}

void TstDouyinEnvironment::requirementsParsingStripsExtrasCommentsAndMarkers()
{
    const QByteArray text = QStringLiteral(R"(
# 一行注释
aiohttp>=3.9.0

fastapi[standard]>=0.100
playwright>=1.40.0 ; python_version >= "3.9"
imageio-ffmpeg==0.6.0  # 行尾注释
-e git+https://example.test/x.git#egg=editable
--index-url https://example.test/simple
)")
                                .toUtf8();

    const QStringList names = parseRequirements(text);
    // 期望值先落到一个具名变量上：QCOMPARE 是宏，实参里裸着的逗号会被当成宏参数分隔符
    // （花括号挡不住，只有圆括号能挡）。
    const QStringList expected{QStringLiteral("aiohttp"),
                               QStringLiteral("fastapi"),
                               QStringLiteral("playwright"),
                               QStringLiteral("imageio-ffmpeg")};
    QCOMPARE(names, expected);
}

void TstDouyinEnvironment::readsUpstreamVersionFromRecordedPyproject()
{
    QCOMPARE(parseUpstreamVersion(readFixture("douyin-env/pyproject.toml")),
             QStringLiteral("2.0.0"));
}

// 同一份文件里 [tool.ruff] 有一行 target-version = "py38"。
// 认成它就会把版本显示成 "py38"，而且看起来还挺像真的。
void TstDouyinEnvironment::versionFromOtherSectionIsNotTheProjectVersion()
{
    const QByteArray text = QStringLiteral(R"(
[build-system]
requires = ["setuptools>=68.0"]

[tool.ruff]
target-version = "py38"
)")
                                .toUtf8();
    QVERIFY(parseUpstreamVersion(text).isEmpty());
}

void TstDouyinEnvironment::unsetDirectorySaysSoInsteadOfListingMissingItems()
{
    const DouyinEnvironment environment = detectDouyinEnvironment(QString());

    QVERIFY(!environment.summary.isEmpty());
    QVERIFY(environment.summary.contains(QStringLiteral("还没指向")));
    // 目录都没配，逐项列"run.py 缺失、依赖缺失"只是噪音：用户要做的是先指一个目录。
    QVERIFY(environment.checks.isEmpty());
    QVERIFY(environment.setupCommands.isEmpty());
    QVERIFY(!environment.canStartCookieLogin);
}

void TstDouyinEnvironment::directoryWithoutRunPyIsNotAnUpstreamRoot()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    writeFile(QDir(temporary.path()).filePath(QStringLiteral("README.md")), "不是上游");

    const DouyinEnvironment environment = detectDouyinEnvironment(temporary.path());
    QVERIFY(environment.summary.contains(QStringLiteral("不是 douyin-downloader 的仓库根")));
    QVERIFY(!environment.canStartCookieLogin);
}

void TstDouyinEnvironment::completeDirectoryReportsUsableEnvironment()
{
    FakeUpstream upstream;
    upstream.addCookie();

    const DouyinEnvironment environment = detectDouyinEnvironment(upstream.root);
    QCOMPARE(environment.upstreamVersion, QStringLiteral("2.0.0"));
    QCOMPARE(environment.pythonExecutable,
             QDir(upstream.root).filePath(QStringLiteral(".venv/Scripts/python.exe")));
    QVERIFY(environment.cookiePresent);
    QVERIFY(environment.cookieModifiedAt.isValid());
    QVERIFY(environment.canStartCookieLogin);
    QVERIFY(environment.requiredPackages.contains(QStringLiteral("pyyaml")));
    QVERIFY(environment.probePending);
    // 总述要以真句号收尾：句尾曾用 QLatin1Char('。')，多字节字符字面量截出的垃圾字节
    // 在设置窗上显示成一个方框，而手动赋 summary 的测试看不见它。
    QVERIFY(environment.summary.endsWith(QStringLiteral("。")));

    for (const QString &item : {QStringLiteral("run.py"), QStringLiteral("Python 解释器")}) {
        const EnvironmentCheck *check = findCheck(environment, item);
        QVERIFY2(check != nullptr, qPrintable(item));
        QCOMPARE(check->state, CheckState::Ok);
    }
    // 依赖那一项要等探针，静态阶段不许先说"齐了"。
    QCOMPARE(findCheck(environment, QStringLiteral("依赖"))->state, CheckState::Unknown);
    QVERIFY(environment.summary.contains(QStringLiteral("检测中")));
}

void TstDouyinEnvironment::missingCookieReadsAsNeverLoggedIn()
{
    FakeUpstream upstream;

    const DouyinEnvironment environment = detectDouyinEnvironment(upstream.root);
    QVERIFY(!environment.cookiePresent);
    // 没登录过恰恰是要用登录入口的时候，所以它得是可按的。
    QVERIFY(environment.canStartCookieLogin);
    QVERIFY(environment.summary.contains(QStringLiteral("没登录过")));
    QCOMPARE(findCheck(environment, QStringLiteral("登录态"))->state, CheckState::Missing);
}

void TstDouyinEnvironment::missingCookieFetcherDisablesTheLoginEntry()
{
    FakeUpstream upstream;
    QFile::remove(QDir(upstream.root).filePath(QStringLiteral("tools/cookie_fetcher.py")));

    const DouyinEnvironment environment = detectDouyinEnvironment(upstream.root);
    QVERIFY(!environment.canStartCookieLogin);
    QCOMPARE(findCheck(environment, QStringLiteral("登录态"))->state, CheckState::Broken);
}

// 新克隆的仓库：没有 venv、依赖一个也没装。这是命令表最长的那一种情形，
// 也是"检测到 uv 就首选 uv"这句话唯一看得出区别的地方。
// cookie_fetcher 要上游那一整套依赖，系统 Python 上没有。没有自备目录里的 venv 时
// 这颗按钮不亮：亮一颗点了必失败的按钮，比不亮更糟（spec 故事 31 要的是"一条明确的
// 修复路径"，不是一条看起来有其实没有的路）。
void TstDouyinEnvironment::loginEntryNeedsTheVenvNotJustAnyPython()
{
    FakeUpstream withoutVenv(/*withVenv=*/false);
    // 本机 PATH 上有 python，所以解释器找得到——这正是容易误判成"能登录"的那种情形。
    QVERIFY(!preferredPython(withoutVenv.root).isEmpty());

    const DouyinEnvironment environment = detectDouyinEnvironment(withoutVenv.root);
    QVERIFY(!environment.canStartCookieLogin);
    QCOMPARE(findCheck(environment, QStringLiteral("登录态"))->state, CheckState::Unknown);
}

void TstDouyinEnvironment::setupCommandsPreferUvWhenAvailable()
{
    FakeUpstream upstream(/*withVenv=*/false);
    DouyinEnvironment environment = detectDouyinEnvironment(upstream.root);

    ProbeResult result;
    result.pythonVersion = QStringLiteral("3.13.7");
    result.missingPackages = environment.requiredPackages;
    environment = applyProbeResult(environment, result);

    environment.uvAvailable = true;
    const QStringList withUv = douyinSetupCommands(environment);
    QVERIFY2(std::any_of(withUv.begin(), withUv.end(), [](const QString &line) {
                 return line.contains(QStringLiteral("uv venv"));
             }),
             qPrintable(withUv.join(QLatin1Char('\n'))));

    environment.uvAvailable = false;
    const QStringList withPip = douyinSetupCommands(environment);
    QVERIFY2(std::any_of(withPip.begin(),
                         withPip.end(),
                         [](const QString &line) {
                             return line.contains(QStringLiteral("python -m venv"));
                         }),
             qPrintable(withPip.join(QLatin1Char('\n'))));
    // 两套命令都得先进上游目录：不 cd 进去，装出来的 venv 就在别处，上游找不到它。
    QVERIFY(withUv.first().startsWith(QStringLiteral("cd /d ")));
    QVERIFY(withPip.first().startsWith(QStringLiteral("cd /d ")));
    // 顺序是要紧的：venv 还没建就 pip install，装进的是系统 Python。
    int venvStep = -1;
    int installStep = -1;
    for (int index = 0; index < withPip.size(); ++index) {
        if (withPip.at(index).contains(QStringLiteral("python -m venv")))
            venvStep = index;
        if (withPip.at(index).contains(QStringLiteral("-m pip install -r requirements.txt")))
            installStep = index;
    }
    QVERIFY(venvStep >= 0);
    QVERIFY(installStep > venvStep);
}

// "缺什么补什么"的另一半是"不缺的别写上去"：已经装好依赖的机器上再给一条
// pip install -r requirements.txt，用户就得自己判断这条要不要跑。
void TstDouyinEnvironment::setupCommandsOnlyCoverWhatIsMissing()
{
    FakeUpstream upstream;
    DouyinEnvironment environment = detectDouyinEnvironment(upstream.root);
    environment.uvAvailable = false;

    ProbeResult complete;
    complete.pythonVersion = QStringLiteral("3.13.7");
    complete.playwrightInstalled = true;
    complete.chromiumInstalled = true;
    const DouyinEnvironment done = applyProbeResult(environment, complete);
    QVERIFY(done.setupCommands.isEmpty());
    QCOMPARE(findCheck(done, QStringLiteral("依赖"))->state, CheckState::Ok);

    ProbeResult noChromium;
    noChromium.pythonVersion = QStringLiteral("3.13.7");
    noChromium.playwrightInstalled = true;
    noChromium.chromiumInstalled = false;
    const DouyinEnvironment partial = applyProbeResult(environment, noChromium);
    QCOMPARE(partial.setupCommands.size(), 2);
    QVERIFY(partial.setupCommands.first().startsWith(QStringLiteral("cd /d ")));
    QVERIFY(partial.setupCommands.last().contains(QStringLiteral("playwright install chromium")));
}

void TstDouyinEnvironment::cookieLoginScriptRunsFetcherFromUpstreamRoot()
{
    const QString script = cookieLoginBatchScript(QStringLiteral("D:/tools/douyin-downloader"),
                                                 QStringLiteral("D:/tools/douyin-downloader/"
                                                                ".venv/Scripts/python.exe"));
    // 上游按相对路径找它自己的 config/cookies.json 与模块，所以必须先切到仓库根。
    QVERIFY(script.contains(QStringLiteral("cd /d \"D:\\tools\\douyin-downloader\"")));
    // 命令是上游 README 写的那一条，不改写、不加它没有的参数。
    QVERIFY(script.contains(QStringLiteral("-m tools.cookie_fetcher --config config.yml")));
    QVERIFY(script.contains(QStringLiteral(".venv\\Scripts\\python.exe")));
    // 终端要停在结果上：登录是扫码交互，窗口一闪而过等于没给出反馈。
    QVERIFY(script.contains(QStringLiteral("pause")));
    // 上游开浏览器后阻塞在 input()：不回终端按回车就不写 cookie。这一步必须写进终端提示
    // （用户报障过"登录完没推送"）。批处理保持 ASCII（cmd 解析不了 .bat 里的 UTF-8 中文），
    // 所以这里认 ASCII 的 Enter 步骤与退出码结论。
    QVERIFY(script.contains(QStringLiteral("press Enter")));
    QVERIFY(script.contains(QStringLiteral("errorlevel")));
}

void TstDouyinEnvironment::preferredPythonChoosesTheVenvInsideTheDirectory()
{
    FakeUpstream withVenv;
    QCOMPARE(preferredPython(withVenv.root),
             QDir(withVenv.root).filePath(QStringLiteral(".venv/Scripts/python.exe")));

    FakeUpstream withoutVenv(/*withVenv=*/false);
    const QString fallback = preferredPython(withoutVenv.root);
    // 本机有没有 python 是环境事实，不是被测行为：两种答案都得是"不指向那个不存在的 venv"。
    QVERIFY(fallback != QDir(withoutVenv.root).filePath(QStringLiteral(".venv/Scripts/python.exe")));
}

void TstDouyinEnvironment::probeInterpretationReportsFailureWithoutJson()
{
    const ProbeResult crashed =
        interpretProbeOutput(QByteArray("Traceback (most recent call last):\n  ..."), true);
    QVERIFY(!crashed.error.isEmpty());

    const ProbeResult empty = interpretProbeOutput(QByteArray(), false);
    QVERIFY(!empty.error.isEmpty());
}

// 探针脚本与它的解释器要一起验：真起一个 python 跑仓库里那份脚本，输出再喂回纯函数。
// 这样"脚本里的引号写错了"会在测试里红，而不是在用户的设置窗上显示成"检测失败"。
void TstDouyinEnvironment::probeScriptRunByRealPythonProducesUsableResult()
{
    const QString python = QStandardPaths::findExecutable(QStringLiteral("python"));
    QVERIFY2(!python.isEmpty(), "本机没有 python，这条测试跑不了");

    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString scriptPath = QDir(temporary.path()).filePath(QStringLiteral("probe.py"));
    writeFile(scriptPath, probeScript().toUtf8());

    QProcess process;
    process.setProgram(python);
    process.setArguments({scriptPath,
                          QStringLiteral("aiohttp"),
                          QStringLiteral("这个包一定不存在-octograb")});
    process.setWorkingDirectory(temporary.path());
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    // 上游的输出与我们的解析都按 UTF-8；Windows 上管道默认走本地代码页（票 04 踩过）。
    environment.insert(QStringLiteral("PYTHONUTF8"), QStringLiteral("1"));
    environment.insert(QStringLiteral("PLAYWRIGHT_BROWSERS_PATH"),
                       QDir(temporary.path()).filePath(QStringLiteral("ms-playwright")));
    process.setProcessEnvironment(environment);
    process.start();
    QVERIFY(process.waitForStarted(30'000));
    QVERIFY(process.waitForFinished(60'000));

    const ProbeResult result =
        interpretProbeOutput(process.readAllStandardOutput() + process.readAllStandardError(),
                             process.exitStatus() != QProcess::NormalExit
                                 || process.exitCode() != 0);
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QVERIFY(!result.pythonVersion.isEmpty());
    QVERIFY(result.missingPackages.contains(QStringLiteral("这个包一定不存在-octograb")));
    // 这台机器上 aiohttp 装没装是环境事实，不断言；断言的是它没被误判成缺失以外的东西。
    QVERIFY(!result.chromiumInstalled);
    QVERIFY(result.chromiumDirectory.endsWith(QStringLiteral("ms-playwright")));
}

QTEST_GUILESS_MAIN(TstDouyinEnvironment)

#include "tst_douyinenvironment.moc"
