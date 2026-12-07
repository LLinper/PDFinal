# PDFinal 内容表与接口审核记录

- 审核日期：2026-12-07
- 审核对象：[`docs/content-tables-1207` 的 `3272829`](https://github.com/LLinper/PDFinal/commit/3272829693518bbe158922c9e4e73c9c49cd42ca)
- 对照版本：`main` 的 `1ca87c8`
- 结论：建议先处理 A01、A02，再合并供战斗和界面引用。A03～A05 建议在填写内容表前一并修正。

本轮覆盖 README、规则与接口文档、五张 CSV 和三个公共头文件的变更。最新提交已把单机节点统一为战斗、宝箱、首领三类，并明确联机两台机器各用完整战场界面。这两项文档修订通过。

## 1. 问题清单

| 编号 | 级别 | 位置 | 现象与建议 |
|---|---|---|---|
| A01 | P1 | [接口约定 §6.2](https://github.com/LLinper/PDFinal/blob/3272829693518bbe158922c9e4e73c9c49cd42ca/docs/01_%E6%8E%A5%E5%8F%A3%E7%BA%A6%E5%AE%9A.md#L370)、[Battle.h](https://github.com/LLinper/PDFinal/blob/3272829693518bbe158922c9e4e73c9c49cd42ca/core/include/core/Battle.h#L201) | 文档新增 `SupportPreview` 和 `World::PreviewSupport`，头文件没有对应声明，实际调用编译报 C2039。补齐公开声明与骨架定义前，先区分玩家选择的目标和要预览的受益者。以守卫「盾击」为例，选的是敌人，加盾对象是自己。如果第一段攻击打死最后一个敌人，后续护盾会按终局规则跳过，预览也应给出相同结果。 |
| A02 | P1 | [Content.h](https://github.com/LLinper/PDFinal/blob/3272829693518bbe158922c9e4e73c9c49cd42ca/core/include/core/Content.h#L130)、[07 敌人表](https://github.com/LLinper/PDFinal/blob/3272829693518bbe158922c9e4e73c9c49cd42ca/docs/07_%E6%95%8C%E4%BA%BA%E8%A1%A8.csv#L11) | 首领要在二阶段循环第 4～6 招。目前 `intentCount` 是第一阶段长度，`phaseIntentFrom` 是第二阶段起点，缺少末尾位置。定长数组中空槽的默认 ID 为 0，而 0 也是合法招式 ID。建议增加第二阶段长度，或将 `intentCount` 改为总长度并用 `phaseIntentFrom` 分段。契约应列清两阶段各自的有效范围。 |
| A03 | P2 | [Content.h 目标枚举](https://github.com/LLinper/PDFinal/blob/3272829693518bbe158922c9e4e73c9c49cd42ca/core/include/core/Content.h#L27)、[IntentDef 默认目标](https://github.com/LLinper/PDFinal/blob/3272829693518bbe158922c9e4e73c9c49cd42ca/core/include/core/Content.h#L122)、[接口约定 §10](https://github.com/LLinper/PDFinal/blob/3272829693518bbe158922c9e4e73c9c49cd42ca/docs/01_%E6%8E%A5%E5%8F%A3%E7%BA%A6%E5%AE%9A.md#L625) | 当前注释仍把敌人视角的 `SingleAlly` / `AllAllies` 解释成玩家，`IntentDef` 也默认 `SingleAlly`。新契约及敌人表则明确敌招打玩家用 `SingleEnemy` / `AllEnemies`。同步注释与默认值，敌人表中的每招显式填写目标。 |
| A04 | P2 | [接口约定 §6.3](https://github.com/LLinper/PDFinal/blob/3272829693518bbe158922c9e4e73c9c49cd42ca/docs/01_%E6%8E%A5%E5%8F%A3%E7%BA%A6%E5%AE%9A.md#L466) | `EnterNode` 的拦截条件只写了战斗胜利后待领奖，新宝箱却在进入时就标为 `cleared`。按字面实现可能跳过必领的遗物。建议统一规定：只要 `reward.pending` 为真，就拒绝进入后继；成功领取后再放行。 |
| A05 | P2 | [04 卡表第 30 行](https://github.com/LLinper/PDFinal/blob/3272829693518bbe158922c9e4e73c9c49cd42ca/docs/04_%E5%8D%A1%E8%A1%A8.csv#L30) | 守卫「横扫」当前写每个目标 `4 + 2 = 6`。守卫基础直伤为 6，倍率 60% 向下取整得 3，加初始遗物 2 后应是 `3 + 2 = 5`。修正卡表，界面数值继续由共用伤害计算产生。 |

## 2. 原有接口缺口

[单机规则](https://github.com/LLinper/PDFinal/blob/3272829693518bbe158922c9e4e73c9c49cd42ca/docs/02_%E8%AE%BE%E8%AE%A1%E5%AE%9A%E7%A8%BF_%E8%A7%84%E5%88%99%E4%B8%8E%E5%AE%9E%E7%8E%B0%E6%96%B9%E6%A1%88.md#L357)规定战后剩余血量进入下一战，[PlayerSetup](https://github.com/LLinper/PDFinal/blob/3272829693518bbe158922c9e4e73c9c49cd42ca/core/include/core/Battle.h#L164)当前没有字段接收 `RunState.hp`。实现冒险流程前，需补出从 `MakeBattleConfig()` 到 `World::Create()` 的起始血量传递方式。建议单机明确传入剩余血量，联机开战按满血建局。

## 3. 验证记录

- 对 `22875fc` 的干净副本执行了 Visual Studio 2026、`Debug|Win32` 构建。结果为 0 警告、0 错误，`tests.exe` 退出码为 0。
- 将 `22875fc` 与 `3272829` 对照，后者仅修改规则文档。涉及项目构建的源码、工程配置和五张 CSV 与已验证版本一致。
- 编译临时调用 `World::PreviewSupport(0, 0, 0)`，MSVC 报 C2039，确认 A01 缺的是公开成员声明。
- 五张 CSV 的结构核对通过。四个角色各有 8 种卡，初始牌组各 10 张。地图 8 个节点，四条可选路线均可到达首领。三件宝箱遗物分别覆盖战斗开始、出牌、回合结束。
- 按整数取整规则重算卡表中标注的攻击值，发现 A05 一处差异。

```text
Tests: 7 run, 7 placeholders, 0 checks, 0 failed checks
```

以上构建结果验证了工程骨架可用。战斗结算、宝箱领奖和联机同步仍需在有实际实现后验证。

## 4. 修复后复核

- [ ] 公开头文件能编译调用支援预览。后续规则实现覆盖「盾击」击杀最后一个敌人及正常加盾两种情况。
- [ ] 首领进入二阶段后只循环第 4～6 招，原先已显示的一阶段意图与实际执行一致。
- [ ] 敌方单体和群体攻击均以存活玩家为目标。
- [ ] 待领遗物时不能进入下一节点。选完遗物后，下一场按已获得遗物结算。
- [ ] 守卫「横扫」在无目标状态与护盾干扰时，每个敌人的面板伤害为 5。

本记录由 AI 辅助核对版本、表格与接口并整理。被审分支的文档和源码未修改。
