# esp32-mc

[![build](https://github.com/Elrori/esp32-mc/actions/workflows/build.yml/badge.svg)](https://github.com/Elrori/esp32-mc/actions/workflows/build.yml)

面向 ESP32-S3 N16R8 掌机的开源体素探索游戏。当前是 **P0 显示测试 + P1 三维飞行 + P2 步行与方块编辑**。开机先检查屏幕，随后自动飞越河谷。按 Select 落地开始建造，Start 切换地形。

[调研备忘](docs/esp-mc-research.md) · [构建与固件下载](https://github.com/Elrori/esp32-mc/actions/workflows/build.yml) · [上板记录表](docs/bench.md)

## 画面

下图来自主机运行同一套 C 光栅器，依次为河谷、树林、洞穴、平地。左侧是 240×240 方屏，右侧是 320×240 横屏。预览含 2× 像素放大，未叠加设备准星。尚未实测面板方向、颜色、时钟或帧率。

![方屏和横屏在四种地形下的实际软件渲染输出](docs/scenes.png)

## 选择固件

在 Actions 的成功构建里下载对应的 Artifact 并解压。运行不需要 SD 卡、联网或外部资源包。两个版本均为独立 ESP-IDF 工程生成的固件。

| Artifact | 合并镜像 | 默认 LCD | 内部视口 |
|---|---|---|---|
| esp-mc-square | esp-mc-square.bin | 中景园 1.54 英寸 240×240，MADCTL 0x00，80 MHz | 120×120 |
| esp-mc-landscape | esp-mc-landscape.bin | ST7789 240×320 横置，MADCTL 0x60，40 MHz | 160×120 |

**刷写前备份原有整片 Flash 和存档。** 合并镜像从 0x0 写入，包含 bootloader、分区表和应用，会覆盖原有启动布局。不能直接安装为 LuaOS 应用、OTA 包或 Retro-Go 子分区。不要在未确认供电、排线、屏幕型号和引脚的设备上刷写。先用备用开发板验证。

## 掌机接线

目标为 2026-12-18 Micro Retro PCB，ESP32-S3，16 MB Flash、8 MB Octal PSRAM。旧无 CS 原型及 GPIO1 作 A 键的旧板不适用。

| 接口 | GPIO |
|---|---|
| SPI2 LCD MOSI / SCLK / CS / DC / RST / BL | 11 / 12 / 10 / 9 / 13 / 14，背光低有效 |
| SPI3 SD MISO / MOSI / SCLK / CS | 16 / 17 / 18 / 15，默认关闭 |
| 上 / 下 / 左 / 右 | 4 / 5 / 6 / 7 |
| A / B / L / R | 48 / 2 / 39 / 40 |
| Start / Select / Menu | 8 / 21 / 0 |

按键低有效。Menu 使用启动绑带 GPIO0，上电或复位时松开。新横屏采用通用初始化，模组厂商的专用初始化仍需对照实物。方屏沿用既有电气配置。两者使用 SPI Mode 3、RGB565，背光在首帧传完后开启。

## 操作

| 按键 | 功能 |
|---|---|
| Menu | 三维 → 静态四角及色条 → 滚动棋盘 → 三维 |
| Start | 河谷 → 树林 → 洞穴 → 平地，回到自动飞行 |
| Select | 飞行时进入步行，步行时恢复自动飞行 |
| 上 / 下 | 前进 / 后退 |
| 左 / 右 | 左转 / 右转 |
| L / R | 飞行抬头 / 低头，步行拆除 / 放置 |
| A / B | 飞行上升 / 下降，步行跳跃 / 组合键 |

自动飞行时方向键、肩键或 A/B 可接管相机，自由飞行可穿过地形。按 Select 在中央附近寻找安全落脚点。步行时按住 B 加上下调整俯仰，加左右平移，加 A 在砖块、木材和石头间切换。左下角色块提示当前材料。准星中心绿色表示射线命中，放置还要求目标为空且不会与玩家相交。每次按 L 或 R 只操作一次。Menu 切到屏幕测试时暂停步行。

**世界仅保留在内存中。** 切换场景或重启会丢失编辑。当前为自由建造，资源无限，水面可穿过，无游泳或挖掘耗时。声音、USB 手柄、背包和生存逻辑待开发。

## 模拟器

Actions 的 emulator 作业使用 Linux x86_64 版 [esp-emu](https://github.com/espressif/esp-emulator) 运行同次构建的两个合并镜像。也可在本地执行下列命令。优先使用 PATH 中的 esp-emu，找不到时临时下载官方 v1.6.0 Linux x86_64 版，校验 SHA256SUMS。

```sh
bash tools/emu.sh build-square/esp-mc-square.bin
bash tools/emu.sh build-landscape/esp-mc-landscape.bin
```

默认只测自动飞行河谷开头三个约 5 秒窗口。统计固件时钟下已完成 DMA 的整帧数，要求候选面数和着色量非零。无外接面板模型，不校验实际颜色、撕裂和按键手感。用作回归参考，上板方法见 [测试说明](docs/bench.md)。

## 构建

使用 ESP-IDF v5.4.2，在已导出 IDF 环境的终端进入项目根目录。两个构建目录各有独立的 sdkconfig。

```sh
bash tools/build.sh square
bash tools/build.sh landscape
```

需要适配相反的安装方向或排查花屏时，先生成对应配置，再打开菜单。以下以横屏为例。

```sh
idf.py -B build-landscape -D "SDKCONFIG=$PWD/build-landscape/sdkconfig" -D 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.landscape' menuconfig
bash tools/build.sh landscape
```

在 esp-mc 菜单下调整方向、BGR、反色、时钟、模式、偏移或 SD 压测。全尺寸横屏的有效区域恰好占满控制器，两个偏移应保持 0。方屏支持纵向偏移 0–80。面板分辨率不能在同一构建目录中来回切换。脚本会核对目标配置。

## 主机回归

Linux、GCC、Bash、Python 3.9+。无需 ESP-IDF 或硬件。

```sh
bash tests/run.sh
python3 tools/esp-mc-probe.py
```

第一项开启 ASan/UBSan，覆盖面合并、跨区块接缝、容量溢出、裁剪、深度遮挡、RGB565、放大和四条相机路线。生成 8 个 out/scene-*.ppm 文件。可选用 ImageMagick 生成文档预览。

```sh
montage out/scene-*.ppm -geometry +2+2 -tile 2x4 docs/scenes.png
```

第二项是调研时的独立几何计数模型。它的世界尺度、材质、相机和边界约定与 C 引擎不同，结果不能直接作为板上性能指标。

## 当前实现

- [世界](main/world.c) 固定 64×32×64，每个分区 16³。按材质及朝向合并矩形，跨区邻接面剔除。网格池上限 32,768 面，构建失败会明确报错。
- [渲染](main/render.c) 分区视锥剔除、近到远排序、背面剔除、近面裁剪、扫描线、16 位倒深度、分段透视纹理。水为不透明材质，光照按面方向分档。
- [步行](main/player.c) 20 Hz 固定步长，分轴小步移动、重力、滑墙、跳跃。眼位 DDA 最远 5 格，底层保护。提交前用备用世界重建受影响的 16³ 分区并复制未变网格，失败保持原状态。
- [任务](main/app.c) 核 1 渲染，核 0 显示和按键。PSRAM 装世界、网格和双颜色缓冲。内部内存装深度和两块 DMA 条带。队列转移缓冲所有权。
- [显示](main/lcd.c) 一帧设置一次窗口，按 8 行交替提交。每条 DMA 完成才能重用缓冲。全屏输出不跳行。
- [测试](docs/bench.md) 按每次 DMA 完成计时。目标是先验证 20 FPS，再考虑提高画质或帧率。

## 开源与参考

本仓库新增实现及程序化贴图采用 [MIT](LICENSE)。[ClassiCube](https://github.com/ClassiCube/ClassiCube) 和 [Mineclonia](https://content.luanti.org/packages/ryvnf/mineclonia/) 为技术调研参考。当前固件未引入它们的代码、商业游戏贴图或外部资源包。第三方工具和 ESP-IDF 各自遵循其原许可。
