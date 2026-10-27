"""顶替 douyin-downloader 的假上游，只给 tst_douyinadapter 用。

它照真上游两个要命的形态演（2026-10-27 读 jiji262/douyin-downloader 源码核实）：

1. 单条失败时**退出码仍然是 0**，只往 stdout 打一行原因——所以适配器不能靠退出码判成败；
2. 产物落在配置文件 ``path`` 指的目录下面，还按上游自己的模板套层级、按模板命名。

链接里带 ``blocked`` 就演风控命中：不写产物、打印上游 ``core/item_reasons.py`` 里那句
特征文案、退出 0。
"""

import sys
from pathlib import Path


def read_config(config_path):
    """只挑我们用得着的两个键，不引入 pyyaml——假上游不该比真上游更难装。"""
    url = ""
    path = ""
    for line in Path(config_path).read_text(encoding="utf-8").splitlines():
        stripped = line.strip()
        if stripped.startswith("- '"):
            url = stripped[3:-1]
        elif stripped.startswith("path: '"):
            path = stripped[7:-1]
    return url, path


def main(argv):
    url, path = read_config(argv[argv.index("-c") + 1])

    if "blocked" in url:
        print("抖音未返回作品详情（可能触发了风控验证，或作品已删除 / 不可见）")
        return 0

    # 套一层作者目录与模式目录：真上游默认就是这么落的（folderstyle / group_by_mode），
    # 适配器得递归找，不能只看 path 底下第一层。
    out_dir = Path(path) / "抖音作者" / "video"
    out_dir.mkdir(parents=True, exist_ok=True)

    stem = "20261027_抖音作品_7412345678901234567"
    (out_dir / f"{stem}.mp4").write_bytes(b"fake douyin media bytes")
    # 附件开关要是没关住，上游会多落这些。它们不是产物，适配器认错了就会把一张封面图入库当视频。
    (out_dir / f"{stem}.jpg").write_bytes(b"fake cover bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
