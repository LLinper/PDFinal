# PDFinal 骨架审核记录

- 审核人：张
- 审核日期：2026-12-06
- 审核对象：skeleton，4f180b089e11b60a0cd88d3444e83bca61600511
- 依据：README §六、docs/01、tests/README、proj.win32/README
- 结论：暂不批准合并，待接口缺项澄清或修复、Windows 本机复验及 Git 差异核验。

## 十条红线

| 条目 | 结论 | 依据 |
|---|---|---|
| 1 | 通过 | core 源文件无 cocos2d 依赖 |
| 2 | 通过 | Battle.h、Run.h 使用定长数组和整数等字段，快照有 trivially copyable 编译期检查；内容表名称指针不进入状态 |
| 3 | 通过 | ActorState 保存基础攻击力，无遗物加成缓存、无 alive 冗余字段 |
| 4 | 静态通过 | World 状态私有，查询为 const，目前 Step 仅返回 InternalError；真实写入待实现复查 |
| 5 | 部分待验证 | 无浮点伤害或 rand 调用，但 Rng 声明未见，参见 A01 |
| 6 | 待验证 | CardFaceDamage 和 PreviewDamage 是占位，尚无实际伤害逻辑 |
| 7 | 骨架通过 | 七个主题用例均注册为空占位，符合 tests/README 明文要求；并非规则测试通过 |
| 8 | 骨架通过 | Content.cpp 使用 constexpr 表、有效 count 为 0，并有容量断言，无按卡号硬编码 |
| 9 | 不通过 | docs/01 §9 Rng 声明缺项；另有 MapNode 默认值风险 A02 |
| 10 | 待核验 | ZIP 仅见 third_party/README，不能据此确认 Git 历史无修改 |

## 头文件逐项对照

| 契约 | 代码位置 | 结果 |
|---|---|---|
| §2、§3.1 基本类型、容量 | core/include/core/Types.h | 文档列出的类型与容量一致 |
| §3.2、§3.3 状态、阶段 | Battle.h、Types.h | 字段、枚举、容量一致；运行时不变量待实现 |
| §4 命令、错误码、结果 | Battle.h、Types.h | 声明一致；优先级和事务性待实现 |
| §5 事件 | Battle.h | 十类事件、字段与类型一致 |
| §6.1 战斗入口 | Battle.h | 签名一致，当前无效 World 的占位行为符合契约 |
| §6.2 伤害预览 | Battle.h | CardFace、DamagePreview、两个 const 方法一致 |
| §6.3 冒险 | Run.h、Types.h | 字段与方法签名一致；MapNode 空后继默认值见 A02 |
| §7 快照 | Battle.h、Run.h、Types.h | 快照声明、版本及可拷贝断言具备；校验和恢复待实现 |
| §8 数值约定 | Types.h | 整数与上限常量具备；取整待实现 |
| §9 随机 | core/include/core、core/src | Rng 声明缺失，状态已有 rngState |
| §10 内容表 | Content.h、Content.cpp | 内容类型、表声明、计数与占位定义具备；真实内容校验待实现 |
| §11 工程模块 | core/src、proj.win32 | 五模块及 core/net/tests 工程具备；game 按计划后补 |
| §13—14 联机、编码 | net、proj.win32 | net 为占位；协议与序列化行为待实现 |

## 问题清单

- A01（需澄清或补齐）：docs/01_接口约定.md:480–487，core/include/core/Core.h:10–14 及整个 core 目录未见 Rng 类型与 Next/Range 声明。涉及红线 9、后续红线 5。建议明确 Rng 属公共或内部接口并补声明，或同步文档；不要求此轮提前实现随机算法。
- A02（低优先级风险）：core/include/core/Run.h:23 的 next[2]{} 默认均为 0；docs/01 §6.3（375–379）约定 0xFF 表示无后继。nextCount=0 时暂无有效后继，尚不能断定运行时错误；请确保实际构建地图时填充正确哨兵，或调整默认值。

## 辅助独立编译与运行（实际执行，Linux GCC，非 Windows MSVC）

在独立临时复制目录中执行：

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -Icore/include -Inet core/src/*.cpp net/*.cpp tests/*.cpp -o tests-run
./tests-run
```

原始版本：
```text
PLACEHOLDER damage
PLACEHOLDER poison
PLACEHOLDER deck
PLACEHOLDER turn
PLACEHOLDER snapshot
PLACEHOLDER adventure
PLACEHOLDER protocol
Tests: 7 run, 7 placeholders, 0 checks, 0 failed checks
退出码：0
```

因为原始用例无断言，在临时副本 tests/test_turn.cpp 中加入 TestRunner.h 和 CHECK(false)，重新编译运行：
```text
PLACEHOLDER damage
PLACEHOLDER poison
PLACEHOLDER deck
FAIL tests/test_turn.cpp:2  false
PLACEHOLDER snapshot
PLACEHOLDER adventure
PLACEHOLDER protocol
Tests: 7 run, 6 placeholders, 1 checks, 1 failed checks
退出码：1
```

恢复文件并重新编译：
```text
PLACEHOLDER damage
PLACEHOLDER poison
PLACEHOLDER deck
PLACEHOLDER turn
PLACEHOLDER snapshot
PLACEHOLDER adventure
PLACEHOLDER protocol
Tests: 7 run, 7 placeholders, 0 checks, 0 failed checks
退出码：0
```

## Windows 本机复验

- MSBuild 版本及 SDK：
适用于.NET Framework MSBuild 版本 18.12.3-1.26559.12+8df097b6f
18.12.3.55912

- 干净目录构建命令与完整输出：

构建命令：
git worktree add --detach ../PDFinal-review-clean 4f180b0

完整输出：
Preparing worktree (detached HEAD 4f180b0)
HEAD is now at 4f180b0 feat: submit expanded Win32 skeleton sources

- 原版 tests.exe 输出及退出码：
PLACEHOLDER damage
PLACEHOLDER poison
PLACEHOLDER deck
PLACEHOLDER turn
PLACEHOLDER snapshot
PLACEHOLDER adventure
PLACEHOLDER protocol
Tests: 7 run, 7 placeholders, 0 checks, 0 failed checks

$LASTEXITCODE: 0

- 临时 CHECK(false) 后重建输出、失败信息及退出码：
临时构建：
#include "TestRunner.h"

void Test_Turn_Placeholder() {
    CHECK(false);
}

重建输出：
PLACEHOLDER damage
PLACEHOLDER poison
PLACEHOLDER deck
FAIL D:\PDFinal\tests\test_turn.cpp:4 false
PLACEHOLDER snapshot
PLACEHOLDER adventure
PLACEHOLDER protocol
Tests: 7 run, 6 placeholders, 1 checks, 1 failed checks

$LASTEXITCODE:1

- 恢复源码重建输出及退出码：
重建输出：
PLACEHOLDER damage
PLACEHOLDER poison
PLACEHOLDER deck
PLACEHOLDER turn
PLACEHOLDER snapshot
PLACEHOLDER adventure
PLACEHOLDER protocol
Tests: 7 run, 7 placeholders, 0 checks, 0 failed checks

$LASTEXITCODE:0

- third_party Git 差异核验：
git diff --name-status 7833ed2...4f180b0 -- third_party/命令运行无输出，git无差异。


