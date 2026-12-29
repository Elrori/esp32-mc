# P5 材质包导入

默认固件使用仓库 MIT 许可的程序化材质。可用 SD 卡或编译方式导入自己制作或获授权的 PNG。图块布局参考 [ClassiCube 的 Block.c](https://github.com/ClassiCube/ClassiCube/blob/master/src/Block.c)。项目不附带或下载外部游戏资源。请保留所用素材的许可和署名说明，分发镜像前核对授权。

## 无需重新编译

1. 下载 [atlas.html](https://github.com/Elrori/esp32-mc/raw/refs/heads/main/tools/atlas.html) 并用现代浏览器在本机打开。若显示源码，请保存为 HTML 文件再打开。网页不依赖外部服务。把自己的 terrain.png 拖进选图区，ZIP 需先解压。
2. 预览各材质，在数字框中调整格号，或清空以保留内置纹理。点击导出。浏览器若自动加上 (1) 等后缀，请改回 **TERRAIN.MCP**。
3. 关机，把文件放在 FAT32 卡根目录，插卡开机。两种屏幕、演示、自由建造和生存都使用同一套材质。一次启用一包。换包时在关机状态替换文件，删除文件可恢复固件内置材质。不会修改世界文件。
4. 串口日志 `atlas: SD tiles=N` 中正数是载入的图块数，0 表示无卡或无包，−1 表示无法读取或格式无效。不会读取卡上的 PNG、ZIP 或可执行代码。坏包整包拒绝，缺失的图块单独回退。

## 命令行转换

使用 Python 3 和 Pillow 9.1 或更高版本。ZIP 中须有且只有一个名为 terrain.png 的文件，可在子目录中，解压后最大 16 MiB。网页与 Python 的调色板算法不同，均生成同一格式，色彩可能略有差别。

```sh
python3 -m pip install "Pillow>=9.1"
python3 tools/atlas.py terrain.png
python3 tools/atlas.py mypack.zip out/TERRAIN.MCP --slot COPPER=35 --slot FURNACE=42
```

不写输出路径时默认在当前目录创建或替换 TERRAIN.MCP。第二个命令行示例中的格号需要根据自己的图集调整。

## MCP 二进制格式

整数均为小端。文件大小为 12 + 281 × N 字节，N 为 1–14，最大 3946 字节。前 8 字节依次为 ASCII 的 EMTX、16 位版本 1 和 16 位记录数。每条记录由 1 字节 ID、256 字节索引和 24 字节 RGB888 调色板组成。索引范围 0–7，按从下到上、每行从左到右排列。末尾为 4 字节 CRC32，覆盖此前所有字节，与 Python zlib.crc32 一致。读取时先验证总长度、版本、校验、唯一 ID 和每个颜色索引，通过后才替换材质，释放临时缓冲。逐帧渲染无需读卡。

ID 从 1 至 14 依次为 GRASS、EARTH、ROCK、SAND、LOG、PINE、GOLD、WATER、BRICK、SNOW、COPPER、FURNACE、SIDE_GRASS、LOG_END。未指定的图块使用固件内置值。

## 可选的编译内置方式

在项目根目录运行。先在带有 Pillow 9.1 或更新版本的 Python 环境转换，再在 ESP-IDF 终端构建。输入为解包后的单张 PNG。

```sh
python3 tools/atlas.py /path/to/terrain.png out/local_tiles.inc
MC_ATLAS="$PWD/out/local_tiles.inc" bash tools/build.sh square
MC_ATLAS="$PWD/out/local_tiles.inc" bash tools/build.sh landscape
```

不设置 MC_ATLAS，再运行构建脚本即可恢复内置材质。生成文件在忽略目录 out 下。只将可信转换结果作为编译输入，不能直接传入外部 C 代码。设备无需 SD 贴图包、运行时 PNG 解码或联网。

图集每行 16 个等大方形图块，按从左到右、从上到下从 0 编号。每格边长 1–256 像素，最多 256 行且不超过 16,777,216 像素。转换器使用最近邻缩放到 16×16，翻转 V 轴，每格量化到最多 8 色。启动时生成四档 RGB565 亮度。转换为不透明图块，半透明部分叠在该格非透明像素的平均颜色上。整格透明、缺行和未映射的材质保留程序化回退。P7.1 在导入后给两种树叶叠加固定镂空掩码并滚动水纹，不读取源图动画或自定义透明掩码。半砖和双半砖共用 BRICK，火把和冰块使用程序生成的内置图块。

| 名称 | 默认格号 |
|---|---|
| GRASS / SIDE_GRASS / EARTH | 0 / 3 / 2 |
| ROCK / BRICK / SAND | 1 / 7 / 18 |
| LOG / LOG_END / PINE | 20 / 21 / 22 |
| WATER / SNOW | 14 / 50 |
| COPPER / GOLD / FURNACE | 留空，按包自定义 |

用 `--slot COPPER=35` 指定自定义铜矿格号，或用 `--slot WATER=-1` 保留内置水面。可重复指定。不同作者的图集可能调整了位置。

用合成的双色图检查上下方向、透明回退、自定义格号以及无效尺寸。以下命令只运行主机测试。

```sh
python3 tests/atlas.py
gcc -std=c11 -Wall -Wextra -Werror -DMC_CUSTOM_TILES -Iout -Imain main/world.c main/render.c tests/renderer.c -lm -o out/test-atlas
out/test-atlas
```
