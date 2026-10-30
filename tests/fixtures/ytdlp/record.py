"""录制 yt-dlp 真实输出为 fixture。

spec 要求 fixture 来自真实后端输出的录制，测试不联网。上游变更时适配器接缝测试会变红，
那时再跑一次本脚本刷新 fixture，让测试重新对齐真实输出。

用法（需要联网、yt-dlp 在 PATH 上、ffmpeg 供合并路径使用）：

    python tests/fixtures/ytdlp/record.py <yt-dlp 可执行文件路径> [resolve,progress,playlist,channel]

第二个参数可选，缺省全部重录；只重录几份可避免其余产生无意义的差异。
下载进度 fixture 会真的下载一小段视频（限速以产生足够多的进度行），产物写进临时目录后丢弃。
playlist / channel 两份是合集解析（票 05）的 fixture，各录前三条条目。
"""

from __future__ import annotations

import json
import subprocess
import sys
import tempfile
from pathlib import Path

FIXTURE_DIR = Path(__file__).parent
RESOLVE_URL = "https://www.youtube.com/watch?v=dQw4w9WgXcQ"
RESOLVE_FIXTURE = FIXTURE_DIR / "youtube-watch-dump-json.json"
PROGRESS_FIXTURE = FIXTURE_DIR / "download-progress.log"

# 合集两份：一条播放列表 URL 与一条频道 URL。两者的差别就在 `playlist_id` 等不等于
# `channel_id`（播放列表不等、频道相等），解析器按它分「播放列表 / 频道」两个分类，
# 所以两个分支各要一份真实输出来盯。各录三条：够断言「出多条条目」与 playlist_index 递增，
# 又不至于让 fixture 的体积盖过它给的信号。
PLAYLIST_URL = "https://www.youtube.com/playlist?list=PLlaN88a7y2_qHDbY9eQbuNTAuEJUSEeuu"
CHANNEL_URL = "https://www.youtube.com/@RickAstleyYT/videos"
PLAYLIST_FIXTURE = FIXTURE_DIR / "youtube-playlist-dump-json.jsonl"
CHANNEL_FIXTURE = FIXTURE_DIR / "youtube-channel-dump-json.jsonl"
COLLECTION_ITEMS = "1-3"

# 解析用不到的字段，占录制体积的绝大部分；formats 里的 url 带时效签名，
# 每次重录都会整片变动，留着只会让 fixture 的差异没法读。
STRIPPED_TOP_LEVEL = ("automatic_captions", "subtitles", "heatmap")
STRIPPED_FORMAT_KEYS = ("url", "manifest_url")
STRIPPED_FORMAT_LISTS = ("formats", "requested_formats")

PROGRESS_TEMPLATE = (
    "download:%(progress.status)s|%(progress.downloaded_bytes)s|%(progress.total_bytes)s"
    "|%(progress.total_bytes_estimate)s|%(progress.speed)s|%(progress.eta)s"
    "|%(info.extractor)s|%(info.id)s"
)


def run(yt_dlp: str, args: list[str], **kwargs) -> subprocess.CompletedProcess:
    return subprocess.run([yt_dlp, "--no-playlist", "--no-warnings", *args],
                          check=True, text=True, encoding="utf-8", **kwargs)


def record_resolve(yt_dlp: str) -> None:
    completed = run(yt_dlp, ["--dump-json", RESOLVE_URL], stdout=subprocess.PIPE)
    info = json.loads(completed.stdout)

    for key in STRIPPED_TOP_LEVEL:
        info.pop(key, None)
    for list_key in STRIPPED_FORMAT_LISTS:
        for fmt in info.get(list_key) or []:
            for key in STRIPPED_FORMAT_KEYS:
                fmt.pop(key, None)

    RESOLVE_FIXTURE.write_text(
        # 一行一个 JSON 对象，与 --dump-json 的真实输出同形：解析器按行切，
        # fixture 排版成多行会让测试走的不是生产路径。键序也照上游原样保留。
        json.dumps(info, ensure_ascii=False) + "\n",
        encoding="utf-8", newline="\n")
    print(f"{RESOLVE_FIXTURE.name}: id={info['id']} title={info['title']!r}")


def record_collection(yt_dlp: str, url: str, fixture: Path) -> None:
    # 不带 --no-playlist：合集解析要的就是展开。--playlist-items 只截前三条，
    # 否则一个频道会把整份作品列表录进仓库。
    completed = subprocess.run(
        [yt_dlp, "--no-warnings", "--dump-json", "--playlist-items", COLLECTION_ITEMS, url],
        check=True, text=True, encoding="utf-8", stdout=subprocess.PIPE)
    infos = [json.loads(line) for line in completed.stdout.splitlines() if line.strip()]

    lines = []
    for info in infos:
        for key in STRIPPED_TOP_LEVEL:
            info.pop(key, None)
        # formats 整份删掉（不只是删 url）：解析器一个字段都不读它，而它占每条 40KB。
        # 完整形态由单视频那份 fixture 盯着，这里留着的每一字节都只是差异噪音。
        for list_key in STRIPPED_FORMAT_LISTS:
            info.pop(list_key, None)
        lines.append(json.dumps(info, ensure_ascii=False))

    fixture.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    print(f"{fixture.name}: {len(lines)} 条，playlist_id={infos[0].get('playlist_id')!r} "
          f"channel_id={infos[0].get('channel_id')!r}")


def record_progress(yt_dlp: str) -> None:
    with tempfile.TemporaryDirectory() as staging:
        completed = run(
            yt_dlp,
            ["--newline", "--no-simulate",
             "--progress-template", PROGRESS_TEMPLATE,
             "--print-to-file", "after_move:filepath", str(Path(staging) / ".result"),
             "-o", str(Path(staging) / "%(id)s.%(ext)s"),
             # 最小可用格式 + 限速：只为录到进度行的形状，不为拿到内容。
             "-f", "160+139", "--limit-rate", "400K",
             RESOLVE_URL],
            stdout=subprocess.PIPE)

    PROGRESS_FIXTURE.write_text(completed.stdout, encoding="utf-8", newline="\n")
    print(f"{PROGRESS_FIXTURE.name}: {len(completed.stdout.splitlines())} 行")


def main() -> int:
    stages = sys.argv[2] if len(sys.argv) == 3 else "resolve,progress,playlist,channel"
    known = {"resolve", "progress", "playlist", "channel"}
    wanted = [stage.strip() for stage in stages.split(",")]
    unknown = [stage for stage in wanted if stage not in known]
    if len(sys.argv) not in (2, 3) or unknown:
        print(__doc__, file=sys.stderr)
        if unknown:
            print(f"未知阶段 {unknown!r}，只认 {sorted(known)}", file=sys.stderr)
        return 2
    for stage in wanted:
        match stage:
            case "resolve":
                record_resolve(sys.argv[1])
            case "progress":
                record_progress(sys.argv[1])
            case "playlist":
                record_collection(sys.argv[1], PLAYLIST_URL, PLAYLIST_FIXTURE)
            case "channel":
                record_collection(sys.argv[1], CHANNEL_URL, CHANNEL_FIXTURE)
    return 0


if __name__ == "__main__":
    sys.exit(main())
