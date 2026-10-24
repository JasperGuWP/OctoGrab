# 06 — 档位统一模型与动态可用性

**What to build:** 档位统一模型：工具栏类型 / 档位统一下拉（原始 / 最高可用 / 4K / 1080p / 720p；视频 / 音频）；翻译发生在适配器内部（yt-dlp 的格式选择、douyin-downloader 的 video_quality）；不可用档位灰掉并说明原因（如 douyin 无音频档）；微信来源质量在微信内选择的提示文案就位。

**Blocked by:** 04 — 路由表、抖音默认、失败回退与出处

**Status:** ready-for-agent

- [ ] 选择 1080p 时 yt-dlp 适配器收到的参数确为 1080p 上限（以假适配器或 fixture 断言）
- [ ] 路由到 douyin 时音频档灰掉且给出原因
- [ ] douyin 的「原始」档翻译为其 original 语义
- [ ] 档位默认值可配置并持久化
