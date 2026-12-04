# P3-A2 偷夹鼠鼠实施报告

## 玩法

偷夹鼠鼠会寻找玩家部署的致死捕鼠夹。它走到夹子的侧面或后方，停下并亮出黄色提示，随后叼着同一个捕鼠夹逃向鼠窝附近。风力命中会打断拆除或吹落已叼走的夹子。队友可用 **E** 回收夹子，再按住和松开左键重新部署。准备好活捉笼后，可以用风力和站位把鼠鼠赶进笼子。捕获后的鼠卡首次拾取进入团队库存和图鉴，本体可搬运、投掷和压片。

实现起点为工作区的 `311a49b`，引擎为 UE5.6.1。

## 鼠种、导航和状态机

`DA_Rat_Thief` 的 `RatId` 为 `Rat.Thief`，图鉴名为「偷夹鼠鼠」，捕获本体携带 `Rat.Trait.TrapThief`。数据资产上的 `FRatToolTheftSettings` 控制行为。普通鼠的数据保持关闭，未来鼠种可用自己的数据资产启用这项能力。`BP_Rat_Thief` 和普通鼠共用 `AMouseRatCharacter` 及 `AMouseRatAIController`。偷夹鼠蓝图用深紫体色、橙色背包和黄色拆除提示作灰盒表现。

`AMouseRatAIController::UpdateFoodBehavior()` 由服务端现有的 0.25 秒 Timer 驱动。玩家威胁优先于拆除。携带食物时走原有回窝流程。空手时控制器按数据资产的频率检查工具，找到可达目标后可中断寻食。三个新增状态如下。

1. **ApproachingTool**。 `SeekStealableTool()` 筛选距离内无人持有、捕获区已开启的 Armed 致死夹，按距离依次尝试。 `FindToolApproach()` 把捕获盒侧面和后方的候选点投影到 NavMesh，再用完整路径逐段检查。安全边界按鼠胶囊半径加宽。通过检查的路径交给 `RequestCheckedMove()`。最终操作点再次检查方向、到夹子网格的距离和直视通路。
2. **StealingTool**。到达操作点后停止移动并转向夹子。 `SetDismantlingTool()` 开启黄色提示，默认准备 0.75 秒。准备期间复查双方位置、玩家距离、工具激活状态、持有关系和状态版本。玩家拿走再重新放回同一位置也会改变状态版本，原准备动作随之取消。捕获区在准备期间继续工作。
3. **EscapingWithTool**。 `TryStealTool()` 在服务端最后确认操作点、能力、夹子版本和持有条件。成功后优先导航到鼠窝附近，受追时可改用已有逃跑选点，无可用的回窝路径时也可选可达的备用点。到达安全点或超过携带上限后放下工具。掉落或工具销毁后的冷却从释放时计时。

## 服务端持有与捕获

`AMousePickupActor::TryClaim()` 是共用的占用入口。玩家、食物和捕鼠夹用各自的持有槽保存引用，工具在服务器上核对可拾取条件、无 Holder 和无 Owner 后认领。两个控制器可以同时尝试拆除，服务器按顺序处理，先成功的认领立即使后续请求失效。捕鼠夹沿用 `OnHolderChanged()` 进入 Held，同一转换里清除激活 Timer 并关闭 `URatCaptureAreaComponent`。工具沿用鼠鼠的 `Carry Point` 附着，食物仍由 `CarriedFood` 和鼠窝入账处理。鼠鼠同一时刻只能携带食物或一个捕鼠夹。

`TryRelease()` 清除工具的 Holder、Owner 和角色侧的引用，脱离父组件并让夹子回到 Inactive。玩家松手、失去控制权或结束播放时使用相同出口。工具结束播放时从持有者同步移除引用。捕获产物在 `TryCapture(Context)` 里通过原有的延迟生成和校验后，才调用 `DropCarriedPickups()`，随后销毁野生鼠。产物未提交时保留鼠和手上道具。活捉笼依然通过服务器的捕获重叠完成转换。

`AMouseRatBlowerActor` 继续调用 `ApplyExternalHorizontalVelocityChange()`。收到第一次有效外力时，鼠角色先释放捕鼠夹，再让 `InterruptForExternalMovement()` 停止寻路和清理拆除状态。之后移动组件应用水平速度，持续受力时刷新恢复时间。 `IsExternalMovementActive()` 为真期间，AI Timer 跳过导航决策。恢复期结束后，鼠鼠重新评估威胁和可用任务。

## C++ 和 UE 接入

- `USTRUCT(BlueprintType)` 和 `UPROPERTY(EditAnywhere)` 让编辑器可以直接配置鼠种行为。 `enum class` 把新增行为状态限制在 `ERatFoodBehaviorState` 内，现有状态保留原枚举值。
- `TWeakObjectPtr` 让控制器跟踪拆除目标并识别运行中已经销毁的 Actor。 `FNavPathSharedPtr` 让控制器和路径跟随器共享实际通过检查的路径； `EnableRecalculationOnInvalidation(false)` 让新的路线经过本模块重新检查。
- `HasAuthority()` 限定修改者。 `SetOwner()` 负责 Actor 的网络所有权； `AttachToComponent()` 负责将可见工具挂到角色上。 `SetSimulatePhysics()`、碰撞开关和捕获面积由状态转换集中处理。
- `DOREPLIFETIME` 复制工具 Holder、工具状态、鼠鼠携带引用和拆除标志。 `ReplicatedUsing` 绑定的 `OnRep` 更新客户端碰撞、附着或拆除提示，服务器在变更时也应用相同表现。AI 目标、路径、冷却和工具状态版本由服务器保存。
- `Rat.Thief` 的鼠卡和本体继续由同一 GUID 关联。拾卡用现有团队库存与图鉴流程，压制沿用统一 1 鼠片规则。P2-D 通过鼠种键恢复定义、正式图鉴、收藏和鼠片余额。

## 资产和编辑器复测

打开 `/Game/FirstPerson/Lvl_FirstPerson`，在 Outliner 搜索 `P3A2_Graybox`。灰盒位于出生平台的西北侧地面，约 `(-1000, 900)`。文件夹里有普通鼠、偷夹鼠、致死夹、活捉笼、鼓风机、鼠窝及压片机，沿用现有地面和 `NavMeshBoundsVolume`。按 **P** 查看导航覆盖，工具需摆在有侧面空间的平地上。偷夹鼠实例配置 520 cm 威胁进入距离和 750 cm 离开距离，便于从稍远处观察。灰盒鼠窝只供两个已指定 Home Nest 的灰盒实例使用。橙色地标用于试放致死夹，蓝色地标用于试放活捉笼。

在 `DA_Rat_Thief` 的 **Rat Definition → Behavior → Tool Theft** 中可调搜索半径、扫描间隔、拆除时间、近身中断半径、冷却及携带时限。当前值分别为 1050 cm、1.25 秒、0.75 秒、260 cm、6 秒、12 秒。也可在 `BP_Rat_Thief` 中调整 Carry Point 及黄色提示网格。

1. 设 **Number of Players = 2**、**Net Mode = Play As Listen Server**，用 **New Editor Window (PIE)**。若需隔离正式库存，用 `-MouseTeamSaveSlot=你的测试槽名` 启动编辑器。
2. 一人用 **E** 拾起致死夹，面向空地按住左键到出现预览，再松开部署。两人退开等鼠鼠试探。观察鼠鼠从侧面走近、提示亮起、夹子随后跟随鼠移动。
3. 另一人用 **E** 拾起鼓风机，从通往鼠窝的一侧对准鼠鼠并按住左键。看到夹子掉落后，用 **E** 回收。队友可以先布活捉笼，再从另一方向封住退路。
4. 用风力将鼠鼠推入已激活的活捉笼。拾取鼠卡，确认团队库存更新；携带本体对准压片机进料口，按左键投掷。约两秒后两端应看到鼠片增加。
5. 让 Client 分别持鼓风机或捕鼠工具离开。Host 对准其掉下的道具按 **E**，应能正常接手。另开一局确认正式图鉴、鼠卡个体和鼠片余额恢复。

## 验证记录

### UE5.6.1 编译

`MouseMouseEditor Win64 Development` 编译通过。临时联机驱动已移出项目源码，正式构建采用原项目的模块依赖。日志位于 `Saved/Logs/P3A2_Build.log`。

### 自动化回归

`Automation RunTests MouseMouse` 覆盖原有 24 项，并新增 `MouseMouse.P3A2` 的 5 项。

- `NavigationDismantleWindAndRecovery` 使用 Recast 测试普通鼠、夹与笼的目标筛选、实际接近、拆除提示、互斥持有、真实鼓风机风力及 AI 恢复。
- `DismantleInterruptionsAndContention` 覆盖双鼠同时拆除、外力中断、玩家先拾、鼠鼠销毁和道具销毁。
- `GenericHolderCleanupAndHandoff` 覆盖失去占有、持有者销毁、风力结束和队友接手。
- `SafeDropCooldownAndToolDestruction` 覆盖鼠窝附近的物理掉落、冷却、重新激活后再次偷窃及携带中的夹子销毁。
- `CaptureWhileCarryingAndTeamSave` 覆盖捕获失败保留持有关系、活笼捕获时释放、同 GUID 双产物、首次入库、本体投掷、统一鼠片与下一局恢复。

2026-12-04 共 29 项全通过，10 项带警告。警告包括临时测试世界的 Crowd Manager 提示及旧有回归的拒绝路径日志。结构化结果见 `Saved/Automation/P3A2/index.json`。

### 双人 Listen Server PIE

在保存后的 `Lvl_FirstPerson` 启动两个有渲染的游戏视口并建立网络连接。临时驱动设置两位玩家的站位和瞄准，通过视口注入 **E**、**Q** 和鼠标左键。偷夹由实际寻路及拆除 Timer 完成，捕获由鼠鼠进入活捉笼触发。

- Host 拾取并部署活捉笼和致死夹。最终场次里，致死夹激活后，鼠鼠实际移动约 208 cm 完成偷窃，Client 观察到拆除提示、Held 状态和附着。Client 按住左键吹落夹子，持续用风把鼠鼠推入活捉笼，Host 用 **E** 拾回同一只夹。活捉产物同用 GUID `03A5A354-4C33-403C-E969-2EA5149C4B35`。Host 拾卡、搬运并将本体投入压片机，两端均获得 1 张卡和 1 鼠片。见 `Saved/Logs/P3A2_ListenPIE_Verified.log`。
- Client 持续吹风时执行网络断开，服务器结束吹风并释放鼓风机，Host 用 **E** 接手。另开一个双人 PIE，Client 正常拾取致死夹后断开，Host 确认夹回到 Inactive 并用 **E** 接手。分别见 `Saved/Logs/P3A2_ListenPIE_Verified.log` 与 `Saved/Logs/P3A2_TrapDisconnectPIE.log`。

### 跨进程存档

关闭最终双人验证的编辑器进程后，用独立游戏进程打开 `Lvl_FirstPerson`，加载隔离槽 `P3A2_Duo_Verified`。运行 `MouseMouse.DumpTeamSave`，运行时和磁盘都返回相同的 `Rat.Thief` GUID `03A5A354-4C33-403C-E969-2EA5149C4B35`、正式图鉴计数 1、鼠片 1。见 `Saved/Logs/P3A2_SaveRestart_Verified.log`。
