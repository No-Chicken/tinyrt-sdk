# 维护者：验证与契约同步

## 验证

```powershell
# TINYRT_CC 让独立复制构建测试使用明确的工具链；未提供时该编译测试可跳过。
$env:TINYRT_CC = "path/to/zig.exe"
python -m unittest discover -s tests/sdk -v
python -m unittest discover -s tests/transport -v
python -m unittest discover -s tests/package -v
python tests/flappy/run_native.py --cc path/to/zig.exe
python tests/pixel_quest/run_native.py --cc path/to/zig.exe
python tools/tinyrt.py build examples/flappy --cc path/to/zig.exe
```

源码仓库不包含构建缓存、应用包或本机工具链路径。产物保留在被忽略的 `build/` 中，发布时另作附件。

## 契约同步与来源固定

日常 new/build/pack/validate 使用随 SDK 发布的 `include/tinyrt.h` 和 `contracts/` 快照，无需核心仓库。维护者更新 ABI/包/协议契约时，显式指定核心根目录与完整 commit：

```powershell
python scripts/sync_contracts.py --core path/to/tinyrt --revision <40-character-core-commit>
python scripts/sync_contracts.py --core path/to/tinyrt --check
```

同步器验证该路径本身是 core Git 根目录、HEAD 与请求 revision 一致，四件权威契约在该提交中均为普通文件。生成内容直接读取固定 commit 的 Git blob，同时逐字节比对工作区源文件；即使设置 assume-unchanged 或 skip-worktree 也不能隐藏未提交修改。它记录 `contracts/source.json` 中的来源 revision，以及 `guest-v1.h`、`guest-gfx-v1.h`、`abi-v1.json`、`wire-v1.json` 的 SHA-256；生成的 `include/tinyrt.h` 和 `include/tinyrt_gfx.h` 必须与对应权威 guest 头逐字节相同。`--check` 校验 revision、源摘要、快照及生成头，不写文件。SDK 为这些文件固定 LF 换行，不受本机 autocrlf 设置影响。输出写前检查路径，并通过同目录临时文件与原子替换断开已有硬链接，避免改写 SDK 外共用同一文件内容的路径。

除显式更新 revision 外，普通同步也要求锁定的来源 hash 一致。同步方向始终为 core → SDK，核心构建不读取 SDK。

应用版本、ZIP 命名和兼容性注意事项见 [版本管理](../specs/version-management.md)。
