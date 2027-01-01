# esp32-mc

[![build](https://github.com/Elrori/esp32-mc/actions/workflows/build.yml/badge.svg)](https://github.com/Elrori/esp32-mc/actions/workflows/build.yml)

面向 ESP32-S3 N16R8 掌机的开源体素探索游戏。当前为 **P9.2.2 · 水流择低、斜面与干湿海绵**，延续 384 格世界高度。开机进入主菜单。上下选择 **SURVIVAL** 生存、**CREATIVE** 自由建造或 **SETTINGS** 画质设置，按 A 确认。两个模式各自存档。

[开发与验收清单](docs/survival-checklist.md) · [ClassiCube 历史对照](docs/classicube-checklist.md) · [P5.5 取舍](docs/classicube-plan.md) · [生存开局、配方和存档](docs/survival.md) · [SD 材质包导入](docs/atlas.md) · [调研备忘](docs/esp-mc-research.md) · [构建与固件下载](https://github.com/Elrori/esp32-mc/actions/workflows/build.yml) · [上板记录表](docs/bench.md)

## P9.2.2 水流与海绵

![引流、堵口、重新开口及断源后水面回退，主机渲染](docs/hydrology.gif)

在平台上放一格水，向东三格挖开地板，水优先向缺口流。把缺口填上，水会向四周重新铺开。水平最远仍为七格。流水边沿会变浅。

干海绵只吸一次相连的水，最多沿六个面走六步，吸走最多 64 格。剩余水源可以回流。采回湿海绵后，在窑炉 FIRE 页选 SPONGE，消耗一份木头烘干。创造模式可以选 SPONGE 和 WET SPONGE。详见[规则与限制](docs/world-simulation.md)。

## P9.2.1 水与岩浆接触

![依次展示黑曜石、圆石和石头，主机渲染](docs/cooling.gif)

水接触岩浆的侧面或顶面时，岩浆源变成黑曜石，流动岩浆变成圆石。岩浆从上方接触水时，下方的水变成石头。在创造模式按 **B + Select** 可以直接选择 COBBLE 和 OBSIDIAN。生存采掘条件见[工具与放置](docs/survival.md)。

## P9.2 水源再生与有限岩浆

![封闭池中的岩浆和水，主机渲染](docs/flow.gif)

在平底 2×2 小池的两个对角放水，另两个角会变成水源。用方块填掉一角再拆掉，水源会补回来。岩浆不会再生，平地最多流 3 格，堵源后逐步退去。旧版已保存的岩浆缺少等级信息，按源头保留。

[新清单](docs/survival-checklist.md)按领域分配参考对象。生存规则查 Mineclonia，世界更新同时查 Luanti，几何和渲染参考 ClassiCube，固件与存储由项目实现。

## P9.1.1 有限水流与出生点恢复

![水源在平地扩散七格，覆盖中心水源后流水退去](docs/water.gif)

平地上单个水源沿四向路径最多流 7 格。对准水源下面的地面，按 R 放实心方块覆盖源头，周围失去供水的流水会退去。瀑布落地可以再流 7 格。P9.1 及更早的存档无法区分流水和水源，已有积水按水源保留，可用海绵清理。

创造与生存模式都会在出生区向四周寻找干地，水域可从水面开始。出生区建筑过密导致网格超限时尝试邻近窗口，保留原有建筑。见[规则与限制](docs/world-simulation.md)。

## P9.1 混合重力柱与海绵

![五列沙砾依次失去支撑，主机渲染](docs/gravity.gif)

自由建造按 **B + Select** 选 GRAVEL 或 SPONGE。用沙子和砾石交替堆几列，依次挖掉底座，观察每层落地顺序。海绵从 P9.2.2 起采用上面的单次吸水规则。详见[世界模拟](docs/world-simulation.md)。

## P9.0 水与岩浆

自由建造中按 **B + Select**，用左右选槽、上下选列表中的 WATER 或 LAVA，按 A 确认。对准池底按 R 放置。生存世界可找到天然浅水和深层岩浆。详见[算法、存档限制和测试](docs/world-simulation.md)。

## P8.2 开始游戏

![方屏主菜单与横屏竖井侧光](docs/title-shaft.png)

游戏内按 **Start** 或单按 **Menu** 暂停。上下选择 RESUME 继续、MAIN MENU 返回标题、SETTINGS 调画质。按 B 或 Start 原地继续。从标题再次进入世界会回到出生区。无卡时标题显示 NO SD RAM ONLY。

右图为主机渲染器的单格竖井场景。直射列向相邻可透光空间传播，横向、向上、向下每步衰减，最远七步。天光随昼夜变化，火把单独计算。活动窗口以外仍只检查正上方遮挡。手臂、袖口和工具按三维透视绘制，手持方块沿用材质包小图。

## SD 材质包

[下载离线转换网页](https://github.com/Elrori/esp32-mc/raw/refs/heads/main/tools/atlas.html) 到电脑，打开后选择 16 列 terrain.png，预览并导出 **TERRAIN.MCP**。把文件放在 FAT32 卡根目录，插卡开机即可。也可用 [Python 转换器](tools/atlas.py) 直接处理 ZIP。无需重刷，缺少或损坏的材质包会回退。详见[格式与操作](docs/atlas.md)。

## 敲击与破坏

点按 **L** 挥动一次，持续按住才会拆除。松开、移开准星或换目标会清空进度。步行演示和自由建造需 0.30 秒，生存按材质和工具计时。按住可连挖，间隔 0.12 秒。**R** 仍按次放置，自由建造 **B + L** 取样后松开 L 再挖。

![左边空手拆木支撑，右边用镐采石](docs/strike.gif)

左侧方屏显示敲木与落沙，右侧横屏显示用镐采石。使用游戏渲染器固定视角录制，省略部分 HUD。[生成预览](tests/preview-strike.sh)需要 GCC 和 FFmpeg。P8.1 模拟器挖沙提交前，方屏和横屏分别绘制了 33 和 25 帧采掘反馈，详见[测试记录](docs/bench.md)。

## P8 画质设置

![方屏画质菜单与横屏火把走廊](docs/p8.png)

在三维画面按住 **B 再按 Menu**。上下选项目，左右切换，**A 应用，B 返回**。应用时将设置写入 SD 根目录的 `VIDEO.CFG`，演示、自由建造和生存共用。没有卡或保存失败时显示 RAM ONLY，设置本次开机有效，按 B 退出。也可从主菜单进入 SETTINGS。

| 选项 | 默认值 | 可选效果 |
|---|---|---|
| TORCH LIGHT | HIGH 4 | 始终四档。AUTO 在活动窗口达到 32 支火把时改为两档。FAST 2 始终两档 |
| VIEW RANGE | FULL | 全活动窗口、约 32 格或约 20 格。只影响绘制，不影响碰撞与 5 格交互距离 |
| DISTANT FOG | ON | ON 开启两段远雾，OFF 关闭 |

![同一位置的 HIGH 4 与 FAST 2 对照](docs/p72.png)

左图为默认 HIGH 4，右图为 FAST 2。两者光线传播距离和墙体遮挡一致。64 支火把的测试空间分别为 3,269 面和 2,265 面。AUTO 跨过阈值时可能看到亮度变化，固定 HIGH 可避免这种切换。若出现 MESH FULL，原画面保持不变，可改用 FAST。

[P9.2.2 模拟器记录](docs/bench.md)的河谷三窗，方屏 80 MHz 为 39.07–45.00 FPS，横屏 80 MHz 为 31.72–35.91 FPS，横屏 40 MHz 为 31.50–32.16 FPS。P8.1 横屏树林为 27.89 FPS。尚未实测掌机。

## 建造与重力

沙子放在空中会直接落到下方第一个非空气、非液体方块上。挖掉支撑时，上方连续的沙子和砾石一次结算，可跨 16 格分区。落点或柱顶无法在当前窗口内确定时拒绝该次操作，不扣物品。沙子和砾石都能沉入水和岩浆。最多同时显示四列下落动画，落地前只锁定对应列。第五列开始时最早的一列提前显示落地结果。未加载区域暂停模拟。

自由建造按 **B + Select**，上下选 ICE，左右选快捷栏槽位，按 A 确认。冰面上松开方向键后会比雪面滑得更远。可用[离线工具](docs/height.md)检查并导出压缩的 MC2 副本，回收同一格的重复编辑。

[P7.2 模拟器记录](docs/bench.md)的河谷三窗，方屏 80 MHz 为 37.73–43.94 FPS，横屏 80 MHz 为 30.70–34.99 FPS，横屏 40 MHz 为 30.68–32.16 FPS。P8.1 横屏树林为 27.89 FPS。尚未实测掌机。

## P7.1 操作预览

![方屏建材选择与横屏火把走廊](docs/p7.png)

主机使用游戏渲染器绘制。左为自由建造 **B + Select** 选材，右为专门布置的封闭走廊。火把照亮附近空间，石墙会阻挡光线。生存在 MAKE 用一份木头和一份浆果制作四支火把，切到第七格按 R 放置。

[模拟器对照](docs/bench.md)中，河谷三窗方屏 80 MHz 为 37.42–43.42 FPS，横屏 80 MHz 为 30.55–34.68 FPS，横屏 40 MHz 为 30.54–32.16 FPS。实物帧率待测。

![方屏半砖与横屏手持砖块](docs/slabs.png)

主机在河谷桥面布置半砖及整砖，左为半砖预览，右为采掘过程。为展示效果使用固定背包与视角，省略部分状态条。

选中砖块后，**按住 B 再按 R** 放置下半砖，单按 R 放置整砖。生存模式每次消耗一块砖，拆除半砖回收一块砖。可直接从平地走上半砖，再走上整砖。头顶受阻时需绕行。对准下半砖顶面再放一块半砖可合并，拆除双半砖返还两块砖。

## P5.5 交互预览

![方屏沙地选中面与横屏树干采掘裂纹](docs/feedback.png)

主机渲染，省略部分状态条。esp-emu 河谷三个窗口方屏 40.08–46.75 FPS，横屏 31.94–32.16 FPS。详见[取舍与测试范围](docs/classicube-plan.md)。

## 画面

下图来自主机运行同一套 C 光栅器，依次为河谷、树林、洞穴、平地。左侧是 240×240 方屏，右侧是 320×240 横屏。预览含 2× 像素放大，未叠加设备准星。尚未实测面板方向、颜色、时钟或帧率。

![方屏和横屏在四种地形下的实际软件渲染输出](docs/scenes.png)

## 选择固件

可直接解压本地生成的 esp-mc-firmware.zip，或从已有的 Actions 构建下载对应的 Artifact。不需要联网或外部资源包。无 SD 卡时探索模式仅在本次开机期间保留修改。跳过以 ci-only-sd-test-do-not-flash 开头的自动化测试包。三个版本均为独立 ESP-IDF 工程生成的固件。

| Artifact | 合并镜像 | 默认 LCD | 内部视口 |
|---|---|---|---|
| esp-mc-square | esp-mc-square.bin | 中景园 1.54 英寸 240×240，MADCTL 0x00，80 MHz | 120×120 |
| esp-mc-landscape | esp-mc-landscape.bin | ST7789 240×320 横置，MADCTL 0x60，80 MHz | 160×120 |
| esp-mc-landscape40 | esp-mc-landscape40.bin | ST7789 同方向，40 MHz 回退版 | 160×120 |

横屏默认 SPI2 改为 80 MHz。实机可在标题同时按 L 和 R 进入诊断演示，再用 Menu 的色条和滚动棋盘检查错色、撕裂和闪烁。如显示异常可改刷同版 landscape40。SD 仍使用 SPI3。

合并镜像从 0x0 写入，包含 bootloader、分区表和应用，会覆盖原有启动布局。不能直接安装为 LuaOS 应用、OTA 包或 Retro-Go 子分区。不要在未确认供电、排线、屏幕型号和引脚的设备上刷写。先用备用开发板验证。

## 掌机接线

目标为 2026-12-18 Micro Retro PCB，ESP32-S3，16 MB Flash、8 MB Octal PSRAM。旧无 CS 原型及 GPIO1 作 A 键的旧板不适用。

| 接口 | GPIO |
|---|---|
| SPI2 LCD MOSI / SCLK / CS / DC / RST / BL | 11 / 12 / 10 / 9 / 13 / 14，背光低有效 |
| SPI3 SD MISO / MOSI / SCLK / CS | 16 / 17 / 18 / 15，启动时挂载 |
| 上 / 下 / 左 / 右 | 4 / 5 / 6 / 7 |
| A / B / L / R | 48 / 2 / 39 / 40 |
| Start / Select / Menu | 8 / 21 / 0 |

按键低有效。Menu 使用启动绑带 GPIO0，上电或复位时松开。新横屏采用通用初始化，模组厂商的专用初始化仍需对照实物。方屏沿用既有电气配置。两者使用 SPI Mode 3、RGB565，背光在首帧传完后开启。

## 操作

| 按键 | 功能 |
|---|---|
| B + Menu | 打开画质菜单 |
| Menu | 游戏中暂停。诊断演示中循环色条、滚动棋盘和三维画面 |
| 标题上下 / A | 选择 / 确认 |
| 标题 L + R / 演示 B + Select | 进入诊断演示 / 返回标题 |
| 生存中 Select | 背包。左右切换 BAG、MAKE、FIRE，上下选条目，A 确认，B 或 Select 关闭 |
| 砖块选中时 B + R | 放置下半砖 |
| 生存模式选石头或木头时 B + R | 分别放置圆石或黑曜石 |
| 生存模式选沙子、火把或泥土时 B + R | 分别放置砾石、干海绵或湿海绵。MAKE 页用 3 浆果和 1 砾石制作海绵 |
| B + A | 步行或探索时循环切换七格快捷栏 |
| 自由建造 B + Select | 左右选槽，上下选建材，A 替换，B 或 Select 取消 |
| 自由建造 B + L | 把准星下的方块放入当前快捷栏槽位 |
| Start | 游戏中暂停或继续，诊断演示中按河谷 → 树林 → 洞穴 → 平地，回到自动飞行 |
| Select | 自由建造切换悬浮与步行。演示中切换飞行与步行 |
| 上 / 下 | 前进 / 后退 |
| 左 / 右 | 左转 / 右转 |
| L / R | 演示飞行抬头 / 低头，步行和探索悬浮长按拆除 / 点按放置 |
| A / B | 飞行或悬浮上升 / 下降，步行跳跃 / 组合键 |

自动飞行时方向键、肩键或 A/B 可接管相机，自由飞行可穿过地形。按 Select 在中央附近寻找安全落脚点。步行时按住 B 加上下调整俯仰，加左右平移，自由建造替换或取样后将布局保存到 SD 根目录的 BUILD.BAR。准星中心绿色表示射线命中，细框标出实际命中的一面，放置还要求目标为空且不会与玩家相交。长按 L 连续采掘，点按 R 放置，命中面逐段出现裂纹，准星下方显示进度。仅诊断演示可切到屏幕测试。

**四个演示场景仅保留临时编辑**，切换地形会重置。自由建造资源无限。在河谷演示中按 Select 步行进入水域，移动会减速，按住 A 上浮，松开后下沉。水面仍不透明。种子世界中的水和岩浆可流动，四个演示场景只做静态水面演示。

## 生存与存档

长按 L 采集，R 放置。起步先采两份木头，按 Select 进入 MAKE 制作木镐。工具自动选用，采石后可以制作石镐和窑炉。选中第六格 KILN 后按 R 放置窑炉，对准它按 Select 打开 FIRE。BAG 食用浆果恢复体力和生命，FIRE 消耗木头烧制，完成后按 A 领取。左上角 Y 旁绿点表示使用 SD 卡，青点表示仅在本次开机保留。生存存档为独立的 **000002db.SV4**，不覆盖旧的建造世界。详见[生存指南](docs/survival.md)。

## 自由建造与存档

[三维区块、存档兼容及测试](docs/height.md)

1. 如需跨重启保留建造结果，开机前插入 FAT32 卡。从标题选择 CREATIVE，按 A 等待切入步行。世界范围为 **Y = -64 至 319**，底层不可破坏，地下有洞穴与铜矿。按 Select 切换悬浮，单独按 A 上升、B 下降，按住 B 加方向键调整视角或平移。悬浮保留碰撞。左上角白色 Y 表示步行，青色 Y 表示悬浮。这里显示脚部坐标，玩家身体占 1.75 格，所以站立最高显示 318，方块最高可放在 319。
2. 查看左下角材料图标右侧的状态点。绿色表示使用 SD，青色表示仅本次开机有效，黄色表示后台忙，红色表示存档或加载异常。忙时不接受新的编辑和模式切换，放置或拆除提交期间暂停玩家移动。等恢复绿色再关机。无卡启动后即使插卡也需重启才能重新挂载，之前的临时编辑不会迁移。
3. 按 B 加下键低头，R 放置，L 拆除。按 Start 选择 MAIN MENU，再选 CREATIVE 返回出生区。只保存方块变化，位置和视角会重置。写入期间不要热拔卡。

默认种子为 731，可在 menuconfig 的 esp-mc → Exploration seed 调整。新编辑写入卡根目录 **000002db.MC2**。如果卡上已有同名 **.MC1**，固件先只读加载旧记录，保留旧地表，再叠加新记录。删除 MC1 会丢失旧修改并改变地形。每条新增记录 24 字节，每个 MC2 最多索引 16,384 次单格修改，沙柱按展开后的格数计，重复修改仍计数，可离线合并。完整记录校验失败时保留可读前缀并停止写入，尾部不完整记录在下次成功写入时覆盖。不自动格式化。红色状态下检查串口日志。详见 [存档格式与测试](docs/height.md)。

## 模拟器

Actions 的 emulator 作业使用 Linux x86_64 版 [esp-emu](https://github.com/espressif/esp-emulator) 运行同次构建的三个合并镜像。也可在本地执行下列命令。优先使用 PATH 中的 esp-emu，找不到时临时下载官方 v1.6.0 Linux x86_64 版，校验 SHA256SUMS。

```sh
bash tools/emu.sh build-square/esp-mc-square.bin
bash tools/emu.sh build-landscape/esp-mc-landscape.bin
bash tools/emu.sh build-landscape40/esp-mc-landscape40.bin
```

普通测速由脚本在标题就绪后向 UART0 发送 MCBENCH 进入演示。默认只测自动飞行河谷开头三个约 5 秒窗口。统计固件时钟下已完成 DMA 的整帧数，要求候选面数和着色量非零。无外接面板模型，不校验实际颜色、撕裂和按键手感。用作回归参考，上板方法见 [测试说明](docs/bench.md)。

## 构建

使用 ESP-IDF v5.4.2，在已导出 IDF 环境的终端进入项目根目录。执行 `python3 tools/local_release.py` 会在本地编译三款固件，核对方向、频率、内存、测试开关及合并镜像内各段内容，输出带 SHA256SUMS 的 `out/esp-mc-firmware.zip`，无需 GitHub Actions。仅打包已构建的文件可加 `--no-build`，此时不会检查源码是否更新。

也可以单独构建所需型号。三个构建目录各有独立的 sdkconfig。已有 build-landscape/sdkconfig 的用户应在 menuconfig 中核对 MC_LCD_MHZ，旧配置会保留原时钟。

```sh
bash tools/build.sh square
bash tools/build.sh landscape
bash tools/build.sh landscape40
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

- [世界](main/world.c) 常驻窗口 64×32×64，每个分区 16³。按材质、朝向和亮度合并矩形，跨区邻接面剔除。网格池上限 32,768 面，构建失败会明确报错。
- [渲染](main/render.c) 分区视锥剔除、近到远排序、背面剔除、近面裁剪、扫描线、16 位倒深度、分段透视纹理。水面不透明并滚动纹理，树叶镂空，朝向、天光、火把和远景雾用分档调色板。
- [步行](main/player.c) 20 Hz 固定步长，分轴小步移动、重力、滑墙、跳跃。眼位 DDA 最远 5 格，底层保护。提交前用备用世界重建受影响的 16³ 分区并复制未变网格，失败保持原状态。
- [探索](main/frontier.c) 世界 X/Z 坐标各为 −1,073,741,824 至 1,073,741,823，垂直方向 24 层分区。64×32×64 是当前可见和可交互的局部窗口。核 0 按需生成 16³ 分区，复用压缩缓存，按分区查询修改，重建备用窗口网格。核 1 继续绘制并在帧边界交换。单点编辑只重建受影响的分区。
- [生存](main/survival.c) 物品表、采集等级、耐久、配方和体力。[背包](main/bag.c) 两种视口共用的像素菜单与快捷栏。
- [任务](main/app.c) 核 1 渲染，核 0 显示和按键。PSRAM 装世界、网格和双颜色缓冲。内部内存装深度和两块 DMA 条带。队列转移缓冲所有权。
- [显示](main/lcd.c) 一帧设置一次窗口，按 8 行交替提交。每条 DMA 完成才能重用缓冲。全屏输出不跳行。
- [测试](docs/bench.md) 按每次 DMA 完成计时。当前目标为两种面板的每个 5 秒采样窗口均超过 24 FPS，同时检查 P95 帧间隔。

## 开源与参考

本仓库新增实现及程序化贴图采用 [MIT](LICENSE)。[ClassiCube](https://github.com/ClassiCube/ClassiCube)、[Mineclonia](https://content.luanti.org/packages/ryvnf/mineclonia/) 和 [Luanti](https://github.com/luanti-org/luanti) 为技术调研参考。默认固件未引入它们的代码、商业游戏贴图或外部资源包。第三方工具和 ESP-IDF 各自遵循其原许可。
