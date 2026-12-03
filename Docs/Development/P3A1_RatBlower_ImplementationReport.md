# P3-A1 捕鼠鼓风机实施报告

## 玩法与接入

鼓风机沿用普通拾取。对准它按 **E**，按住鼠标左键吹风，移动鼠标改变推力方向，松开停止。用 **Q** 放下后可由队友拾取。把鼠鼠吹进已部署的捕鼠笼，其进入捕获区时按原规则生成本体和鼠卡。本体可送进压片机，首次拾卡与压片分别登记收藏和团队鼠片。无主面包和可用本体也能被吹动。

本地与远程 `main` 的开发起点均为 `78dae99`。AI、捕获与 P2 团队资源规则沿用当前项目接口。

## 源码与调用链

- `Items/Tools/MouseRatBlowerActor.h/.cpp` 实现拾取工具、服务端风力、RepNotify、气流和循环音频。
- `Items/MousePickupActor.h/.cpp` 增加玩家持有位置扩展点。鼓风机用它挂在视口右下侧，让准星和气流方向容易看清。
- `Rat/MouseRatCharacter.h/.cpp` 提供服务端通用的 `ApplyExternalHorizontalVelocityChange()` 和 `IsExternalMovementActive()`，供鼓风机及后续外力工具使用。
- `Rat/MouseRatMovementComponent.h/.cpp` 在外力窗口内减轻行走制动，使 0.1 秒脉冲之间仍能继续滑动。角色构造用 `SetDefaultSubobjectClass` 装配该组件，继续使用原有 CharacterMovement 行走和碰撞。
- `Rat/MouseRatAIController.h/.cpp` 新增 `InterruptForExternalMovement()`，风力恢复期内跳过行为 Timer 的选路。
- `Tests/MouseRatBlowerTests.cpp` 增加 `MouseMouse.P3A1` 行为测试。

`AMouseMouseCharacter::PrimaryUseStartedInput()` 和 `PrimaryUseCompletedInput()` 把本地输入交给持有道具。`AMouseRatBlowerActor` 先确认本地控制权，再通过一次可靠 `ServerSetBlowing()` RPC 开始或停止。服务器核对工具的 Owner、玩家的 HeldActor、工具的 Holder 和控制器对 Pawn 的占有关系。持续期间使用 0.1 秒 Timer，读取服务器的 `GetPawnViewLocation()` 与 `GetBaseAimRotation()`。瞄准由项目现有角色网络移动通道同步。

`ApplyWind()` 用对象类型球形查询找候选，再检查距离、锥体点积和 `Visibility` 射线。距离越远，每次速度增量越小。普通鼠鼠第一次收到有效风力时，控制器中止原路径并清理决策缓存。后续每次命中刷新恢复截止时间。风力只改 `UCharacterMovementComponent::Velocity` 的水平分量，然后按配置限速。角色继续通过原有移动组件处理地面、墙、抓捕重叠和复制。多个鼓风机按同一当前速度逐次限幅。受风期间原食物的 Holder 和 CarriedFood 仍由角色与食物系统维护。恢复到期后，现有 AI Timer 从威胁判断开始处理逃跑、回窝或空手任务。

对实体道具，服务端仅处理无人持有的 `AMouseFoodActor` 和 `CanBePickedUp()` 成功且在模拟物理的 `AMouseCapturedRatActor`，写入限幅后的水平刚体速度并保留竖向分量。加工中的本体由其处理状态挡在入口之外。

丢弃和交接通过 `OnHolderChanged()` 立即取消风力。若控制器失去 Pawn 或连接失效，下一次服务端脉冲停止。Actor 结束播放时清除 Timer。客户端读取复制的吹风标志与风向，`OnRep_Blowing()` 启停气流和循环音效。本地持有者的气流直接跟随本地瞄准。远端读取服务端风向，鼠鼠运动与捕获结果由服务端决定并通过原有角色和道具复制传输。

## 资产与可调参数

- `Content/MouseGame/Blueprints/BP_RatBlower.uasset` 继承 `AMouseRatBlowerActor`，由机身、把手、喷嘴和喷口组成。
- `M_RatBlowerBody`、`M_RatBlowerTrim` 与 `M_RatBlowerAirflow` 提供橙色机身、深色把手和浅蓝气流。喷口射出一组本地实例网格，展示大致方向和散布。
- `S_RatBlowerLoop` 是 2 秒合成气流循环。每端通过 `Wind Audio` 组件淡入、淡出，并使用空间衰减。
- `Lvl_FirstPerson` 的 `P3A1_Graybox` 文件夹里已摆放一台，位置是压片机旁的 `(-55, -1125, 19)`。在 Outliner 搜索 `BP_RatBlower` 并按 **F** 可定位。关卡实例和文件夹分别保存为 World Partition External Actor 与 External Object。

在 `BP_RatBlower` 的 **Class Defaults → Blower → Wind** 里调吹风距离 `WindRange` 1000 cm、半角 `WindHalfAngle` 30°、更新 `WindInterval` 0.10 秒、鼠鼠近端加速度 `RatAcceleration` 6200 cm/s²、水平限速 `MaxRatSpeed` 700 cm/s、边缘强度 `EdgeStrength` 0.35，以及恢复 `RatRecoveryTime` 0.40 秒。**Props** 的初值为 2800 cm/s² 和 510 cm/s。关卡实例可分别调试这些数值。

## 实际验证

### 编译与自动化

- UE5.6.1 `MouseMouseEditor Win64 Development` 编译成功。
- `Automation RunTests MouseMouse` 共 24 项通过，其中 P3-A1 新增 3 项，原有 P1、P2-A 至 P2-D 和普通鼠 AI 共 21 项。验证有效锥体、墙壁、外力打断已有路径、原食物持有关系、松手后 AI 恢复、双风源限速、掉落交接、失去控制器、销毁以及鼠鼠实际移入捕获区。双风源测试峰值为 700 cm/s，散落面包也有实际位移。结构化结果见 `Saved/Automation/P3A1_RatBlower/index.json`。

### 实际玩法与联机

- 在 `Lvl_FirstPerson` 重新加载并确认存在保存过的鼓风机。用临时平地布置确定的测试位置，PlayerController 继续走真实视口输入。独立的测试存档保存团队奖励。
- **双人 Listen Server** 使用有渲染和音频的游戏视口。Host 用 **E** 捡笼、按住并松开左键正常部署。Client 按 **E** 拾取鼓风机并按住左键，风先吹向另一侧，随后在保持按住时转向目标。鼠鼠沿风向移动约 269 cm 后进入已部署捕获区。两端同步位置，生成的鼠卡与本体关联 GUID `8F6B4FFA-47A7-6BC1-1E25-32A7C926FF07`。Host 拾卡，Client 捡起并投掷本体到压片机。两端读到 1 张团队卡和 1 枚鼠片。
- **晚加入及断连** 第三个客户端在风力开启时得到已启动的状态。结算后原 Client 再次拾起并启动鼓风机，关闭这条网络连接后，Host 验证吹风停止。见 `Saved/Logs/P3A1_ListenPIE_Polished.log`。
- **单人 PIE** 玩家独自按键部署笼子、换持鼓风机。鼠鼠被吹动约 264 cm 后进入笼子，生成关联双产物。见 `Saved/Logs/P3A1_SoloPIE_Final.log`。
- **可见视口** 查看了 Client 实际渲染截图 `Saved/Screenshots/P3A1_ClientWind.png`。最终机身位于右下方，能看到向前的浅蓝气流。运行时还确认了循环音频组件处于播放中，AI 停风后的恢复由自动化断言验证。联机测试由临时脚本布置并发出视口输入，交付的源码中已移除专用驱动。

## 自己在编辑器里复测

1. 重新打开项目加载新模块。打开 `Lvl_FirstPerson`，定位 `P3A1_Graybox`，先用 **E** 拾鼓风机。
2. 离鼠鼠约 5–9 米按住左键，沿地面方向扫动瞄准。隔实墙吹风，再走到墙边恢复视线，比较鼠鼠是否受力。松开左键查看它是否恢复寻食或逃跑。
3. 双人 PIE 选择 **Play As Listen Server**、**Number of Players = 2**。Host 拾笼，按住鼠标左键瞄地面后松开部署。Client 把鼠鼠沿通道吹进已开启的笼口，观察两端的移动和捕获。
4. **E** 捡捕获鼠卡，把鼠鼠本体用 **E** 拾起后左键投进压片机，查看团队库存和余额。单人先部署笼子再换鼓风机，重复同一流程。
5. 按住左键时用 **Q** 丢下测试停止。队友拾起后再按左键启动。需要调整手感时，可先调 `RatAcceleration` 改远距离推力，再用 `MaxRatSpeed` 和 `RatRecoveryTime` 调近距离上限和松开后的停顿。
