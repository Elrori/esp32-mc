# P5.5 · ClassiCube 交互与帧率计划

基于 [P5](https://github.com/Elrori/esp32-mc/tree/95534876dc408fb3f4fa7f31080826d0b73c4608) 对照 ClassiCube 的 [25a9f75](https://github.com/ClassiCube/ClassiCube/tree/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src)。只对照行为，沿用本项目 C 软件渲染器、按键和独立生存规则。

## 目标与取舍

以两种屏幕每个 5 秒采样窗口的 DMA 完帧率 **大于 24 FPS** 为目标。同时检查 P95 帧间隔是否低于 41.67 ms。均值和尾延迟分别报告。P5 横屏首窗 24.82 FPS、P95 42.058 ms，平均渲染 39.270 ms，LCD 31.089 ms。渲染与传输可重叠，不能相加。保留 120×120 和 160×120 视口、2 倍输出、深度缓冲及原视距，不靠降低分辨率或跳帧达标。

| 优先级 | 参照源码 | P5 差异 | 本阶段决策与验收 |
|---|---|---|---|
| A1 | [MapRenderer](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/MapRenderer.c)、[Builder](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Builder.c) | 已有分区剔除和合并面，软件扫描转换占用较高 | 减少重复投影和扫描线计算，使用原版 P5 画面与深度作逐像素回归 |
| A2 | [Picking](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Picking.c)、[SelOutlineRenderer](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/SelOutlineRenderer.c) | 只有绿点和进度条 | 仅画命中的一面，深度遮挡、近面裁剪、分段裂纹，避免全屏后处理。不改判定距离 |
| A3 | [EntityComponents](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/EntityComponents.c) | 水与空气运动相同 | 在已有水域增加阻力、下沉、按住 A 上浮，20 Hz 更新。检查出水与干地跳跃。暂不改种子地形 |
| A4 | [InputHandler](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/InputHandler.c) | 连续挖掘已有重复射线检测 | 复用帧内命中，提交时仍由后台复核。切换目标重置进度 |
| B | [Physics](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Physics.c) | 只有整格碰撞 | 半砖、台阶、可配置摩擦力等到方块形状表贯通网格、射线和碰撞后一起做，避免自动爬上完整墙体 |
| B | [HeldBlockRenderer](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/HeldBlockRenderer.c) | 没有手持模型和挥动动画 | 之后先试小面积动画和限量粒子，在实机测量填充成本 |
| C | [Lighting](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/Lighting.c)、[EnvRenderer](https://github.com/ClassiCube/ClassiCube/blob/25a9f75c0edaa71efaf987be6d7ea6a4755fa422/src/EnvRenderer.c) | 全局昼夜加朝向亮度，水不透明 | 暂缓透明排序、平滑光照和云层。优先评估按块采光和局部更新，防止合并面数量激增 |

## 验证顺序

1. 主机四场景固定相机与随机视角，对比原始 RGB565 和倒深度。单独验证新增效果，含遮挡和视口边界。运行 ASan/UBSan。
2. esp-emu 双屏保持 P5 河谷路线，记录三窗 FPS、P95、渲染和 LCD 时间。额外测试方屏种子 731 生存视角，区分演示和交互结果。
3. 实机在出生区、树林、洞穴、水边分别测量转身、持续挖掘、跨区块和 SD 写入。出现连续超预算时先停用裂纹，保留选中面与进度条。涉及远景质量的调整另做 A/B 验证。模拟器数据不替代实机验收。
