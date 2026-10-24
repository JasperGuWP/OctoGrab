# Qt 6.8 LTS + MSVC + CMake，C++20

宿主工具链定为 Qt 6.8 LTS（标准支持至 2029-10，是当下唯一支持期覆盖产品维护期的 LTS）、MSVC 工具集（用户已安装 Visual Studio 2026）、CMake + Ninja 构建、C++20。Qt 6.8 官方预编译为 v143 构建，以更新的 MSVC 工具集链接它属于微软 v14 ABI 前向兼容承诺的常规用法；若个别模块不兼容，回退路径是并存安装 VS 2022 Build Tools。

被否决的替代方案：最新 feature 版 Qt（标准支持仅一年，维护期要自己追升级）、MinGW 构建（省一个 IDE 安装，但在个别 Windows API 与第三方二进制上更多坑）。
