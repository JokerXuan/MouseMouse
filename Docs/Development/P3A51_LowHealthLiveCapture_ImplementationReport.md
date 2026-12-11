# P3-A5.1 低血量活捉

开发基线为本地 `main` 的 `2847dce`，UE 5.6.1。泡泡枪与碰撞伤害沿用 P3-A5。所有 `Alive` 捕获都要求当前原始血量 **0 < HP ≤ 10**。

## 捕获与提示

- `AMouseRatCharacter::CommitCapture` 使用 `MeetsLiveCaptureHealthRequirement`，在准备产物前和提交同 GUID 的鼠卡、本体前各检查一次。10 HP 恰好符合条件，10.01 HP 会被拒绝。血条向上取整，10.01 HP 会显示为 11 HP，资格始终按原值判定。
- 泡泡枪仍能包裹满血鼠。瞄准泡泡鼠时，血条下方按已复制的 HP 显示「活捉需要 10 HP 或以下」或「E 活捉」。E 沿用距离、视线、包裹状态和服务端回合检查，再把 `FRatCaptureContext::BubbleCatch()` 提交给 `TryCapture`。
- 活捉笼开始重叠时提交它原有的 `Alive` 捕获上下文。超过门槛会保留 Armed，笼能接收其他鼠。碰撞首次把鼠降进活捉区间后，服务端等角色移动更新重叠，再检查该鼠当前仍重叠的启用活捉区。无需离开笼再进一次。
- 击败和捕获共用原有提交锁。HP 归零时先锁定击败类型，随后由 Timer 交付产物。同一只鼠只提交一对产物。致死夹和撞击本体沿用原规则，活捉倍率仍为 ×1。

## 从满血复测

打开 `/Game/MouseGame/Maps/Lvl_P3A5_BubbleImpactPlaytest`，在出生区拿泡泡枪和鼓风机。沿蓝色侧路到绿色 **LIVE CAPTURE PRACTICE** 低台。只有演练鼠的落差伤害系数和伤害上限分别配置为 1.1 HP/cm、95 HP，初始仍是 100 HP。完整吹下约 144 cm 的低台可让它剩约 5 HP。其他鼠继续使用 P3-A5 的伤害参数。

1. 单人把鼓风机放在台阶旁，从台阶外用泡泡枪打中鼠鼠。转身把枪放到平地，换鼓风机，从台内侧持左键把鼠吹过绿色边线，过线后松手。
2. 落地破泡后鼠鼠会继续跑。把鼓风机放下，从侧路平地拾回枪，再次把同一只鼠打进泡泡。瞄准并靠近，看到 **E 活捉** 后按 E。
3. 双人开 **Play As Listen Server**。先把笼布到低台落地绿条远端，再由一人开枪，另一人吹过边沿。如果落在笼外，等血条进入区间，用鼓风机从鼠的另一侧把它往笼口引。捕获后检查本体为活捉，正常拾卡和压片。

P3-A3 的 `Lvl_P3A3_ThiefRat` 和 P3-A4 的 `Lvl_P3A4_TwoRoundPlaytest` 也在出生区放了泡泡枪，可沿主路到北侧绿色台阶，用新增的演练鼠做同样的练习。对局仍需收三张正式鼠卡。

## 验证记录

PIE 复测使用隔离存档，从正常出生点向游戏视口发送 W、E、Q 和左键输入。三个保存关卡重新打开时的 Map Check 均为 0 错误、0 警告。

- `P3A51_SoloFinal.log`。从 100 HP 吹下约 143 cm，实际扣 95 HP。玩家放下鼓风机并拾回原枪，再次包裹后显示「E 活捉」，按 E 产生活捉本体和鼠卡，倍率 ×1。截图见 `Saved/Screenshots/P3A51_Eligible.png`。
- `P3A51_HintFinal.log`。满血泡泡鼠显示「活捉需要 10 HP 或以下」。按 E 后仍是满血、仍在泡泡内。实际截图见 `Saved/Screenshots/P3A51_TooHealthy.png`。
- `P3A51_Duo01.log`。Host 用放置预览正常部署笼并打泡泡，Client 用普通风把鼠吹下低台。双方读到 5.00 HP。普通风也把笼滑移了约 121 cm，Client 从鼠后方继续送入笼，双方最终看到活捉、同 GUID、本体 ×1、笼已触发。
- `P3A51_Race02.log`。Host 和 Client 先用普通风把鼠打到 5 HP，再包裹并从两侧在同一 PIE 帧按 E。双方只收到一张鼠卡和一具同 GUID 的活捉本体，倍率 ×1。拾卡前进度仍是 0/3。
- `P3A51_LegacyA301.log` 和 `P3A51_LegacyA401.log`。从两张旧关的正常出生点拿枪和鼓风机，上北侧新低台。两次都是从 100 HP 受 95 伤害后再包裹、按 E 活捉。
- 自动化以实际的 11、10.01、10、9.5、0 HP 分别通过泡泡 E 和现有笼 Blueprint 验证边界，也用实际碰撞验证了鼠没有离开活捉区时降到 5 HP 会重判。
- 移出临时 PIE 驱动后，UE 5.6.1 `MouseMouseEditor Win64 Development` 编译通过。`Automation RunTests MouseMouse` 37 项全部通过，失败 0 项。新增两项无警告，11 项既有用例带警告通过。实际 0 HP 的致死碰撞与并发活捉请求由 P3-A5 碰撞用例回归。结果见 `Saved/Automation/P3A51Final/index.json`，编译日志为 `Saved/Logs/P3A51_FinalBuild.log`。
