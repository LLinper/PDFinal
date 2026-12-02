# core —— 规则层

纯 C++17，**不依赖 cocos2d-x**，不读文件、不联网、不开线程、不打印。整个游戏的规则都在这一个模块里。

## 目录

```text
core/
├─ include/core/   对外头文件（game / net / tests 只 include 这里）
└─ src/            实现（外部不可见）
```

## 只做三件事

- **算**：伤害、护盾、状态、治疗、抽牌、能量、回合推进、胜负。
- **存**：一份可整块拷贝的战斗状态（`BattleState`）。
- **报**：把"刚刚发生了什么"编成事件（`Event`）交给表现层。

## 边界（红线）

| 不许 | 为什么 |
|---|---|
| `#include "cocos2d.h"` | 规则层必须能在没有窗口、没有 GPU 的机器上跑测试 |
| `std::string` / `std::vector` / 指针 / `float` 进状态 | 整包要能 `memcpy`，联机直接发字节 |
| 读写文件、socket、`time()` | 不可复现，联机两边的随机会对不上 |
| 在 core 里画图 / 读键盘 | 那是 `game/` 的事 |
| 把派生值（攻击力 + 加成）缓存进状态 | 会出现两个真相 |

## 待填清单

- [ ] `include/core/` 头文件：类型、`World`、`Event`、内容表声明
- [ ] `src/` 实现：五阶段推进、伤害八步、牌堆、遗物时机
- [ ] 内容表：4 角色 × 8 张牌、3 个遗物、敌人招式（数值填完冻结）
- [ ] 让 `tests` 能链接并跑到第一条用例

## 自检

```powershell
Select-String -Path core\*.cpp,core\*.h,core\include\core\*.h -Pattern 'cocos2d|std::string|std::vector'
```

无输出才算干净。

接口细节见 [../docs/01_接口约定.md](../docs/01_接口约定.md)，规则细节见 [../docs/02_设计定稿_规则与实现方案.md](../docs/02_设计定稿_规则与实现方案.md)。
