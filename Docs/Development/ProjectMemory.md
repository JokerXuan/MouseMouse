# MouseMouse 项目记忆

每次开始开发前先读本页，再按任务查阅对应报告并核对当前源码。每次完成后更新本页的阶段状态和验证结果。

## 当前基线

- 项目使用 UE5.6.1。常用本地构建目标为 `MouseMouseEditor Win64 Development`。
- **P1 对局目标**已接入服务器捕获、鼠卡首次拾取、团队目标进度复制和自动胜利判定。`MouseMouse.P1` 覆盖现有规则。见 [P1 对局目标报告](P1_RoundObjective_ImplementationReport.md)。
- **P1 界面**使用 `WBP_RoundHUD` 和 `WBP_RoundResult`。本地控制器创建 HUD，HUD 通过 GameState 快照和委托更新。单人、双人及后加入验证见 [P1 HUD 报告](P1_HUD_ImplementationReport.md)。
- **P2-A 鼠卡个体结构**已新增 `FRatCardInstance`。共享的 `URatDefinition` 描述鼠种，个体结构通过相同的 `FName RatId` 标记种类，并以 `FGuid InstanceId` 区分每张卡。来源、种子、双亲 ID 和代数已具备字段。2026-11-30 完成 UE5.6.1 编译，新增 3 项与 P1 回归 3 项均通过。见 [P2-A 实施报告](P2A_RatCardInstance_ImplementationReport.md)。
- **P2-B 团队共享库存**由服务端在正常捕获时创建个体，首次有效拾取按 GUID 入库。GameState 复制快照供 Host、Client 和晚加入读取。普通鼠种资产 `DA_Rat_Normal` 的种类键为 `Rat.Normal`。2026-11-30 通过 UE5.6.1 编译、9 项自动化以及双人和晚加入 PIE。见 [P2-B 实施报告](P2B_TeamRatCardInventory_ImplementationReport.md)。
- **P2-C 捕获双产物与鼠片**已接入。服务器生成同源 GUID 的可搬运本体和独立鼠卡，压片机按来源 GUID 单次入账。本体记录活／死、捕获方式、游戏体重、种子和特性。默认每具合格本体加工两秒得 1 鼠片。HUD 读 GameState 共享余额。2026-12-01 通过 UE5.6.1 编译、13 项自动化、Client 视口拾取和物理投料，以及加工中和结算后的晚加入。见 [P2-C 实施报告](P2C_CaptureBodyAndRatChips_ImplementationReport.md)。
- **P2-D 团队存档**已接入。房主默认槽为 `MouseMouse_Team`。正式拾卡和压片结算后同步保存完整鼠卡个体、按 `RatId` 独立累计的正式图鉴和鼠片余额。新局初始化恢复快照，进度重新从零开始。2026-12-01 通过 UE5.6.1 编译、17 项自动化、两次真退出重开和独立客户端联机。见 [P2-D 实施报告](P2D_TeamSaveGame_ImplementationReport.md)。

## 团队共享决定

鼠卡和经济均归团队共享。持有场景鼠卡的玩家控制当前物理道具，鼠卡入库后的归属仍是团队。后续经济功能沿用此归属。

压制完成时，服务器一次性把整批鼠片直接计入团队余额。当前用 2 秒加工时长占位。未来压制动画与这次结算共用同一完成时点，托盘上的鼠片仅用来表现出料。

## 下一次接入时

团队资产运行时由 GameState 持有和复制，跨局由房主槽恢复。界面订阅库存或余额变化时，也读取一次当前快照。预放测试卡只影响本局图鉴显示，正式历史另存。P1 目标完成后冻结，已有本体仍可加工。后续育种或商店变动沿用团队归属，资产提交后保存完整快照。开发时可用 `-MouseTeamSaveSlot=槽名` 隔离验证，运行 `MouseMouse.DumpTeamSave` 查看活跃和落盘数据。
