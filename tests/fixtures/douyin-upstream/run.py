"""顶替 douyin-downloader 的假上游，只给 tst_douyinadapter 用。

它照真上游几个要命的形态演（2026-10-27 与 2026-11-09 读 jiji262/douyin-downloader 源码核实）：

1. 单条失败时**退出码仍然是 0**，只往 stdout 打一行原因——所以适配器不能靠退出码判成败；
2. 产物落在配置文件 ``path`` 指的目录下面，还按上游自己的模板套层级、按模板命名
   （默认 filename_template 是 ``{date}_{title}_{id}``）；
3. ``json: true`` 时每个产物旁边多一份同主名的 ``_data.json``，内容是抖音的作品详情原样
   （core/downloader_base.py:831），那是唯一能读到真标题 / 作者 / 日期的地方；
4. 作者主页链接是批量形状，一次 run 落下一整批；
5. 上游认这条链接已在它自己的下载历史里时，一个产物都不落、只把 core/item_reasons.py 里那句
   SKIP_* 打进「跳过 / 失败原因」表——那不是失败。

链接里的关键词决定演哪一出：``blocked`` 风控命中，``skipped`` 已在下载历史里，
``/user/`` 作者主页（三个产物），``nometa`` 不落 _data.json（元数据只能退回文件名）。
"""

import json
import sys
from pathlib import Path

# 三个作品，日期递增：入库顺序与库的「最近入库在前」都靠它才看得出来。
# create_time 是秒级时间戳，与 date 同一天（00:00 UTC）——真上游这两个值来自同一个字段。
POSTS = [
    {"date": "2026-10-01", "title": "第一条作品", "id": "7400000000000000001",
     "author": "抖音作者", "create_time": 1790812800},
    {"date": "2026-10-02", "title": "第二条_带下划线的作品", "id": "7400000000000000002",
     "author": "抖音作者", "create_time": 1790899200},
    {"date": "2026-10-03", "title": "第三条作品", "id": "7400000000000000003",
     "author": "抖音作者", "create_time": 1790985600},
]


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

    if "skipped" in url:
        print("跳过 / 失败原因")
        print("下载历史里已有该作品（已关闭文件缺失时重新下载）")
        return 0

    # 套一层作者目录与模式目录：真上游默认就是这么落的（folderstyle / group_by_mode），
    # 适配器得递归找，不能只看 path 底下第一层。
    out_dir = Path(path) / "抖音作者" / "video"
    out_dir.mkdir(parents=True, exist_ok=True)

    # 作者主页链接一次落下整批（票 17：认产物取全部，不是取最新）。
    posts = POSTS if "/user/" in url else [POSTS[0]]
    for post in posts:
        stem = "{date}_{title}_{id}".format(**post)
        (out_dir / f"{stem}.mp4").write_bytes(b"fake douyin media bytes")
        # 附件开关要是没关住，上游会多落这些。它们不是产物，适配器认错了就会把一张封面图入库当视频。
        (out_dir / f"{stem}.jpg").write_bytes(b"fake cover bytes")
        if "nometa" in url:
            continue
        # 真上游存的就是 aweme_data 本身，字段名照它原样。
        (out_dir / f"{stem}_data.json").write_text(
            json.dumps({
                "aweme_id": post["id"],
                "desc": post["title"],
                "create_time": post["create_time"],
                "author": {"nickname": post["author"]},
            }, ensure_ascii=False),
            encoding="utf-8",
        )
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
