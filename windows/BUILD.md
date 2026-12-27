# Purrsor for Windows

此版本由 Leolty/Purrsor 1.3.1 衍生。资源来自 CatKit，桌面程序使用 C++17、Win32 和 GDI+。x64 应用及安装程序未签名。

## 重新构建

源码压缩包含生成好的两套猫咪资源、音效和图标。构建 Windows 客户端无需 Swift 或 Mac。

- Windows 上安装 Python 3 和 Zig 0.14.1，确保 python 和 zig 在 PATH 中。运行 `build-windows.cmd`。若已安装 NSIS 3.13 并将 makensis 加入 PATH，运行 `build-windows.cmd installer` 同时生成安装程序。
- macOS 上设置 `ZIG` 为 zig 0.14.1 可执行文件的绝对路径，运行 `bash build.sh`。可选设置 `NSISDIR` 为 NSIS 资源目录，`MAKENSIS` 为 makensis 绝对路径，运行 `bash package.sh`。本次采用该路径构建。
- 输出位于 build/Purrsor.exe 和 dist/。安装包使用当前用户目录，不需要管理员权限。安装后从“开始”菜单打开。
- 如需重新渲染动画，请在 Apple 芯片 Mac 上以 Swift 构建 Leolty/Purrsor 的 CatKit（以 ee6ae15 为基线，运行 scripts/build.sh），再执行 `bash export.sh /path/to/purrsor`。导出器使用 Metal，需 arm64 Release 产物。

## 工作原理

默认外观每只猫有 1,260 帧，涵盖 16 种动作。运动时切换 16 个朝向，攻击动作使用 8 个朝向。assets/cats.dat 起始为 2,520 个小端记录，依次表示 PNG 的文件偏移、长度、地面原点坐标和前爪偏移，格式为两个无符号 32 位整数与四个有符号 16 位整数。程序最多缓存 80 帧，动态步进位置，只更新猫咪附近的透明窗口。声音为 CatKit 自带的 CC0 录音。

仅当用户开启光点时使用额外的光标恢复进程，保留原箭头副本。暂停、关闭或主程序意外退出后尝试恢复原箭头。启用时仅临时更改当前 Windows 会话的普通箭头。若其他光标软件同时工作，请保留默认设置。

## 外观和毛线球
- src/export.swift 同时生成 assets/rig.dat。黑猫和橘猫共用 1,260 组局部空间骨骼，记录中包含 138 个 32 位浮点数、两个 32 位无符号整数（特效 PNG 的偏移与长度），每条 560 字节。手动传入 --rig-only 可只更新骨骼资产。
- src/model.h 用投影后的锥形骨段、旋转椭球和深度缓冲生成自定义外观。眼睛用头部坐标表示，条纹和袜套跟随躯干、四肢和尾巴。此路径和 Mac 的 Metal 距离场绘制存在细微差异。未修改的外观保留原版预渲染动画。
- src/editor.h 是非模态外观编辑器。src/yarn.h 与 src/toy.h 使用 Mac 的毛线球参数、弧线和分段线头，分开处理可穿透绘制窗口及圆形点击区域。

## 检查

- 在项目根目录用 C++17 编译并运行 tests/features.cpp，检查全部骨骼姿势、外观参数和毛线球物理。用 C++17 编译并运行 tests/motion.cpp 检查拖动、快速点按、睡眠和动画索引。运行 `Purrsor.exe --self-test` 在隐藏窗口中加载资源和检查图层，成功时退出码为零。
- tests/ui.sh、tests/install.sh 和 tests/lifecycle.sh 用于 macOS 上的一次性 Wine 测试环境。先在项目中创建 tmp/，将 WINEPREFIX 指向该目录下的 wineprofile，确保 wine 在 PATH。安装测试会在该独立前缀内安装和卸载程序。界面测试可用 Wine 的字体替代功能载入本机中文字体。
- Wine 环境无法完全代表 Windows 设备。真实高分屏切换、登录启动、系统音量和鼠标驱动应在 Windows 上另行验收。
