# app.json、资源与字体

## app.json

```json
{
  "app_id": "demo.example",
  "title": "Example",
  "version": 1,
  "abi_version": 1,
  "permissions": 15,
  "memory_pages": 2,
  "budget": 100000,
  "sources": ["main.c"]
}
```

| 字段 | 约束 |
|---|---|
| `app_id` | 1..31 字节 ASCII `[a-z0-9._-]` |
| `title` | 1..63 字节严格 UTF-8，不含 NUL，英文与默认应用显示名 |
| `titles` | 可选。应用大厅的 `zh`、`ja`、`ko` 显示名，使用后最低 Level 为 5。 |
| `version` | 1..4294967295 的整数；同 ID 的不同包会直接替换旧包并保留存档，设备不要求递增，上架要递增 |
| `abi_version` | 当前只能为 1 |
| `permissions` | 位掩码。DRAW=1、INPUT=2、STORAGE=4、CLOCK=8、AUDIO=16、HAPTIC=32、MIC=64、SENSOR=128、SYSTEM=256、ACCESSORY=512、NETWORK=1024、WIFI_CONFIG=2048、REMOTE_INPUT=4096、PEER=8192（Level 13）。 |
| `min_api_level` | 可选。SDK 取此值和导入、权限、字库及翻译要求的最高 Level，基线为 1。 |
| `graphics` | 可选。immediate、raster 或 framebuffer，默认 immediate。 |
| `memory_pages` | Level 1–3 为 1..16，Level 4–5 为 1..20。每页为 64 KiB。 |
| `budget` | 解释器每回调的指令预算。Level 1–3 为 1..100000，Level 4–5 为 1..125000。S31 AOT 使用时间守卫。 |
| `sources` | 1..64 个不重复的本地 `.c` 相对路径 |
| `assets` | 可选：资源文件的相对路径、按顺序转换的 PNG/WAV 列表，或 null |
| `font` | 可选。用应用目录内的 TTF/OTF 生成自带字库，可声明任意字号和多套字体，使用后最低 Level 为 11。 |
| `defines` | 可选：最多 32 个 C 标识符到整数的映射，值为 -2147483648..4294967295 |

当前只支持section包格式1；应用`version`整数与平台版本独立。

拒绝未知字段、重复 JSON 键、用 bool/小数代替整数、越界值和逃出应用目录的路径。编译器按代码和 16 KiB 栈选择初始内存，最大内存受清单限制。完整包没有单独的单包上限，资源计入总长；`pack` 只做 16 MiB 格式检查，安装时以目标宿主 HELLO 公布的包库数据区为准（S31 V2 为 3960 KiB）。更新同一应用需要再有一段同样大小的连续空闲区，超过数据区一半的包需先卸载再安装。使用 Level 4 扩展配额时须声明 `"min_api_level": 4` 或更高。宿主另行检查运行时总内存。

### 中文与多语言（Level 5）

应用大厅名称可用 `"titles": {"zh": "水流模拟器"}` 提供翻译。当前系统语言无对应译文时显示 `title`。每个译文最多 63 个 UTF-8 字节，至少一项非空。该字段不改变应用 ID。

### 自带字体（Level 11）

应用需要的字形全部随包分发，存放在应用分区，不占固件空间。加字号、加字体或改文案只需重新打包，不需要更新固件或 SDK。

```json
"font": {
  "source": "fonts/NotoSansSC-Medium.ttf",
  "license": "fonts/OFL.txt",
  "sizes": [24],
  "faces": [
    {"px": 48, "chars": "0123456789:"},
    {"px": 16, "family": 1, "source": "fonts/pixel.ttf", "license": "fonts/pixel-OFL.txt", "chars_file": "hud.txt"}
  ]
}
```

每个字号是一组 `(family, px)`，各自只存自己的字：

- `sizes`：默认字体（family 0）的字号列表，12–96，按自动规则收字：源码中的非 ASCII 字符串字面量、`i18n/strings.csv`、可选的 `chars_file` 和可打印 ASCII。
- `faces`：逐个声明字号。写了 `chars` 或 `chars_file` 的字号只存这些字；都不写时按自动规则收字。`family` 为 0–15，非 0 字体可用自己的 `source` 和 `license`。
- 最多 16 个字号（含标题字号），总长不超过 512 KiB。大字号建议用 `chars` 限定实际用到的字。

绘制时用 `TR_FONT(family, px)` 选择字号，例如 `draw_text_box(..., TR_FONT(1, 16), ...)`；直接写 18/24/36/48 等同默认字体。包里没有该字号时，宿主用最接近的系统字号绘制。打包结果会列出每个字号的字形数量、位图大小和源字体缺失的字符。发布时 `license` 必填，SDK 将所有字体许可附入 `LICENSES.md`。

应用大厅和安装确认页用包内默认字体的 28 px 字号显示名称，与「添加应用」共用系统行高和基线。声明 `font` 后，SDK 自动从 `title` 和 `titles` 收集标题字形。自动生成的 28 px 标题优先使用 SDK 随附的 Noto Sans CJK KR Medium 子集（覆盖可打印 ASCII 与示例标题），缺字时从应用的 `font.source` 补齐。

只需要大厅标题时，可用 `"font": {"charset": "titles"}`。在此配置中指定 `source`，或用 `sizes` / `faces` 显式声明默认字体的 28 px 字号，SDK 会优先使用应用指定的字体，并从随附子集补充缺少的标题字形。两种字体都缺字时，打包会报出需要补齐的 Unicode 码点。未提供包内字体时，大厅用系统字体显示标题，缺字时依次回退到默认名称和应用 ID。

声明 `font` 的包最低为 Level 11，需要固件 0.4.22 及以上。

应用可在 `i18n/strings.csv` 提供 `key,en,zh,ja,ko` 五列。构建时生成 `tinyrt_strings.h`，在源码包含后用 `tr(STR_HELLO)` 读取 `hello` 的当前系统语言文案，缺少的翻译回退到英语。应用也可以直接读取 `tinyrt_sys_info_v5_t`。翻译表会自动提高包级别到 Level 5，字库提高到 Level 11。

Level 5 可在文本框的对齐字段加入 `TINYRT_TEXT_WRAP`，并用 `text_measure` 取得宽、高和行数。仅使用换行时在 `app.json` 显式声明 `"min_api_level": 5`。Level 5 也支持 8 KiB 单块存档，具体返回值见 [API 参考](api.md)。

Windows 自带的 runner 支持用 `run <应用目录> --locale zh` 预览语言和包内字形。使用另行构建的 runner 时传入 `--runner <路径>`。桌面排版与设备可能有差异，`text_measure` 在无宿主回调的 runner 上返回 −2。

### 图像和音频资源

字符串形式的 `assets` 原样打包文件。列表形式按顺序拼接图像和声音，例如：

```json
{
  "assets": [
    "background.png",
    {"path": "art/hero.png", "format": "index8", "name": "player"},
    "audio/click.wav"
  ]
}
```

PNG 默认生成小端 RGB565（忽略透明度）。`index8` 输出逐像素索引，后接小端 RGB565 调色板。索引 0 表示透明，最多使用 255 个不透明颜色。以 0 为透明索引的调色板 PNG 保留原有索引顺序。其他 PNG 按像素首次出现的颜色分配索引，alpha 小于 128 的像素透明。PCM WAV 支持 8、16、24、32 位采样，混合声道并线性重采样到 16 kHz 单声道 PCM16。WAV 条目可设置 `"clip": "effect"` 去除首尾静音、截取至多一秒，并将末尾 10 ms 淡出。

`build` 会生成 `build/assets/<摘要>/resources.bin` 和 `assets_generated.h`。在 C 源码中使用 `#include <assets_generated.h>`，即可引用如 `ASSET_PLAYER_OFFSET` 和 `ASSET_PLAYER_LENGTH` 的字节偏移及长度。图像还提供 `WIDTH`、`HEIGHT`，索引图另提供 `PALETTE_OFFSET`、`PALETTE_COUNT`。修改素材或顺序后重新执行 `build`，再预览或打包。

`asset_read(offset,ptr,len)`在init/event中只读当前包资源，每次最多4096字节；尚无通用私有文件系统API。每个应用可保存 16 个 i32 KV 槽，Level 4 可保存 24 个槽，并新增最多 2048 字节的私有 blob。guest 不能依赖 WASI/libc、构造器或耗尽预算来让出执行；长任务需主动分片并成功返回。

当前 core 将普通 KV 保存尝试按 manager 全局五秒合并，正常停止强制刷新；`kv_set` 成功只表示 RAM 更新，突然断电可能丢失未持久化变化。故障回调不会获得 stop 补救机会。正常停止及重启是节流例外，应用仍应只保存有意义的变化。

当前固定的 core 支持 `draw_round_rect`、`draw_arc` 和单行 `draw_text_box`；文本框可选择 18/24/36/48 号字体与左/中/右对齐。旧 core 会拒绝尚不支持的导入，包信封通过不能证明图形兼容。普通 clear/rect/text 应用仍可使用原接口。

可选 `int32_t tinyrt_stop(void)` 用于正常离场前的有界保存；省略该定义的旧应用仍可构建。支持它的宿主在初始化成功后最多调用一次，失败或断电不保证调用；返回成功才提交变化的 KV，随后销毁实例。它不是 guest 主动退出接口。Zig 0.13 通过头文件的 Wasm `export_name` 属性导出已定义回调，Clang 同时使用 `--export-if-defined`。
