#include <core/douyinenvironment.h>

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>

#include <string>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace octograb {

namespace {

// 检测项的显示名。它们在多处出现（静态检测、探针回填、测试），所以收在这里。
const QString kItemEntryPoint = QStringLiteral("run.py");
const QString kItemInterpreter = QStringLiteral("Python 解释器");
const QString kItemDependencies = QStringLiteral("依赖");
// 「兜底」在 GLOSSARY.md 里是回退的避用词，这里说的是 Playwright 那条浏览器路，
// 不是后端回退，所以显示名直接写 Playwright，不借那个词。
const QString kItemBrowserFallback = QStringLiteral("浏览器（Playwright）");
const QString kItemLogin = QStringLiteral("登录态");

QString readTextFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

void setCheck(DouyinEnvironment &environment,
              const QString &key,
              const QString &item,
              CheckState state,
              const QString &detail)
{
    for (EnvironmentCheck &check : environment.checks) {
        if (check.key != key)
            continue;
        check.state = state;
        check.detail = detail;
        return;
    }
    environment.checks.append(EnvironmentCheck{key, item, state, detail});
}

// 上游的 venv 约定位置。适配器也按这个位置找解释器，两边必须是同一个字符串。
QString venvPython(const QString &douyinDirectory)
{
    return QDir(douyinDirectory).filePath(QStringLiteral(".venv/Scripts/python.exe"));
}

QString composeSummary(const DouyinEnvironment &environment)
{
    QStringList parts;

    if (!environment.canStartCookieLogin)
        parts << QStringLiteral("登录入口用不了");
    else if (!environment.cookiePresent)
        parts << QStringLiteral("还没登录过抖音");
    else
        parts << QStringLiteral("已登录，cookie 更新于 %1")
                      .arg(environment.cookieModifiedAt.toString(QStringLiteral("yyyy-MM-dd hh:mm")));

    if (environment.probePending)
        parts << QStringLiteral("依赖正在检测中");
    else if (environment.missing.venv || environment.missing.dependencies
             || environment.missing.playwright || environment.missing.chromium)
        parts << QStringLiteral("有缺失项，照着下面的命令补");

    // 句号不能写 QLatin1Char('。')：QLatin1Char 只收单字节 Latin-1，多字节字符字面量
    // 截出来是一个垃圾字节，设置窗上显示成方框。
    return parts.join(QStringLiteral("，")) + QStringLiteral("。");
}

} // namespace

QStringList parseRequirements(const QByteArray &requirementsText)
{
    QStringList names;
    const QStringList lines = QString::fromUtf8(requirementsText).split(QLatin1Char('\n'));
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        // pip 的选项行不是一个包：-e / -r / --index-url 这些照抄进探测列表会永远"缺失"。
        if (line.startsWith(QLatin1Char('-')))
            continue;
        if (const int comment = line.indexOf(QLatin1StringView{" #"}); comment >= 0)
            line = line.left(comment).trimmed();

        // 名字止于第一个分隔符：extras 的 [、版本约束的 <>=!~、环境标记的 ;、或空白。
        int cut = line.size();
        for (const QChar separator : {QLatin1Char('['), QLatin1Char('<'), QLatin1Char('>'),
                                      QLatin1Char('='), QLatin1Char('!'), QLatin1Char('~'),
                                      QLatin1Char(';'), QLatin1Char(' ')}) {
            const int at = line.indexOf(separator);
            if (at >= 0)
                cut = qMin(cut, at);
        }
        const QString name = line.left(cut).trimmed();
        if (!name.isEmpty() && !names.contains(name))
            names.append(name);
    }
    return names;
}

QString parseUpstreamVersion(const QByteArray &pyprojectText)
{
    // 只认 [project] 段里那一行 version。文件别处也有长得像的键
    // （上游的 [tool.ruff] 里就有一行 target-version = "py38"），按正则全文搜会把它认成版本号。
    QString section;
    const QStringList lines = QString::fromUtf8(pyprojectText).split(QLatin1Char('\n'));
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
            section = line.mid(1, line.size() - 2).trimmed();
            continue;
        }
        if (section != QLatin1StringView{"project"})
            continue;

        const int equals = line.indexOf(QLatin1Char('='));
        if (equals < 0 || line.left(equals).trimmed() != QLatin1StringView{"version"})
            continue;

        QString value = line.mid(equals + 1).trimmed();
        if (const int comment = value.indexOf(QLatin1StringView{" #"}); comment >= 0)
            value = value.left(comment).trimmed();
        if (value.size() >= 2
            && ((value.startsWith(QLatin1Char('"')) && value.endsWith(QLatin1Char('"')))
                || (value.startsWith(QLatin1Char('\'')) && value.endsWith(QLatin1Char('\'')))))
            value = value.mid(1, value.size() - 2);
        return value;
    }
    return {};
}

QString probeScript()
{
    // 这段 python 原样进仓库、原样写到临时目录里跑。不在运行时拼字符串：
    // 拼出来的脚本一旦有引号问题，界面上只会看到"检测失败"，查不出是哪儿错了。
    return QStringLiteral(R"PY(
import glob
import json
import os
import sys

try:
    from importlib import metadata
except ImportError:
    metadata = None

names = list(sys.argv[1:])
missing = []
for name in names:
    if metadata is None:
        missing.append(name)
        continue
    try:
        metadata.version(name)
    except Exception:
        missing.append(name)

# playwright 是上游的可选 extra（browser），不在 requirements.txt 里，但抖音风控当前
# 只有 Playwright 兜底那条路可能过得去，所以恒查。
playwright_installed = False
if metadata is not None:
    try:
        metadata.version("playwright")
        playwright_installed = True
    except Exception:
        playwright_installed = False

# 上游硬编码 %LOCALAPPDATA%\ms-playwright，除非环境里另给了 PLAYWRIGHT_BROWSERS_PATH。
browsers = os.environ.get("PLAYWRIGHT_BROWSERS_PATH")
if not browsers:
    browsers = os.path.join(os.environ.get("LOCALAPPDATA", ""), "ms-playwright")
chromium = sorted(glob.glob(os.path.join(browsers, "chromium*")))

print(json.dumps({
    "python": "%d.%d.%d" % sys.version_info[:3],
    "missing": missing,
    "playwright": playwright_installed,
    "chromium": bool(chromium),
    "browsersPath": browsers,
}, ensure_ascii=False))
)PY");
}

ProbeResult interpretProbeOutput(const QByteArray &output, bool processFailed)
{
    ProbeResult result;

    // 探针只打印一行 JSON，但它前面可能夹着解释器自己的告警（DeprecationWarning 之类），
    // 所以从后往前找第一行像 JSON 对象的。
    const QList<QByteArray> lines = output.split('\n');
    for (auto it = lines.rbegin(); it != lines.rend(); ++it) {
        const QByteArray line = it->trimmed();
        if (!line.startsWith('{'))
            continue;

        QJsonParseError error{};
        const QJsonDocument document = QJsonDocument::fromJson(line, &error);
        if (error.error != QJsonParseError::NoError || !document.isObject())
            continue;

        const QJsonObject object = document.object();
        result.pythonVersion = object.value(QStringLiteral("python")).toString();
        const QJsonArray missing = object.value(QStringLiteral("missing")).toArray();
        for (const QJsonValue &value : missing)
            result.missingPackages.append(value.toString());
        result.playwrightInstalled = object.value(QStringLiteral("playwright")).toBool();
        result.chromiumInstalled = object.value(QStringLiteral("chromium")).toBool();
        result.chromiumDirectory = object.value(QStringLiteral("browsersPath")).toString();
        return result;
    }

    result.error = processFailed
                       ? QStringLiteral("环境探针异常退出。检查那个 Python 解释器还能不能用。")
                       : QStringLiteral("环境探针没给出结论。检查那个 Python 解释器还能不能用。");
    return result;
}

DouyinEnvironment detectDouyinEnvironment(const QString &directory)
{
    DouyinEnvironment environment;
    environment.directory = directory;

    // 目录压根不对的时候不逐项列缺失：用户要做的是先指一个目录，
    // 一串"run.py 缺失、依赖缺失"只是把那句话埋掉。
    if (directory.trimmed().isEmpty()) {
        environment.summary =
            QStringLiteral("还没指向 douyin-downloader 目录。在下面选一个它的仓库根目录。");
        return environment;
    }
    if (!QFileInfo(directory).isDir()) {
        environment.summary = QStringLiteral("这个目录不在。它可能被移动或删掉了。");
        return environment;
    }

    const QDir root(directory);
    if (!root.exists(QStringLiteral("run.py"))) {
        environment.summary =
            QStringLiteral("这个目录不是 douyin-downloader 的仓库根：里面没有 run.py。");
        return environment;
    }

    environment.upstreamVersion =
        parseUpstreamVersion(readTextFile(root.filePath(QStringLiteral("pyproject.toml"))).toUtf8());
    environment.requiredPackages =
        parseRequirements(readTextFile(root.filePath(QStringLiteral("requirements.txt"))).toUtf8());
    environment.pythonExecutable = preferredPython(directory);
    // uv 在不在决定给哪一套命令，所以它是报告的一部分，不是命令生成时的临时判断。
    environment.uvAvailable = !QStandardPaths::findExecutable(QStringLiteral("uv")).isEmpty();

    setCheck(environment, checks::kEntryPoint, kItemEntryPoint, CheckState::Ok, QStringLiteral("上游的入口脚本在"));

    // 解释器与 venv 是两件事：PATH 上有 python 不等于能用——上游那九个依赖装进系统 Python
    // 正是 ADR-0003 想避开的形态，所以没有 venv 就算缺失项，即使解释器找得到。
    const QString venv = venvPython(directory);
    environment.missing.venv = !QFileInfo::exists(venv);
    if (QFileInfo::exists(venv)) {
        setCheck(environment, checks::kInterpreter, kItemInterpreter, CheckState::Ok, venv);
    } else if (environment.pythonExecutable.isEmpty()) {
        setCheck(environment,
                          checks::kInterpreter,
                          kItemInterpreter,
                 CheckState::Broken,
                 QStringLiteral("自备目录里没有 .venv，PATH 上也没有 python"));
    } else {
        setCheck(environment,
                          checks::kInterpreter,
                          kItemInterpreter,
                 CheckState::Missing,
                 QStringLiteral("没有 .venv，现在会用系统 Python（%1）").arg(
                     environment.pythonExecutable));
    }

    // 依赖与浏览器兜底要问解释器一句才知道，静态阶段一律 Unknown：
    // 先说"齐了"再改口，比多等半秒更糟。
    environment.probePending = !environment.pythonExecutable.isEmpty()
                               && !environment.requiredPackages.isEmpty();
    if (environment.probePending) {
        setCheck(environment, checks::kDependencies, kItemDependencies, CheckState::Unknown,
                 QStringLiteral("正在问解释器"));
        setCheck(environment, checks::kBrowserFallback, kItemBrowserFallback, CheckState::Unknown,
                 QStringLiteral("正在问解释器"));
    } else {
        const QString why = environment.pythonExecutable.isEmpty()
                                ? QStringLiteral("找不到 Python，问不了依赖装齐没有")
                                : QStringLiteral("读不到 requirements.txt，没法判断依赖装齐没有");
        environment.missing.dependencies = true;
        setCheck(environment, checks::kDependencies, kItemDependencies, CheckState::Broken, why);
        setCheck(environment, checks::kBrowserFallback, kItemBrowserFallback, CheckState::Unknown, QString());
    }

    // 登录态。上游按相对路径找它自己目录下的 config/cookies.json，而适配器把工作目录设成
    // 自备目录，所以那棵树里有没有这个文件 = 有没有登录过。
    const QFileInfo cookie(root.filePath(QStringLiteral("config/cookies.json")));
    environment.cookiePresent = cookie.exists();
    environment.cookieModifiedAt = cookie.lastModified();
    const bool fetcherAvailable = root.exists(QStringLiteral("tools/cookie_fetcher.py"));
    // 登录入口要能真跑起来才算"能登录"：cookie_fetcher 要上游那一整套依赖，
    // 系统 Python 上没有，所以没有自备目录里的 venv 时这颗按钮不亮——
    // 亮一颗点了必失败的按钮，比不亮更糟（spec 故事 31 要的是"一条明确的修复路径"）。
    environment.canStartCookieLogin = fetcherAvailable && QFileInfo::exists(venv);

    if (!fetcherAvailable) {
        setCheck(environment,
                          checks::kLogin,
                          kItemLogin,
                 CheckState::Broken,
                 QStringLiteral("上游目录里没有 tools/cookie_fetcher.py，登录入口用不了"));
    } else if (!environment.pythonExecutable.isEmpty() && environment.pythonExecutable != venv) {
        setCheck(environment,
                          checks::kLogin,
                          kItemLogin,
                 CheckState::Unknown,
                 QStringLiteral("要等 venv 建好才能登录"));
    } else if (!environment.cookiePresent) {
        setCheck(environment,
                          checks::kLogin,
                          kItemLogin,
                 CheckState::Missing,
                 QStringLiteral("没登录过。点下面的「登录 / 刷新 cookie」"));
    } else {
        setCheck(environment,
                          checks::kLogin,
                          kItemLogin,
                 CheckState::Ok,
                 QStringLiteral("cookie 更新于 %1")
                     .arg(environment.cookieModifiedAt.toString(QStringLiteral("yyyy-MM-dd hh:mm"))));
    }

    environment.summary = composeSummary(environment);
    return environment;
}

DouyinEnvironment applyProbeResult(DouyinEnvironment environment, const ProbeResult &result)
{
    environment.probePending = false;

    if (!result.error.isEmpty()) {
        environment.missing.dependencies = true;
        setCheck(environment, checks::kDependencies, kItemDependencies, CheckState::Broken, result.error);
        setCheck(environment, checks::kBrowserFallback, kItemBrowserFallback, CheckState::Unknown, QString());
        environment.setupCommands = douyinSetupCommands(environment);
        environment.summary = composeSummary(environment);
        return environment;
    }

    if (result.missingPackages.isEmpty()) {
        environment.missing.dependencies = false;
        setCheck(environment,
                          checks::kDependencies,
                          kItemDependencies,
                 CheckState::Ok,
                 QStringLiteral("requirements.txt 上的 %1 个都装齐了")
                     .arg(environment.requiredPackages.size()));
    } else {
        environment.missing.dependencies = true;
        setCheck(environment,
                          checks::kDependencies,
                          kItemDependencies,
                 CheckState::Missing,
                 QStringLiteral("缺 %1").arg(result.missingPackages.join(QStringLiteral("、"))));
    }

    environment.missing.playwright = !result.playwrightInstalled;
    environment.missing.chromium = !result.chromiumInstalled;
    if (!result.playwrightInstalled) {
        setCheck(environment,
                          checks::kBrowserFallback,
                          kItemBrowserFallback,
                 CheckState::Missing,
                 QStringLiteral("playwright 没装。上游只有它能试抖音风控那条兜底路"));
    } else if (!result.chromiumInstalled) {
        setCheck(environment,
                          checks::kBrowserFallback,
                          kItemBrowserFallback,
                 CheckState::Missing,
                 QStringLiteral("playwright 的 chromium 还没下载到 %1").arg(
                     result.chromiumDirectory));
    } else {
        setCheck(environment, checks::kBrowserFallback, kItemBrowserFallback, CheckState::Ok, result.chromiumDirectory);
    }

    environment.setupCommands = douyinSetupCommands(environment);
    environment.summary = composeSummary(environment);
    return environment;
}

QStringList douyinSetupCommands(const DouyinEnvironment &environment)
{
    const MissingParts &missing = environment.missing;
    if (!missing.venv && !missing.dependencies && !missing.playwright && !missing.chromium)
        return {};

    // 命令是给人在终端里敲的，所以用 Windows 的原生分隔符与 cmd 的写法。
    const QDir root(environment.directory);
    // 装完 playwright 之后要下载 chromium；playwright 的 CLI 就在 venv 里。
    const QString venvPythonPath =
        QDir::toNativeSeparators(root.filePath(QStringLiteral(".venv/Scripts/python.exe")));

    QStringList commands{QStringLiteral("cd /d \"%1\"")
                             .arg(QDir::toNativeSeparators(root.absolutePath()))};

    if (environment.uvAvailable) {
        if (missing.venv)
            commands << QStringLiteral("uv venv");
        // uv pip 认当前目录下的 .venv，所以不必再指定解释器。
        if (missing.dependencies)
            commands << QStringLiteral("uv pip install -r requirements.txt");
        if (missing.playwright)
            commands << QStringLiteral("uv pip install playwright");
        if (missing.chromium)
            commands << QStringLiteral("uv run playwright install chromium");
        return commands;
    }

    if (missing.venv)
        commands << QStringLiteral("python -m venv .venv");
    if (missing.dependencies)
        commands << QStringLiteral("\"%1\" -m pip install -r requirements.txt").arg(venvPythonPath);
    if (missing.playwright)
        commands << QStringLiteral("\"%1\" -m pip install playwright").arg(venvPythonPath);
    if (missing.chromium)
        commands << QStringLiteral("\"%1\" -m playwright install chromium").arg(venvPythonPath);
    return commands;
}

QString cookieLoginBatchScript(const QString &douyinDirectory, const QString &pythonExecutable)
{
    // 上游按相对路径找它自己的 config/cookies.json 与模块，所以第一件事是切到仓库根。
    //
    // 全文保持 ASCII：cmd.exe 按 OEM 代码页解析 .bat，UTF-8 中文行即使先 chcp 65001 也会被
    // 它按错行边界、把半句中文当命令执行（实测）。中文的分步说明改由设置窗那句通知给
    // （appsession.startDouyinCookieLogin），终端里只留 ASCII 的硬步骤。
    //
    // 上游的 cookie_fetcher 开浏览器后阻塞在 input()：登录完必须回这个终端按一次回车才写
    // cookie，所以把 Enter 写进步骤，并在上游退出后按退出码给一句结论，别让用户猜。
    return QStringLiteral("@echo off\r\n"
                          "title OctoGrab - douyin-downloader cookie\r\n"
                          "cd /d \"%1\"\r\n"
                          "echo OctoGrab: launching douyin-downloader cookie login.\r\n"
                          "echo   1) Log in / scan in the browser window that opens.\r\n"
                          "echo   2) Once the homepage shows you are logged in, come back HERE and press Enter.\r\n"
                          "echo   3) Wait for the Saved ... cookies line, then close this window.\r\n"
                          "echo Without that Enter the cookie is NOT written; closing early loses the login.\r\n"
                          "echo.\r\n"
                          "\"%2\" -m tools.cookie_fetcher --config config.yml\r\n"
                          "echo.\r\n"
                          "if errorlevel 1 (\r\n"
                          "    echo [OctoGrab] cookie NOT saved: read the error above; keep the browser on the logged-in page, then press Enter here.\r\n"
                          ") else (\r\n"
                          "    echo [OctoGrab] cookie written to config/cookies.json. Back in OctoGrab, click re-check.\r\n"
                          ")\r\n"
                          "pause\r\n")
        .arg(QDir::toNativeSeparators(QDir(douyinDirectory).absolutePath()),
             QDir::toNativeSeparators(QFileInfo(pythonExecutable).absoluteFilePath()));
}

QString preferredPython(const QString &douyinDirectory)
{
    if (!douyinDirectory.isEmpty()) {
        const QString venv = venvPython(douyinDirectory);
        if (QFileInfo::exists(venv))
            return venv;
    }
    return QStandardPaths::findExecutable(QStringLiteral("python"));
}

QString startCookieLogin(const QString &douyinDirectory, const QString &pythonExecutable)
{
    if (douyinDirectory.isEmpty() || pythonExecutable.isEmpty())
        return QStringLiteral("登录入口现在用不了。先把 douyin-downloader 的目录与 Python 环境补上。");

    // 批处理写到临时目录，不写进用户自备目录：那棵树对 OctoGrab 是只读的，
    // 往里丢文件等于替用户改他的仓库。
    const QString scriptPath =
        QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
            .filePath(QStringLiteral("octograb-douyin-login.bat"));
    QFile script(scriptPath);
    if (!script.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qWarning() << "登录脚本写不出来:" << scriptPath << script.errorString();
        return QStringLiteral("登录脚本写不出来。看看临时目录还能不能写。");
    }
    script.write(cookieLoginBatchScript(douyinDirectory, pythonExecutable).toUtf8());
    script.close();

#ifdef Q_OS_WIN
    // QProcess 会把子进程的标准句柄换成它自己的管道（STARTF_USESTDHANDLES）。即使再加
    // CREATE_NEW_CONSOLE，新控制台也收不到一行输出、键盘也送不进上游阻塞着的 input()：
    // 终端一片空白、回车永远等不到，cookie 就永远不写——正是"登录完没推送"的报障症状。
    // 所以这里不走 QProcess：直接 CreateProcess 且不设 STARTF_USESTDHANDLES，让 cmd 与
    // python 的标准句柄就是新控制台本身——看得见提示、按得动回车。
    const QString systemRoot =
        qEnvironmentVariable("SystemRoot", QStringLiteral("C:\\Windows"));
    const QString cmdPath =
        QDir(systemRoot).filePath(QStringLiteral("System32\\cmd.exe"));
    STARTUPINFOW startupInfo{};
    startupInfo.cb = sizeof(startupInfo);
    PROCESS_INFORMATION processInfo{};
    std::wstring commandLine =
        QStringLiteral("\"%1\" /c \"%2\"")
            .arg(QDir::toNativeSeparators(cmdPath), QDir::toNativeSeparators(scriptPath))
            .toStdWString();
    if (!CreateProcessW(nullptr,
                        commandLine.data(),
                        nullptr,
                        nullptr,
                        FALSE,
                        CREATE_NEW_CONSOLE,
                        nullptr,
                        nullptr,
                        &startupInfo,
                        &processInfo)) {
        qWarning() << "登录终端起不来:" << GetLastError();
        return QStringLiteral("登录终端起不来。手动在 %1 里跑一次 cookie 登录。")
            .arg(QDir::toNativeSeparators(douyinDirectory));
    }
    // 窗口关掉之前这个进程一直活着，但我们不等它：登录是人的节奏，句柄交还系统即可。
    CloseHandle(processInfo.hThread);
    CloseHandle(processInfo.hProcess);
    return {};
#else
    auto *process = new QProcess;
    process->setProgram(QStringLiteral("cmd.exe"));
    process->setArguments({QStringLiteral("/c"), QDir::toNativeSeparators(scriptPath)});

    // 窗口关掉之前这个进程一直活着，所以不能在启动后立刻删它；
    // 也不挂在任何对象下——它比设置窗活得久。
    QObject::connect(process,
                     &QProcess::finished,
                     process,
                     [process](int, QProcess::ExitStatus) { process->deleteLater(); });
    QObject::connect(process, &QProcess::errorOccurred, process, [process](QProcess::ProcessError) {
        process->deleteLater();
    });

    process->start();
    if (!process->waitForStarted(10'000)) {
        const QString reason = process->errorString();
        process->deleteLater();
        qWarning() << "登录终端起不来:" << reason;
        return QStringLiteral("登录终端起不来。手动在 %1 里跑一次 cookie 登录。")
            .arg(QDir::toNativeSeparators(douyinDirectory));
    }
    return {};
#endif
}

DouyinEnvironmentProbe::DouyinEnvironmentProbe(QObject *parent)
    : QObject(parent)
{
}

bool DouyinEnvironmentProbe::isRunning() const
{
    return m_process != nullptr;
}

void DouyinEnvironmentProbe::run(const QString &pythonExecutable,
                                 const QString &workingDirectory,
                                 const QStringList &requiredPackages)
{
    if (m_process)
        return;

    ProbeResult early;
    if (pythonExecutable.isEmpty()) {
        early.error = QStringLiteral("没有可用的 Python 解释器。先照下面的命令建一个 venv。");
        emit finished(early);
        return;
    }

    // 脚本落到临时目录：往用户自备目录里写文件是越界的（那棵树对 OctoGrab 是只读的）。
    const QString scriptPath =
        QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
            .filePath(QStringLiteral("octograb-douyin-probe.py"));
    {
        QFile script(scriptPath);
        if (!script.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            early.error = QStringLiteral("探针脚本写不出来。看看临时目录还能不能写。");
            emit finished(early);
            return;
        }
        script.write(probeScript().toUtf8());
    }

    m_process = new QProcess(this);
    m_process->setProgram(pythonExecutable);
    QStringList arguments{scriptPath};
    arguments += requiredPackages;
    m_process->setArguments(arguments);
    m_process->setWorkingDirectory(workingDirectory);

    // 探针打印的是 JSON，里面有中文包名时按本地代码页编码就会读成乱码（票 04 踩过同一个坑）。
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("PYTHONUTF8"), QStringLiteral("1"));
    environment.insert(QStringLiteral("PYTHONIOENCODING"), QStringLiteral("utf-8"));
    // 上游把浏览器硬编码在 %LOCALAPPDATA%\ms-playwright。不让探针自己读 LOCALAPPDATA 拼：
    // 那个环境变量在某些启动方式下不在进程环境里（自动化拉起时实测缺失），拼出来就是
    // "\ms-playwright"，于是明明装好的 chromium 会被报成没装。这里用 QStandardPaths 算出
    // 同一条路径显式递进去；用户自己设过 PLAYWRIGHT_BROWSERS_PATH 时不覆盖。
    if (!environment.contains(QStringLiteral("PLAYWRIGHT_BROWSERS_PATH"))) {
        environment.insert(
            QStringLiteral("PLAYWRIGHT_BROWSERS_PATH"),
            QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation))
                .filePath(QStringLiteral("ms-playwright")));
    }
    m_process->setProcessEnvironment(environment);

    connect(m_process,
            &QProcess::finished,
            this,
            [this](int exitCode, QProcess::ExitStatus exitStatus) {
                const QByteArray output = m_process->readAllStandardOutput()
                                          + m_process->readAllStandardError();
                const bool failed =
                    exitStatus != QProcess::NormalExit || exitCode != 0;
                m_process->deleteLater();
                m_process = nullptr;
                emit finished(interpretProbeOutput(output, failed));
            });

    connect(m_process,
            &QProcess::errorOccurred,
            this,
            [this](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart)
                    return;
                qWarning() << "环境探针起不来:" << m_process->program() << m_process->errorString();
                m_process->deleteLater();
                m_process = nullptr;
                ProbeResult result;
                result.error =
                    QStringLiteral("环境探针起不来。检查那个 Python 解释器还在不在。");
                emit finished(result);
            });

    m_process->start();
}

} // namespace octograb
