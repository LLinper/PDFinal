# K2b 联机遗物夹具修复与 PR #29 回归

2026-12-22 · B · ChatGPT / Codex

## 范围与原因

- B 基线：`feat/v02-content-adventure@81d9316`；A 审核目标：PR #29 `feat/reward-skip@6666e9d`；C 集成目标：`feat/lan-chapter-v2@a75eb4d`。三方临时合并基线为 `9f96776`。
- K2b 将内容表遗物数扩为 6，但玩家持有容量仍为 4；旧 `tests/test_lan_battle.cpp::Config()` 遍历所有遗物，可能越界写入。此前 B 不跨模块修改 C 夹具；A 在 PR #29 提出由 B 修复，负责人本次明确授权仅修改该夹具。
- 循环条件增加 `player.relicCount < kMaxRelics`，仍从 ID 0 开始，当前恰保留原 ID 0–3。未修改内容表、生产代码、接口、网络协议、对战种子/敌人及烟测判据。C 的生产场景容量修复已在 `a75eb4d`。

## 实测（Windows MSVC / Win32）

| 副本 | Debug | Release | LAN 烟测（两种配置均通过） |
| --- | --- | --- | --- |
| B + 单行修复 | 124 run / 19653 checks | 124 run / 19653 checks | Handshake、Battle、Disconnect |
| A+C+B + 单行修复 | 132 run / 20133 checks | 132 run / 20133 checks | Handshake、Battle、Disconnect、Chapter、ChapterLoss、RewardDrop、ReadyDrop |

两种副本、两种配置均成功构建 `tests.vcxproj`，0 placeholders、0 failed checks。所有 20 次双进程本机 TCP 烟测通过；Battle 匹配 9 份序列化快照，`result=victory steps=8 events=48`；Disconnect 确认 `disconnected`。三方 Chapter 匹配 17 个阶段，终态 `node=6 phase=4 checksum=6767f78d hp=57,70 rounds=6`；其余章节失败及掉线判据均保持通过。

## 审核结论与剩余边界

此前 VS 审核中暂缓的 Battle / Disconnect 联机夹具问题已在独立副本复测关闭。结合此前 PR #29 奖励跳过、路线分支、原生 Debug 场景烟测结果，技术审核建议通过。此次仅重建测试工程，未重新构建游戏或补做双机人工 GUI 验收；后者仍按原集成计划执行。正式工作区未修改，未提交、推送、批准或合并 PR；补丁交由 B 在原开发分支应用、复测、提交，审核意见交由审核人提交。
