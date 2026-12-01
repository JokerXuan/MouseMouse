# MouseMouse 项目记忆

每次开始开发前先读本页，再按任务查阅对应报告并核对当前源码。每次完成后更新本页的阶段状态和验证结果。

## 当前基线

- 项目使用 UE5.6.1。常用本地构建目标为 `MouseMouseEditor Win64 Development`。
- **P1 对局目标**已接入服务器捕获、鼠卡首次拾取、团队目标进度复制和自动胜利判定。`MouseMouse.P1` 覆盖现有规则。见 [P1 对局目标报告](P1_RoundObjective_ImplementationReport.md)。
- **P1 界面**使用 `WBP_RoundHUD` 和 `WBP_RoundResult`。本地控制器创建 HUD，HUD 通过 GameState 快照和委托更新。单人、双人及后加入验证见 [P1 HUD 报告](P1_HUD_ImplementationReport.md)。
- **P2-A 鼠卡个体结构**已新增 `FRatCardInstance`。共享的 `URatDefinition` 描述鼠种，个体结构通过相同的 `FName RatId` 标记种类，并以 `FGuid InstanceId` 区分每张卡。来源、种子、双亲 ID 和代数已具备字段。2026-11-30 完成 UE5.6.1 编译，新增 3 项与 P1 回归 3 项均通过。见 [P2-A 实施报告](P2A_RatCardInstance_ImplementationReport.md)。
- **P2-B 团队共享库存**由服务端在正常捕获时创建个体，首次有效拾取按 GUID 入库。GameState 复制快照供 Host、Client 和晚加入读取。普通鼠种资产 `DA_Rat_Normal` 的种类键为 `Rat.Normal`。2026-11-30 通过 UE5.6.1 编译、9 项自动化以及双人和晚加入 PIE。见 [P2-B 实施报告](P2B_TeamRatCardInventory_ImplementationReport.md)。

## 团队共享决定

鼠卡和经济均归团队共享。持有场景鼠卡的玩家控制当前物理道具，鼠卡入库后的归属仍是团队。后续经济功能沿用此归属。

## 下一次接入时

团队库存当前随 GameState 生命周期存在。后续接入可从 `GetTeamRatCardInventory()` 和 `OnTeamRatCardInventoryChanged` 读取本机快照，绑定时读取一次现值。跨局持久化、育种和经济在后续阶段接入，并沿用团队归属。P1 图鉴继续按鼠种定义聚合，P1 目标完成后冻结。
