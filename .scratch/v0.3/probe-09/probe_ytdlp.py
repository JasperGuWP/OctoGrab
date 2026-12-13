"""票 09 探针（干净版）：yt-dlp 在 Windows 上的两种暂停语义实测。

A. 杀进程（TerminateProcess，QProcess::kill 同款）→ 同参重启：.part 断点续传是否成立。
   用单格式 -f 139（音频，无合并）+ 慢限速 50K，保证下载 >25s，杀在第 12s 必卡在下载中途。
   续传判据：重启后 stderr 出现 "Resuming download at byte N"，且 N ≈ 杀前 .part大小，
   首条进度 downloaded_bytes 从 N 附近起跳（而非从 0 重下）。
B. 挂起进程（NtSuspendProcess）30 秒 → 恢复：连接是否还活着、下载能否继续。

参数照生产 downloadArguments 的形状。产物与日志住本目录，验后整删。
"""
from __future__ import annotations

import ctypes
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).parent
YTDLP = Path.home() / "AppData/Local/OctoGrab/OctoGrab/backends/yt-dlp/yt-dlp.exe"
URL = "https://www.youtube.com/watch?v=dQw4w9WgXcQ"
TEMPLATE = (
    "download:%(progress.status)s|%(progress.downloaded_bytes)s|%(progress.total_bytes)s"
    "|%(progress.total_bytes_estimate)s|%(progress.speed)s|%(progress.eta)s"
    "|%(info.extractor)s|%(info.id)s"
)


def args_for(staging: Path, fmt: str, rate: str) -> list[str]:
    return [
        str(YTDLP), "--no-playlist", "--newline", "--no-simulate",
        "--progress-template", TEMPLATE,
        "--print-to-file", "after_move:filepath", str(staging / ".result"),
        "-o", str(staging / "%(id)s.%(ext)s"),
        "-f", fmt, "--limit-rate", rate,
        URL,
    ]


def spawn(staging: Path, log_name: str, fmt: str, rate: str):
    out = open(HERE / f"{log_name}.stdout", "wb")
    err = open(HERE / f"{log_name}.stderr", "wb")
    p = subprocess.Popen(args_for(staging, fmt, rate), stdout=out, stderr=err)
    return p, (out, err)


def parts(staging: Path) -> dict[str, int]:
    return {f.name: f.stat().st_size for f in staging.glob("*.part")}


def first_progress_bytes(log: Path):
    for line in log.read_text(encoding="utf-8", errors="replace").splitlines():
        if line.startswith("download:downloading|"):
            return int(line.split("|")[1])
    return None


def kill_probe() -> None:
    staging = HERE / "staging-kill"
    staging.mkdir(exist_ok=True)
    print("== A. 杀进程 + 同参重启（单格式 -f 139，50K，杀在第 12s）==")
    p, handles = spawn(staging, "kill-run1", "139", "50K")
    time.sleep(12)
    alive = p.poll() is None
    p.kill()
    p.wait()
    for h in handles:
        h.close()
    left = parts(staging)
    print(f"杀时进程仍活着: {alive}；杀后 .part: {left}")

    p, handles = spawn(staging, "kill-run2", "139", "50K")
    rc = p.wait(timeout=300)
    for h in handles:
        h.close()
    resumed = first_progress_bytes(HERE / "kill-run2.stdout")
    err_text = (HERE / "kill-run2.stderr").read_text(encoding="utf-8", errors="replace")
    resume_lines = [ln for ln in (HERE / "kill-run2.stdout").read_text(
        encoding="utf-8", errors="replace").splitlines() if "Resuming" in ln]
    result = staging / ".result"
    final = result.read_text(encoding="utf-8").strip() if result.exists() else "(无 .result)"
    print(f"重启 rc={rc}；首条进度 downloaded_bytes={resumed}（杀前 .part={left}）")
    print(f"续传行: {resume_lines}")
    print(f"最终产物: {final}")
    if final != "(无 .result)" and Path(final).exists():
        print(f"产物大小: {Path(final).stat().st_size}")


def suspend_probe() -> None:
    staging = HERE / "staging-suspend"
    staging.mkdir(exist_ok=True)
    print("== B. NtSuspendProcess 挂起 30s + 恢复（单格式 -f 139，50K）==")
    p, handles = spawn(staging, "suspend-run", "139", "50K")
    time.sleep(6)
    ntdll = ctypes.windll.ntdll
    handle = int(p._handle)  # Windows Popen 的进程句柄在 _handle
    rc = ntdll.NtSuspendProcess(handle)
    print(f"NtSuspendProcess 返回 {rc}（0=成功）；挂起 30s…")
    time.sleep(30)
    rc = ntdll.NtResumeProcess(handle)
    print(f"NtResumeProcess 返回 {rc}（0=成功）")
    try:
        rc = p.wait(timeout=300)
    except subprocess.TimeoutExpired:
        p.kill()
        rc = "timeout-killed"
    for h in handles:
        h.close()
    out_text = (HERE / "suspend-run.stdout").read_text(encoding="utf-8", errors="replace")
    err_text = (HERE / "suspend-run.stderr").read_text(encoding="utf-8", errors="replace")
    result = staging / ".result"
    final = result.read_text(encoding="utf-8").strip() if result.exists() else "(无 .result)"
    print(f"恢复后 rc={rc}；最终产物: {final}")
    if final != "(无 .result)" and Path(final).exists():
        print(f"产物大小: {Path(final).stat().st_size}")
    print("stdout 尾部:")
    print("\n".join(out_text.splitlines()[-6:]))
    print("stderr 尾部:")
    print("\n".join(err_text.splitlines()[-6:]))


if __name__ == "__main__":
    which = sys.argv[1] if len(sys.argv) > 1 else "all"
    if which in ("kill", "all"):
        kill_probe()
    if which in ("suspend", "all"):
        suspend_probe()