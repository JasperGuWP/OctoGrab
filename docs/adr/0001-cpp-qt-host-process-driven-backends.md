# 以 C++ Qt 为宿主，后端一律进程外驱动

三个后端分别由 Python、Python、Go 实现，且 OctoGrab 约定不修改任何上游项目。因此宿主采用 C++ Qt 桌面应用，适配器通过启动外部进程或调用后端公开接口（如 douyin-downloader 的 REST API）来驱动后端；不链接、不 fork、不 vendoring 上游代码。

被否决的替代方案：Python 宿主直接 import yt-dlp 作为库——集成更深，但会把宿主绑死在 Python 生态，并模糊「只适配、不修改」的边界。
