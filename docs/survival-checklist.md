# esp-mc 开发与验收清单 · P9.2.1

从 P9.2 起，按本页决定玩法和排期。[ClassiCube 旧清单](classicube-checklist.md)保留已完成工作和历史编号。过去用 Classic 的方块行为直接验收生存模式，导致满格洪水和持续排水的海绵也曾被视为达标。现在逐项核对玩家实际得到的结果，旧清单的完成状态不自动继承。

## 参考分工

| 领域 | 先查哪里 | esp-mc 如何取舍 |
|---|---|---|
| 世界模拟 | Mineclonia 的方块定义与事件，Luanti 的液体、照明、碰撞与更新调度 | 分开记录规则和实现。先验证有限供水、断源、边界、重载，再测开销 |
| 生存玩法 | Mineclonia 的物品、玩家、实体和地形模块 | 核对配方、前置条件、消耗、产物和失败路径。项目已有临时值逐项复查 |
| 移动与交互 | ClassiCube 的 AABB、台阶、射线与输入，Mineclonia 的玩家状态 | 复用几何思路。疾跑、潜行、采掘耗时和掉落按生存规则验收 |
| 引擎与画面 | ClassiCube 的网格、视锥、可见面与内存管理 | 继续用 C 实现软件渲染、分区更新与 RGB565 输出 |
| 硬件与持久化 | ESP-IDF、掌机实测、项目自己的 MC2 与 SV4 | 保持两种面板、8 MiB PSRAM 和本地构建。单独测模拟、SD 同步与帧间隔 |

优先采用已明确的项目玩法。上游有差异时记录差异、采用原因和测试，再决定是否接受简化。性能不足先限制每批工作量、缓存和显示距离，不能悄悄改变掉落、资源消耗或供水范围。运行时保持 C，不引入 Lua 虚拟机。

### 追溯依据

- [ClassiCube 客户端](https://github.com/ClassiCube/ClassiCube/tree/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src)用于工程参考。其 [Classic 水流](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/BlockPhysics.c#L370-L417)会让新水格继续传播。
- [Mineclonia 主项目](https://codeberg.org/mineclonia/mineclonia)的本次核对使用[固定镜像版本](https://github.com/mineclonia-mirror/mineclonia/tree/c3a78909bca3e3b821b4d75d19aa8dfccd59f541/mods)。[液体定义](https://github.com/mineclonia-mirror/mineclonia/blob/c3a78909bca3e3b821b4d75d19aa8dfccd59f541/mods/ITEMS/mcl_core/nodes_liquid.lua#L10-L186)给水和岩浆分别指定 7 和 3，岩浆关闭再生。[接触凝固](https://github.com/mineclonia-mirror/mineclonia/blob/c3a78909bca3e3b821b4d75d19aa8dfccd59f541/mods/ITEMS/mcl_core/functions.lua#L5-L36)区分源头、流动和上下关系。[海绵](https://github.com/mineclonia-mirror/mineclonia/blob/c3a78909bca3e3b821b4d75d19aa8dfccd59f541/mods/ITEMS/mcl_sponges/init.lua)有干湿状态。
- [Luanti 液体更新](https://github.com/luanti-org/luanti/blob/94e22d857e14b69528fa14e865d935353abc5cd8/src/servermap.cpp#L943-L1150)处理邻居供给、可再生属性和水位。esp-mc 使用独立的位图队列，再生额外要求水平源和有效底面。下表未完成项的模块名是后续检查入口。

## P9.2 世界模拟

勾选只表示该行限定的用例通过。未勾选行说明已有行为和需要验证的差距。

- [x] **F01 水平衰减** 单源平地覆盖 113 格，最远 7 格，堵源退去。瀑布落地重新计算。[水流测试](../tests/water.c)
- [x] **F02 水源再生** 同层两个源、有效底面、无海绵保护时补源。2×2 对角放水，覆盖一角再拆掉可重新补齐。空气、火把和下半砖不能充当底面。[再生测试](../tests/springs.c)
- [x] **F03 有限岩浆** 平地 3 格、含源 25 格。落地重新扩散，断源回退。两个岩浆源之间仍为流动岩浆。沿用 1.5 秒节拍。
- [x] **F04 保存与重载** MC2 压缩保留源头、横流、落流，SV4 重载后无源岩浆会退。旧的整格液体记录按源保留。[回归入口](../tests/run.sh)
- [x] **F05 凝固产物** 水接触岩浆源或流动岩浆分别生成黑曜石、圆石。岩浆在水上方时下方生成石头。[回归](../tests/cooling.c)覆盖两种更新顺序、玩家避让、工具、掉落与存档。铜镐采黑曜石为本项目临时规则，P11 复核。
- [ ] **F06 干湿海绵** 当前保留 Classic 的 5×5×5 持续保护，浆果加砾石配方为临时方案。改为吸水后变湿，湿海绵不继续吸水，烘干后能再用。测试取下、重载、邻池回流。
- [ ] **F07 流向和水面** 现有水位只影响供给。补近处落差选择和四角高度，测试台阶、拐弯、分区接缝及浸水视角。
- [ ] **F08 重力** 已有混合柱结算和四列动画。对照 ENTITIES/mcl_falling_nodes 检查逐块碰撞、穿液、支撑消失与跨窗暂停。
- [ ] **F09 边界与日志** 窗口外供水暂不纳入计算。测试源头出窗再返回、容量保护、反复引流的写入量。减少仅等级变化的重建及写卡。

## 后续阶段

| 编号 | 状态 | 参考入口 | 项目现状与下一项验收 |
|---|---|---|---|
| P9.3 植物 | 待做 | ITEMS/mcl_core、mcl_trees、mcl_farming | 定种子测试照明与遮光下的草土变化、树苗空间不足、树叶失去支撑。随机更新须有每帧预算 |
| P9.4 光照 | 部分 | Luanti 光照、ITEMS/mcl_torches | 已有竖井侧光和火把。测试岩浆照明、遮挡撤除、昼夜与植物联动 |
| P10 背包与合成 | 部分 | ITEMS/mcl_crafting_table、mcl_core | 列表制作改为随身 2×2、工作台 3×3。测错位配方、拆分、满包和取消后物品守恒 |
| P11 工具与掉落 | 部分 | ITEMS/mcl_tools、mcl_core | 自动选镐改为手持工具。测错误工具、硬度、耐久归零、掉率和拾取溢出 |
| P11 熔炉 | 部分 | ITEMS/mcl_furnaces | 单窑计时改为各炉独立输入、燃料和输出。测断燃料、输出满、重载和拆炉 |
| P12 玩家 | 部分 | PLAYER/mcl_hunger、mcl_player、mcl_death_drop、CORE/mcl_damage | 现有 12 点体力为临时值。测饥饿、饱和、运动消耗、恢复、溺水、死亡与重生 |
| P13 生物 | 待做 | ENTITIES/mcl_mobs、mobs_mc | 先限量生成被动动物，再测敌对生成、避障、攻击冷却、掉落和卸载 |
| P14 世界生成 | 部分 | MAPGEN 与自研分区缓存 | 保留 384 格高度。增加生物群系、洞穴、矿脉和结构。比较不同加载顺序下同种子边界 |

## 每次提交怎么验收

1. 写明规则来源、固定版本、esp-mc 选择和未覆盖的分支。新增玩法提供可重复的小场景，含失败路径。
2. 跑主机 ASan 和 UBSan，覆盖生存、创造、重载与存档工具。检查增量网格和完整重建一致。
3. 本地生成方屏 80 MHz、横屏 80 MHz、横屏 40 MHz 三个合并镜像并验哈希。河谷各窗目标大于 24 FPS，P95 小于 41.67 ms。
4. 另跑变化中的游戏场景。记录模拟器、真机、是否插卡及最大停顿，不能用静止视角或河谷巡航代替世界模拟实测。见[测试记录](bench.md)。
