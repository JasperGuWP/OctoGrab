#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

class QProcess;

namespace octograb {

// douyin-downloader 自备目录的环境检测（ADR-0003 的用户自备那一半）。
//
// OctoGrab 只检测与给指引，不代跑安装：替用户维护一个 Python 环境等于把上游的依赖变动
// 变成自己的运维负担，那正是 ADR-0003 拒绝嵌入式 Python 的理由。所以这里的产物是
// 「缺什么」加「照着敲就能补上的命令」，不是一个安装按钮。

// 一项检测的结论。取值就是状态卡上要区分的几种颜色：
// Ok 走 success，Missing/Broken 走 severe（ui.md：环境检测缺项用 severe），Unknown 走 fg.muted。
enum class CheckState {
    Ok,
    Missing,
    Broken,
    Unknown,
};

struct EnvironmentCheck {
    // 稳定的键。界面与"缺什么"的判断都按它走，不按显示名——显示名一改，
    // 认它的代码就静默失灵。
    QString key;
    QString item;
    CheckState state = CheckState::Unknown;
    // 具体是什么 / 缺什么。没有就空——界面按"缺字段整段省略"处理，不显示"未知"。
    QString detail;
};

// 检测项的键。它们是 DouyinEnvironment 与界面之间的契约，别当字符串字面量散着写。
namespace checks {
inline const QString kEntryPoint = QStringLiteral("entryPoint");
inline const QString kInterpreter = QStringLiteral("interpreter");
inline const QString kDependencies = QStringLiteral("dependencies");
inline const QString kBrowserFallback = QStringLiteral("browser");
inline const QString kLogin = QStringLiteral("login");
} // namespace checks

// 运行时探针的结论。探针是一段 python（见 probeScript），打印一行 JSON；
// 解释它的是纯函数，所以本机不装上游也测得到。
struct ProbeResult {
    QString pythonVersion;
    // requirements.txt 里列的、但这个解释器装不上的发行名。
    QStringList missingPackages;
    // playwright 是上游的可选 extra（browser），不在 requirements.txt 里，
    // 但抖音风控当前只有 Playwright 兜底那条路可能过得去，所以单独查。
    bool playwrightInstalled = false;
    bool chromiumInstalled = false;
    QString chromiumDirectory;
    // 探针自己没跑起来（解释器坏了、目录不对）时的原因。有值时上面几项都不作数。
    QString error;
};

// 缺什么。它驱动 douyinSetupCommands，也是"缺什么补什么"这句话在数据上的形状：
// 命令表是从这几个布尔值排出来的，不是从检测项的文字里反推的。
struct MissingParts {
    // 自备目录里没有 .venv。PATH 上有 python 不算数——把上游那九个依赖装进系统 Python
    // 正是 ADR-0003 要避开的形态，所以它仍然是缺失项。
    bool venv = false;
    bool dependencies = false;
    bool playwright = false;
    bool chromium = false;
};

struct DouyinEnvironment {
    QString directory;
    // 一句总述，状态卡上最显眼那一行。它说的是"能不能用"，不是"缺几项"。
    QString summary;
    QList<EnvironmentCheck> checks;
    // 缺失项对应的可复制命令，按敲的顺序排。什么都不缺就是空表。
    // 检测到 uv 时首选 uv（建 venv 与装依赖都比 pip 快一个量级，且不碰系统 Python），
    // 没有 uv 才退回 python -m venv。
    QStringList setupCommands;
    MissingParts missing;
    // 会用来跑上游的那个解释器。找不到就空。
    QString pythonExecutable;
    // 机器上有没有 uv。它决定给出的命令是哪一套，所以是报告的一部分而不是临时判断。
    bool uvAvailable = false;
    // 从上游 pyproject.toml 读的它自己的版本号；读不到就空（那时卡上省掉版本这一段）。
    QString upstreamVersion;
    // 上游 requirements.txt 里列的发行名。探针按这张表查依赖，两边不可能跑偏。
    QStringList requiredPackages;
    // 登录态。上游按相对路径找它自己目录下的 config/cookies.json，而适配器把工作目录设成
    // 自备目录，所以那棵树里有没有这个文件 = 有没有登录过。
    bool cookiePresent = false;
    QDateTime cookieModifiedAt;
    // cookie 文件在不代表它还有效——有效期只有跑一次才知道。所以这里只说"有没有登录过"，
    // 过期是靠失败原因把用户指回登录入口的（spec 故事 32）。
    bool canStartCookieLogin = false;
    // 探针还没回来时，依赖与 chromium 那两项是 Unknown，这个标志为真。
    bool probePending = false;
};

// ---- 纯函数：不起进程，所以能同步跑、也能拿录制的输出测 ----

// requirements.txt → 发行名。剥掉注释、空行、extras、版本约束与环境标记：
// 名字是 `importlib.metadata` 认的那个（pyyaml 而不是 yaml），所以不必维护一张
// "发行名 → 导入名"的映射表。
QStringList parseRequirements(const QByteArray &requirementsText);

// pyproject.toml 里 [project] 段的 version。上游把版本号写在那里，没有别的可问的地方
// （run.py 不带 --version）。读不到返回空串。
QString parseUpstreamVersion(const QByteArray &pyprojectText);

// 探针脚本。它读 argv 里的发行名，逐个问 importlib.metadata，再顺手看一眼
// Playwright 的浏览器目录在不在。脚本进仓库而不是在运行时拼字符串：拼出来的 python
// 一旦有引号问题，界面上只会看到"检测失败"，查不出是哪儿错了。
QString probeScript();

// 探针输出 → 结论。输出里认不出一行 JSON 就是探针没跑成，error 里给一句可读的。
ProbeResult interpretProbeOutput(const QByteArray &output, bool processFailed);

// 静态部分：只看文件系统。目录没配、或配的不是上游仓库根时，summary 直接说清，
// 检测项里不堆一串没意义的"缺失"。
DouyinEnvironment detectDouyinEnvironment(const QString &directory);

// 把探针结论并进静态报告：依赖与 chromium 那两项落地，缺什么就补什么命令。
DouyinEnvironment applyProbeResult(DouyinEnvironment environment, const ProbeResult &result);

// 按报告里"缺什么"排出要敲的命令，按顺序。什么都不缺就是空表——给一串已经做过的步骤
// 等于让用户自己判断哪几步是多余的。
// 单独成函数是因为它只依赖报告的字段：测试里改一个字段就能看到命令表怎么变，
// 不必为了造"没有 uv 的机器"去动 PATH。
QStringList douyinSetupCommands(const DouyinEnvironment &environment);

// cookie 登录子流程要在一个可见终端窗口里跑（票面）。窗口里跑的就是这段批处理：
// 切到自备目录、跑上游的 cookie 获取工具、结束后停住让用户看见结果再自己关。
QString cookieLoginBatchScript(const QString &douyinDirectory, const QString &pythonExecutable);

// 拉起那个终端窗口。返回空串即已经拉起来了，否则是一句可直接显示的原因。
// 它不等登录结束：登录是扫码交互，什么时候完只有人知道，所以完成后由用户点「重新检测」。
QString startCookieLogin(const QString &douyinDirectory, const QString &pythonExecutable);

// 跑上游该用哪个解释器：自备目录里的 venv 优先，其次 PATH 上的 python。
// 适配器与检测器共用这一个判断，两边才不会一个说能用、另一个跑不起来。
QString preferredPython(const QString &douyinDirectory);

// ---- 探针的执行者 ----

// 起一次探针进程。它是一次性的：跑完就发结论，不常驻、不轮询。
class DouyinEnvironmentProbe : public QObject
{
    Q_OBJECT
public:
    explicit DouyinEnvironmentProbe(QObject *parent = nullptr);

    // 解释器为空就直接报失败，不起进程——起一个空程序名只会得到一句看不懂的 Qt 错误。
    void run(const QString &pythonExecutable,
             const QString &workingDirectory,
             const QStringList &requiredPackages);
    bool isRunning() const;

signals:
    void finished(const octograb::ProbeResult &result);

private:
    QProcess *m_process = nullptr;
};

} // namespace octograb

Q_DECLARE_METATYPE(octograb::ProbeResult)
