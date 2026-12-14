"""OctoGrab 单条抖音视频的访客播放分段合并。由适配器在独立临时目录中启动。"""
import json
import re
import struct
import subprocess
import sys
import time
from pathlib import Path
from urllib.parse import urlsplit


class Failed(Exception):
    pass


def report(**fields):
    print(json.dumps(fields), flush=True)


def segment_index(data, total, duration):
    """只接收带平面 sidx 的独立 fMP4 轨。尾部可选的随机访问索引无需播放。"""
    if data[4:8] != b"ftyp" or any(key in data for key in (b"pssh", b"encv", b"enca")):
        return None
    pos = 0
    while pos + 8 <= len(data):
        size, kind = struct.unpack_from(">I4s", data, pos)
        end = pos + size
        if size < 8 or end > len(data):
            return None
        if kind == b"sidx":
            if size < 32 or data[pos + 8] not in (0, 1):
                return None
            scale = struct.unpack_from(">I", data, pos + 16)[0]
            start = pos + (40 if data[pos + 8] else 32)
            # first_offset 必须为 0，首个媒体分段紧接索引。
            offset_width = 8 if data[pos + 8] else 4
            if not scale or start > end or any(data[start - 4 - offset_width:start - 4]):
                return None
            count = struct.unpack_from(">H", data, start - 2)[0]
            if not count or start + 12 * count != end:
                return None
            offset = end
            ticks = 0
            for i in range(count):
                length, delta = struct.unpack_from(">II", data, start + 12 * i)
                if length < 16 or length >= 2**31 or not delta:
                    return None
                ticks += delta
                offset += length
            if offset > total or abs(ticks / scale - duration) > 0.75:
                return None
            return offset
        pos = end
    return None


class Track:
    """按字节位置写到磁盘。覆盖区间合并后才计进度，重复包不重复计数。"""
    def __init__(self, path):
        self.path = path
        self.ranges = []
        self.required = None

    def put(self, start, data):
        end = start + len(data)
        with self.path.open("r+b" if self.ranges else "w+b") as f:
            for left, right in self.ranges:
                a, b = max(left, start), min(right, end)
                if a < b:
                    f.seek(a)
                    if f.read(b - a) != data[a-start:b-start]:
                        raise Failed("播放版本发生变化，分段内容不一致。请重试。")
            f.seek(start)
            f.write(data)
        merged = []
        for a, b in sorted(self.ranges + [[start, end]]):
            if merged and a <= merged[-1][1]:
                merged[-1][1] = max(merged[-1][1], b)
            else:
                merged.append([a, b])
        self.ranges = merged

    def complete(self):
        return self.required and self.ranges and self.ranges[0][0] == 0 and self.ranges[0][1] >= self.required

    def received(self):
        return sum(b - a for a, b in self.ranges)


def resource_path(url):
    # 同一资源随 CDN 节点变化而换前缀，保留媒体对象自身的路径。
    parts = urlsplit(url).path.strip("/").split("/")
    return tuple(parts[-3:]) if len(parts) >= 5 else ()


def identify(video, url, size, etag):
    # 网页会预加载相邻作品。不能只凭大小或第一条视频响应挑轨。
    for variant in video.get("bit_rate", []):
        addr = variant.get("play_addr") or {}
        path = resource_path(url)
        if addr.get("data_size") == size and path and any(
                resource_path(u) == path for u in addr.get("url_list", [])):
            return "video", variant
    for variant in video.get("bit_rate_audio", []):
        meta = variant.get("audio_meta") or {}
        if meta.get("size") == size and etag and etag == meta.get("file_hash"):
            return "audio", variant
    return None, None


def collect(page, aid):
    pending = []
    details = {}
    tracks = {}
    sources = {}
    variant = {}
    last_progress = time.monotonic()

    def finished(request):
        u = urlsplit(request.url)
        host = u.hostname or ""
        if (host == "www.douyin.com" and u.path.rstrip("/") == "/aweme/v1/web/aweme/detail"
                or host.endswith(".douyinvod.com")):
            pending.append(request)

    page.on("requestfinished", finished)
    page.goto("https://www.douyin.com/video/" + aid, wait_until="domcontentloaded", timeout=30000)
    started = time.monotonic()
    playing = False
    while time.monotonic() - last_progress < 45:
        page.wait_for_timeout(400)
        if not details:
            for request in pending:
                if urlsplit(request.url).hostname != "www.douyin.com":
                    continue
                response = request.response()
                if not response or response.status != 200:
                    continue
                item = response.json().get("aweme_detail") or {}
                if str(item.get("aweme_id")) != aid:
                    continue
                status = item.get("status") or {}
                if status.get("private_status") != 0 or status.get("is_delete") or item.get("images"):
                    raise Failed("仅支持公开可播放的单条视频。")
                details = item
                duration = int(item.get("duration") or 0) / 1000
                if duration <= 0:
                    raise Failed("无法确认视频时长。")
                break
            if not details:
                if time.monotonic() - started > 20:
                    raise Failed("访客网页未返回作品详情。请确认链接可公开播放。")
                continue

        if not playing:
            playing = page.locator("video").evaluate_all("""(videos, duration) => {
                const v = videos.find(v => Math.abs(v.duration - duration) < .75
                    && v.currentTime > 0 && !v.paused && v.videoWidth > 0);
                if (!v) return false;
                v.playbackRate = 2.5;
                return true;
            }""", duration)
        batch, pending = pending, []
        for request in batch:
            response = request.response()
            if not response or response.status != 206:
                continue
            headers = response.headers
            match = re.fullmatch(r"bytes (\d+)-(\d+)/(\d+)", headers.get("content-range", ""))
            if not match:
                continue
            start, end, total = map(int, match.groups())
            if not 0 <= start <= end < total or end - start >= 32 * 1024 * 1024:
                continue
            tag = headers.get("etag", "").strip('"')
            kind, info = identify(details["video"], request.url, total, tag)
            if not kind:
                continue
            key = (total, tag, resource_path(request.url))
            if kind in sources and sources[kind] != key:
                continue
            data = response.body()
            if len(data) != end - start + 1:
                continue
            if kind not in tracks:
                tracks[kind] = Track(Path(kind + ".part"))
                sources[kind] = key
                if kind == "video":
                    variant = info
            track = tracks[kind]
            before = track.received()
            track.put(start, data)
            if start == 0:
                track.required = segment_index(data, total, duration)
                if not track.required:
                    raise Failed("分段索引无效或媒体受保护，无法合并。")
            if track.received() > before:
                last_progress = time.monotonic()
                if len(tracks) == 2 and all(t.required for t in tracks.values()):
                    report(done=sum(min(t.received(), t.required) for t in tracks.values()),
                           total=sum(t.required for t in tracks.values()))
        if playing and len(tracks) == 2 and all(t.complete() for t in tracks.values()):
            return dict(aweme_id=aid, desc=details.get("desc", ""),
                        author={"nickname": (details.get("author") or {}).get("nickname", "")},
                        create_time=details.get("create_time"), duration=round(duration),
                        height=variant["play_addr"].get("height"), fps=variant.get("FPS"))
    raise Failed("未收到完整的音视频分段。请确认网页可连续播放后重试。")


def merge(ffmpeg, meta):
    opts = [ffmpeg, "-nostdin", "-n", "-hide_banner", "-loglevel", "error", "-xerror"]
    inputs = ["-protocol_whitelist", "file", "-f", "mov", "-i"]
    cmd = opts + inputs + ["video.part"] + inputs + ["audio.part", "-map", "0:v:0",
           "-map", "1:a:0", "-c", "copy", "-movflags", "+faststart", "-metadata",
           "title=" + meta["desc"][:240], "-metadata", "artist=" + meta["author"]["nickname"],
           "-metadata", "comment=https://www.douyin.com/video/" + meta["aweme_id"], "merged.mp4"]
    try:
        subprocess.run(cmd, check=True, timeout=180, stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    except (OSError, subprocess.SubprocessError) as exc:
        raise Failed("FFmpeg 合并失败。请检查 FFmpeg 和剩余磁盘空间。") from exc


def main(aid, ffmpeg):
    try:
        from playwright.sync_api import Error as BrowserError, sync_playwright
    except ImportError:
        raise Failed("请在抖音后端的 Python 环境中安装 Playwright。")
    with sync_playwright() as p:
        for channel in ("msedge", "chrome", "chromium"):
            try:
                browser = p.chromium.launch(channel=channel, headless=True)
                break
            except BrowserError:
                pass
        else:
            raise Failed("无法启动访客浏览器。请检查 Edge 或 Playwright 的 Chromium。")
        try:
            meta = collect(browser.new_page(locale="zh-CN"), aid)
        finally:
            browser.close()
    merge(ffmpeg, meta)
    Path("result.json").write_text(json.dumps(meta), encoding="utf-8")


if __name__ == "__main__":
    try:
        main(*sys.argv[1:])
    except Failed as error:
        report(error=str(error))
        sys.exit(1)
    except Exception:
        # Playwright 原始错误可能包含临时媒体地址，不传给日志或界面。
        report(error="分段下载失败。请检查网络和临时目录后重试。")
        sys.exit(1)
