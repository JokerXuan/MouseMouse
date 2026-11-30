# MouseMouse 项目记忆

每次开始开发前先读本页，再按任务查阅对应报告并核对当前源码。每次完成后更新本页的阶段状态和验证结果。

## 当前基线

- 项目使用 UE5.6.1。常用本地构建目标为 `MouseMouseEditor Win64 Development`。
- **P1 对局目标**已接入服务器捕获、鼠卡首次拾取、团队目标进度复制和自动胜利判定。`MouseMouse.P1` 覆盖现有规则。见 [P1 对局目标报告](P1_RoundObjective_ImplementationReport.md)。
- **P1 界面**使用 `WBP_RoundHUD` 和 `WBP_RoundResult`。本地控制器创建 HUD，HUD 通过 GameState 快照和委托更新。单人、双人及后加入验证见 [P1 HUD 报告](P1_HUD_ImplementationReport.md)。
- **P2-A 鼠卡个体结构**已新增 `FRatCardInstance`。共享的 `URatDefinition` 描述鼠种，个体结构通过相同的 `FName RatId` 标记种类，并以 `FGuid InstanceId` 区分每张卡。来源、种子、双亲 ID 和代数已具备字段。2026-11-30 完成 UE5.6.1 编译，新增 3 项与 P1 回归 3 项均通过。见 [P2-A 实施报告](P2A_RatCardInstance_ImplementationReport.md)。

## 下一次接入时

P1 的场景鼠卡和图鉴现有流程仍以 `URatDefinition` 为入口。接入独立个体记录时，先确定服务端创建时点与 `RatId` 到鼠种数据的查询路径，再决定库存和存档的落点。当前阶段的 `HasValidIdentity()` 只检查个体 GUID 和种类键的存在。
