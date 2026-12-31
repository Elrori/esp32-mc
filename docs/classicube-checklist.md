# ClassiCube 历史对照 · 截至 P9.1.1

> **从 P9.2 起由[开发与验收清单](survival-checklist.md)安排实施。** 这里保留 Classic 客户端技术对照及旧编号。W05、W06、W07 的玩法验收分别转到 F08、F01–F07 与 P9.3。旧表中的完成标记只对应历史版本。

[参考源码 25a9f75](https://github.com/ClassiCube/ClassiCube/tree/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src) · [本轮实现](../main) · [P5.5 取舍与基线](classicube-plan.md) · [逐窗数据](esp-emu.csv)

按玩家能感受到的行为分项跟踪。范围包括单机、显示、资源、世界模拟、音频和多人能力。平台移植、底层库和每条协议扩展不逐个计数。ClassiCube 本身定位为经典建造客户端。饥饿、合成、熔炉、生存掉落等独立规则另见[生存指南](survival.md)。

**维护约定**　保留编号，改状态时同时更新证据、剩余差异和验收条件。完成表示表中限定行为已实现，不表示数值或源码完全相同。部分表示已有可用子集。待做表示尚未实现。暂缓表示有明确的性能或依赖取舍。范围外表示暂不作为本掌机的目标。各项工作量不同，不将数量换算成整体完成率。

## M　移动与相机

参照 [EntityComponents.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/EntityComponents.c)、[Physics.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Physics.c)、[Camera.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Camera.c)。本地 [player.c](../main/player.c)、[app.c](../main/app.c)、[player 测试](../tests/player.c)、[半砖测试](../tests/slab.c)。

| 编号 | 状态 | 行为 | 当前实现或下一项验收 |
|---|---|---|---|
| M01 | 完成 | 第一人称移动 | 十字键转向与前后，B 组合平移及俯仰，斜向限速 |
| M02 | 完成 | 跳跃和重力 | 固定 20 Hz，测试跳跃高度、落地及空中二次起跳限制 |
| M03 | 完成 | 整块碰撞 | 分轴 AABB、滑墙、高速下落防穿透 |
| M04 | 完成 | 半格上阶 | P6 地面走入下半砖和从半砖登上整砖，低顶、整墙阻挡 |
| M05 | 部分 | 非完整形状 | 下半砖和窄火把共用高度与内缩尺寸。火把可选取、可穿过。尚无多碰撞盒和上半砖 |
| M06 | 部分 | 液体移动 | 生存和建造水域支持游泳，岩浆有阻力与生存伤害。缺岸边跃出、溺水 |
| M07 | 部分 | 飞行 | 演示可自由飞行，建造悬浮保留碰撞。未开放速度和穿墙设置 |
| M08 | 部分 | 地面摩擦 | 松开方向键后从 4 格/秒滑行 20 tick，沙地 0.078、石面 0.164、雪面 1.168 格。新增 ICE 和 LAVA，测试冰面滑行距离大于雪面。具体参数尚未对齐 |
| M09 | 待做 | 步行视角起伏 | 应有关闭选项，不能让射线偏离准星 |
| M10 | 暂缓 | 第三人称与缩放 | 先有玩家模型、相机防穿墙和可用按键组合 |
| M11 | 部分 | 出生与回位 | 出生时避障，P6 识别半格地面。缺自定义回位点及退出位置 |

## I　选取、建造、快捷栏与反馈

参照 [Picking.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Picking.c)、[InputHandler.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/InputHandler.c)、[Inventory.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Inventory.c)、[HeldBlockRenderer.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/HeldBlockRenderer.c)、[Particle.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Particle.c)。本地 [render.c](../main/render.c)、[bag.c](../main/bag.c)、[反馈测试](../tests/feedback.c)。

| 编号 | 状态 | 行为 | 当前实现或下一项验收 |
|---|---|---|---|
| I01 | 完成 | 射线拾取 | 5 格 DDA，P6 空半格穿透、半格顶面距离和面法线 |
| I02 | 完成 | 相邻面放置 | 检查目标空间、玩家碰撞、世界边界，失败不换网格 |
| I03 | 部分 | 连续输入 | 长按 L 连挖，短按只挥动。取样锁定到松开。R 按次放置，缺可调连放 |
| I04 | 部分 | 选中框 | 命中面有深度遮挡、近裁剪及十段裂纹。缺整块轮廓 |
| I05 | 部分 | 手持块与挥动 | 手臂、袖口、镐使用透视投影和背面剔除，手持方块仍用等轴小图。缺切换过渡 |
| I06 | 部分 | 破坏粒子 | 敲击时溅出小碎屑，成功后产生破坏碎片。缺碰地和多批并存 |
| I07 | 部分 | 快捷栏 | 生存七格固定，建造七格可替换。尚无多行切换 |
| I08 | 完成 | 取样选块 | 自由建造 B + L 取样当前目标，双半砖映射为半砖，不动生存库存 |
| I09 | 部分 | 创造物品页 | B + Select 打开 18 种建材列表，替换或取样后保存 BUILD.BAR。缺分类和多页 |
| I10 | 待做 | 实体命中保护 | 实体存在后测试放置不包住其他实体 |
| I11 | 完成 | 半砖合并 | 对下半砖顶面放半砖，原格变双半砖。单条事务记录消耗，回收两块砖，远处掉落占一个槽 |

## R　渲染、材质与环境

参照 [Builder.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Builder.c)、[MapRenderer.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/MapRenderer.c)、[Lighting.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Lighting.c)、[FancyLighting.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/FancyLighting.c)、[EnvRenderer.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/EnvRenderer.c)、[TexturePack.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/TexturePack.c)。本地 [world.c](../main/world.c)、[render.c](../main/render.c)、[转换器](atlas.md)、[渲染测试](../tests/renderer.c)。

| 编号 | 状态 | 行为 | 当前实现或下一项验收 |
|---|---|---|---|
| R01 | 完成 | 分区网格 | 16³ 分区，遮挡剔除、矩形合并、边界编辑增量重建 |
| R02 | 完成 | 可见性 | 背面和视锥剔除、近面裁剪、从近到远排序和倒深度测试 |
| R03 | 完成 | 透视纹理 | 分段校正、RGB565、双屏 2 倍输出 |
| R04 | 完成 | 半砖接缝 | P6 保留相邻整块上半侧面，顶面和选中面一致，不纵向合并不连续侧面 |
| R05 | 部分 | 方块外观 | 草顶侧分离、木头端面。半砖沿用砖纹。更多方块与自定义模型待做 |
| R06 | 部分 | 材质包 | SD 启动载入，PNG 或 ZIP 预转换。缺运行中切换、动画和界面材质 |
| R07 | 完成 | 朝向明暗 | 四级调色板和全局昼夜系数。此项仅覆盖面方向 |
| R08 | 完成 | 天光遮挡 | 活动窗口内有直射列、六向七步衰减和昼夜变化。已测转角、封井、跨分区。窗口外只处理顶部遮挡 |
| R09 | 部分 | 方块光源 | 火把在活动窗口内六向衰减，最远 7 步，局部更新。默认四档，可选固定两档或按 32 支阈值切换。已测跨分区、隔墙、重叠和拆灯。缺窗口外光源与支撑检查 |
| R10 | 暂缓 | 平滑光照 | 评估额外顶点色与合并面拆分，测密林和洞穴后再决定 |
| R11 | 部分 | 远景雾 | 可在画质菜单开关。按日照面中心深度超过 19、27 格分两档。大面和转向时可能跳变，待真机评估 |
| R12 | 部分 | 天空与天体 | 天空渐变，昼夜切换亮度与天体颜色。缺运动轨迹、云层 |
| R13 | 完成 | 水面动画 | 每 180 ms 滚动一行水纹，双宽度测试第 16 步回到原图。水仍不透明 |
| R14 | 暂缓 | 半透明水与玻璃 | 当前不透明，需独立透明面顺序及过绘预算 |
| R15 | 完成 | 树叶镂空 | 两种树叶使用固定镂空掩码。透明处保留后方岩石的颜色和深度，相邻叶块内部仍剔除 |
| R16 | 暂缓 | 雨雪与天气粒子 | 依赖天空遮挡和粒子池，保留关闭选项 |
| R17 | 完成 | 视距设置 | FULL、32、20 三档，保守剔除完整面。[测试](../tests/p8.c)验证远处可见性、行走碰撞和拾取距离 |

## W　方块模拟、生成与世界文件

参照 [Block.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Block.c)、[BlockPhysics.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/BlockPhysics.c)、[Generator.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Generator.c)、[Formats.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Formats.c)。本地 [frontier.c](../main/frontier.c)、[高度与分区](height.md)、[存档测试](../tests/height.c)。

| 编号 | 状态 | 行为 | 当前实现或下一项验收 |
|---|---|---|---|
| W01 | 部分 | 地形生成 | 确定性种子、树、洞穴、铜矿、低地浅水与深层岩浆。缺地形预设和更多地貌 |
| W02 | 完成 | 本地建造持久化 | 本项目独立 MC1 只读、MC2 和 SV4 日志，验证重放与坏尾处理 |
| W03 | 部分 | 世界管理 | 已支持[离线 MC2 去重](height.md)与导出回读。缺设备端安全归档、存档选择与生存快照 |
| W04 | 部分 | 方块注册与属性 | 已扩展 MC2 为 7 位编号、分区缓存增加原始字节回退。新增 ICE 和 LAVA，仍需统一方块、物品与贴图映射 |
| W05 | 部分 | 重力块 | 沙子和砾石混合沉降，四列并行动画、独立锁定与双日志回放。缺跨窗口调度 |
| W06 | 部分 | 水与岩浆更新 | [双队列和五向扩散](world-simulation.md)，凝固后光照差分重建、停止、跨窗重激活与双日志回放。海绵吸水、重叠保护与回流已实现。水流采用独立的七格衰减、瀑布和断源退水，偏离 Classic 满格扩散。缺逐格计时和连续水面高度 |
| W07 | 待做 | 植物变化 | 草土变化、树苗、光照条件、周期更新 |
| W08 | 暂缓 | 爆炸与连锁反应 | 先支持多格事务和批量网格重建 |
| W09 | 暂缓 | 外部世界导入导出 | 暂无 .cw 等格式兼容，后续优先离线转换 |

## U　声音、菜单、扩展与联网

参照 [Audio.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Audio.c)、[Menus.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Menus.c)、[Model.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Model.c)、[Protocol.c](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Protocol.c)。本地 [GPIO 与控制](../README.md)、[构建选项](../main/Kconfig.projbuild)。

| 编号 | 状态 | 行为 | 当前实现或下一项验收 |
|---|---|---|---|
| U01 | 部分 | HUD 与菜单 | 标题、暂停、画质、背包、准星、状态条与海拔。诊断演示独立进入。缺语言切换 |
| U02 | 部分 | 输入与设置 | B + Menu 调光照、视距和雾，SD 保存 VIDEO.CFG。缺按键重映射与灵敏度配置 |
| U03 | 待做 | 脚步和交互音效 | 按接触材质选音效，测试并发 DMA 和音量 |
| U04 | 暂缓 | 背景音乐 | 先测 SD 读取与存档并发开销 |
| U05 | 待做 | 实体模型与动作 | 先做单个通用实体的遮挡、朝向、动画和碰撞，再扩展生存生物 |
| U06 | 暂缓 | 多人连接与同步 | 尚无联机、远端角色、聊天或地图传输，单机先行 |
| U07 | 范围外 | 桌面启动器、账号、更新器 | 掌机使用独立固件与离线资源 |
| U08 | 范围外 | 桌面插件与完整协议扩展 | 不以二进制插件或协议兼容为验收标准 |
| U09 | 范围外 | 多平台图形及窗口后端 | 保留 ESP32-S3 软件渲染和主机测试 |

## P9.1.1 兼容性回归

[创造模式加载](../tests/creative-emu.sh)加入旧水淹没出生行的虚拟 SD 卡用例。[主机测试](../tests/water.c)覆盖网格超限的备用出生窗口、单源七格、断源、跨窗口重载和瀑布。后续规则对照分别标明上游行为、项目选择和未实现部分。

## 历史排期（已由新清单替代）

[新增主机测试](../tests/next.c)覆盖 P6.1、P6.2、P7、P7.1 和 P7.2 的上述子项。[P8 测试](../tests/p8.c)覆盖画质与沙柱。[P8.1 测试](../tests/strike.c)覆盖短按、切换目标、采掘计时、十段裂纹和落沙遮挡。[P8.2 测试](../tests/title.c)覆盖菜单绘制、手臂投影和天光。[实测记录与限制](bench.md)区分主机图像、模拟器计时与真机验收。

1. **显示与编辑延迟**　检查横屏树林 P95、拆放 P99 以及跨窗口平移。对照模拟器路线补真机按键、SD 并发和 80 MHz 稳定性验证。
2. **W05 与 W06**　[P9.1 回归](../tests/gravity.c)已覆盖混合柱和海绵。后续补流体日志压缩和跨窗口调度。下一轮世界模拟优先 W07 草土与树苗随机更新。
3. **W03 和 W04**　继续分离物品、方块、贴图属性，将单列事务扩展到一般多格更新。开发期按玩法需要调整格式。

每次升级保留相同视口与路线，比较每个窗口的 DMA 帧率和 P95。目标是每窗大于 24 FPS，P95 小于 41.67 ms。模拟器数据仅代表所测路线。
