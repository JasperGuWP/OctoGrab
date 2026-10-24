# UI 采用 QML/Quick 而非 Qt Widgets

OctoGrab 的界面是密集条目列表、tabs、设置页与后端状态卡，Widgets 的 item view 模型本是更省事的选择；但用户选择 QML/Quick，理由是想要更现代的视觉与交互质感，且为后续形态留定制上限。代价已知并接受：大列表虚拟化、缩略图异步加载、C++/QML 边界（model 暴露与线程）需要额外工程功夫。

测试策略不因此改变：GUI 不做自动化测试，行为测试落在应用服务层主接缝与适配器 fixture 接缝。
