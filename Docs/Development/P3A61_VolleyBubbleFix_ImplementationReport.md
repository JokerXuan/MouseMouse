# P3-A6.1 排球鼠反击与泡泡释放修复

2026-12-16，UE 5.6.1。起点为本地 `main` 的 `225637c82eb5c7b6ef61f7eb1f48a7255f9c6567`。沿用 [P3-A6](P3A6_VolleyRat_ImplementationReport.md) 的鼠种、工具、捕获和团队经济。关卡仍是 `/Game/MouseGame/Maps/Lvl_P3A6_VolleyRatPlaytest`。

## 打开关卡复测

在内容浏览器打开 `Content/MouseGame/Maps/Lvl_P3A6_VolleyRatPlaytest.umap`。选择从 Player Start 出生。双人选择 **Play As Listen Server**、2 名玩家、单进程，分别操作两个视口。独立启动编辑器时使用新的 `-MouseTeamSaveSlot=` 槽名，避免把练习奖励写到常用存档。先做下列互动，再拿第三张卡。

1. 面向主路，转向负 Y 侧的 A/B 两条蓝色练习线。各有一把 `BP_BubbleGun` 和一只可模拟物理的轻箱。**E 拿泡泡枪 → 对准箱子或普通鼠按左键包裹 → 转开一点，短按 Q 放下枪 → 靠近泡泡按 E 拿起**。手里只有一个外壳，原物跟着它走。E 搬运野生鼠不会得卡。
2. 仰头短按 Q，再平视、低头各试一次。泡泡从身前低处恢复漂浮。重新 E 拿起，按 Q 约 0.7 秒松手试半蓄力，1.2 秒满蓄力。超过上限也要松手才投。再拿回来，按住 Q 直到泡泡到期，原物应落在身边，槽位清空。两端交换角色观察，尤其注意观察者视口有没有一个原箱留在旧位置。
3. 用普通鼠尝试蓝色高台。站在外沿朝外，分别短按 Q、手持等到期、接近到期先放手。观察实际下落、血量及掉落物，每次致死后换一局。地面活捉练习时，**E 拿枪 → 左键包裹 → 短按 Q 放枪 → E 拿装鼠泡泡 → 左键活捉**，必须满足原始 `0 < HP ≤ 10`。排球鼠本身不能被泡泡枪直接包裹。
4. 在主场找蓝色小平台 `P3A61_Lip` 和 `P3A61_BlowSpot`。从标记朝 `P3A61_WindCrate` 的中心短吹，瞄向排球鼠一侧，让裸箱离台后接触鼠。也可把装箱泡泡朝近处的橙色 `P3A61_ReturnWall` 上半部投出，使回弹路线经过排球鼠。风力也会推鼠，鼠会移动，没撞到时调整站位重试。另一名玩家可在回球方向横移躲避。
5. 回到原来的主路试射位。Host 用泡泡枪射向排球鼠，Client 站在回球标记附近，避开出射线。回球可能选择任一玩家，实际撞到才触发受控。恢复后 Client 用鼓风机持续将排球鼠吹向原橙墙，Host 在低血量时布活捉笼。其余两只用地面夹捕获。Client 逐一 E 拾卡，把对应本体拿到压片机前，瞄准入口按左键投料。第三张卡胜利后仍可压片。Host 对橙色 **NEXT ROUND** 台按 E，两端应重新显示 0/3，团队资产保留。

关卡改动只保存在上述地图。A/B 区复用现有枪蓝图、方块和材质。主场增加一个平台、7 kg 裸箱、短反弹墙及站位和提示，保留原来的主动顶球箱、橙墙、两座高低台和三只鼠。平台向隔墙一侧收窄，留出穿行通道。没有修改蓝图类默认值、鼠种数据、输入映射、默认开图配置或伤害参数。

## 源码导读

以下路径均相对 `Source/MouseMouse/`。

### 1. 空中的物体如何接入反击

原来的 `Items/Tools/MouseRatBlowerActor.cpp` 对普通物体调用 `SetPhysicsLinearVelocity`。`Items/Tools/MouseDeflectableFlight.cpp` 里的 `FinishPhysicalFlight` 也会在投掷物首次撞墙时停止 ProjectileMovement，开启 Chaos，并把反射速度乘 0.24。两条路径上的物体都可能继续飞，但不会再进入 `HandleBlockingHit`。

- `Rat/MouseRatMovementComponent.cpp` 的 `TickComponent` 在服务端对存活排球鼠调用 `UMouseDeflectableFlight::CheckIncomingPhysics`。这是移动阶段的小范围动态物体查询，独立于 AI 的主动搜寻、准备和冷却。查询范围按帧长和现有飞行速度上限调整。只检查模拟物理、阻挡 Pawn、未附着的根组件，过滤持有和不可用状态，允许自由外壳中的原物。部署后的夹笼保持原有非模拟状态。
- `Items/Tools/MouseDeflectableFlight.h/.cpp` 用 `ComponentSweepMulti` 按物体真实形状和旋转检查短距离运动方向，首个阻挡必须是这只鼠。再忽略防守鼠向下扫 4 cm 检查承托。水平速度非零且 Z 速度为零的空中本体可进入，落地滑动箱不进入。预判只决定是否接管运动，不发出顶球提示、不选择玩家。
- `StartPhysicalFlight` 对同一个 Actor 停止刚体模拟，再用原线速度启用已有或新建的移动组件。新发射与从 Chaos 接续共用这一入口。接续保留原 `Instigator` 和上一轮 `LastVolley`，也不会重新给予射手出手时的忽略。普通风第一次实际加速无来源道具时记录持有者。真实扫掠命中后 `HandleBlockingHit → Rat/MouseRatVolley.cpp::TryVolleyFlight` 才写入防守鼠、目标和返回速度。反击后短暂忽略同一鼠，分离后恢复碰撞。普通墙面命中仍走原停止流程，后续资格由当前运动与支撑重新决定。拾取或加工时 `AMousePickupActor::ApplyHolderState` 取消飞行。
- 泡泡弹自己处理 `OnFlightStopped`，命墙或命中玩家后仍遵循原效果和销毁流程。没有给泡泡弹或射击变体额外续命。玩家受到控制或击退需要真实接触，目标选择本身不造成效果。
- 装鼠泡泡由角色移动驱动。侧撞走 `HandleImpact`，垂直落到胶囊顶端可能先走 `ProcessLanded`。两者现在先调用 `HandleBubbleFlightContact`。成功反击便返回，避免随后的落地逻辑清掉新速度。`IgnoredFlightContact` 和下一帧恢复反击速度的逻辑处理同次接触。

### 2. 轻放与投掷

`MouseMouseCharacter.cpp` 的 Q 按下和松开经原有 Server RPC 转到 `Items/Tools/MousePackedPropShell.h/.cpp`。原先两个分支均从眼睛沿瞄准方向找释放点，仰头会把零初速的泡泡送到头顶。现在 `FinishReleaseCharge` 先校验双方持有关系、时间与取消标记，再选出手方式。

| 操作 | 服务器行为 |
| --- | --- |
| 按住不超过 0.20 秒 | `FindGentleRelease` 取玩家胶囊中心和视角 Yaw。装鼠时使用鼠胶囊半径和半高，装物时用覆盖物体的保守半径。按持有者尺寸和外壳尺寸确定身前距离。先扫掠到候选点，受阻才试斜侧、两侧和身后。只向下扫 90 cm，找到地面才降低到靠近浮高的位置。前方通畅但悬空时原位释放。 |
| 超过 0.20 秒 | `FindThrowRelease` 保留视点、松手时的三维瞄准方向和原扫掠检查。`FMath::Clamp` 限制蓄力比例，`FMath::Lerp` 在 350 至 1100 cm/s 间插值，1.20 秒封顶。 |
| 失去持有者或持有时到期 | `OnHolderChanged` 和 `EndPlay` 使用轻放查找，不会把已蓄的力自动投出去。主动松手找不到通路时继续持有，强制释放六个方向全被挡住时沿用原来的最近一次自由位置兜底。 |

### 3. 到期与伤害记录

旧路径 `ClearBubble → bBubbleWrapped=false → Destroy 外壳 → EndPlay → ReleasePayloadAt → ReleaseBubbleCarry` 会在手持结束时清除飞行记录。已解包且初速度为零时没有重新记录，导致高处落地也可能无伤。

`Rat/MouseRatCharacter.h` 和 `Rat/MouseRatBubble.cpp` 新增 `FindBubbleSupport`，释放和自由轻浮共用。沿 Pawn 碰撞通道只查胶囊底部以下 140 cm，要求角色可站立并排除 Pawn。手持时暂停运动，脱离时先把同一原鼠放到实际释放位置，再判断。

- 有近处支撑且泡泡还在时恢复 `MOVE_Flying`，向浮高缓慢插值。已到期时按普通 `MOVE_Falling` 落脚。
- 无近处支撑或有投掷速度时调用 `StartImpactFlight`，从释放点记录峰值。移动过程由 `MoveUpdatedComponentImpl` 追踪高度。手持时的位移和仰头举起的高度都不参与。
- 已自由飞行时到期不会再经过手持释放分支。清除视觉标记时保留飞行、来源和峰值。`RecordBubbleImpact → FRatBubbleImpactSettings::Evaluate` 仍依据实际法向速度与落差计算伤害。致死时 `ResolveBubbleDefeat → CommitCapture` 生成一张卡和一个带同源 GUID、捕获方式、击败方式和倍率的本体。到期本身不生成奖励。

### 4. 联机与关键写法

服务端负责持有、释放、反击、伤害、正式捕获和团队结算。Owning Client 立即显示蓄力并提交输入，请求经 `UFUNCTION(Server, Reliable)` 送到服务端。其他端复用角色移动、物理复制和附着关系。`FMouseVolleyResult` 是 `USTRUCT`，`LastVolley` 通过 `UPROPERTY(Replicated)` 和 `DOREPLIFETIME` 注册复制，原始来源仍放在飞行 Actor 的 `Instigator`。`TWeakObjectPtr` 用于临时联系的对象，`TOptional<FVector>` 区分有无请求的释放位置。

双人首测暴露出外壳的 `HolderCharacter` 与原物的附着、刚体状态到达顺序不同，观察者一度只看到外壳进入手里。互换两个 Actor 的父子关系还可能触发瞬时附着循环。`AttachCarriedPayload` 现在把原物和外壳并排挂在同一持物点，只有外壳占槽。`FindForActor` 在手持时通过玩家槽反查关联，自由时仍由原物挂外壳。`SyncClientAttachment` 对照复制的 `Payload`、持有者和 `FRepMovement::bRepPhysics` 校正关系。脱手后用首个自由物理变换对齐一次，后续由原物移动复制驱动。`PayloadOffset` 和半径、到期时刻一样采用 `COND_InitialOnly`，初次同步就能得到中心相对原点的位置。客户端不重新施风、选目标或判伤。

## 复现与自动化

新增测试位于 `Tests/MouseRoundObjectiveTests.cpp`。临时游戏世界使用原生碰撞、角色移动、Chaos 和 0.02 秒时间步。测试可以建立场景、设置镜头和触发服务器规则入口。它们不会写最终 `bImpactFlight`，也不会直接调 `TryVolleyFlight`。`HorizontalBody` 用现有测试夹具生成一对合法卡和本体作为起始物件，再对本体施加水平物理速度。

修复前先编译新增用例。`Saved/Logs/P3A61_First.log` 记录两条箱子路线均 `returned 0`、正上方落球失败、高台手持到期落地仍为 100 HP。第一轮无视口测试控制器只返回水平朝向。改用 `ACameraActor` 并断言实际朝向后，在出手点尚未修改的 `P3A61_Air.log` 中得到 `Look up released V(X=-34.19, Z=285.60) HP 58.4`。这份中间日志中的物理反击和落地分支已修复。

| 验收 | 实际路径与判断 |
| --- | --- |
| A1、A2 | `ChaosWindAndWallReturn` 用风机真实风脉冲把未包裹的箱子从 100 cm 高平台吹出，另一路投掷箱子真实撞墙，先验证已切回 Chaos 且反向飞行。两者再碰鼠后都检查反击者、原始来源和单一运动驱动。对照箱在地面滑动不反击。试验把风程限定在平台，避免同时移动防守鼠。 |
| 水平与本体 | `HorizontalBody` 用 2200 cm/s、初始 Z 速度为零的本体撞鼠，对照 GUID、捕获方式、击败方式和倍率，再验证拾取终止飞行。 |
| A3、A4、A5 | 既有 `P3A6.ReturnedShotHitsTeammate` 和 `ReturnedPayloadAndWindDefeat` 覆盖泡泡弹和装鼠泡泡的直接接触。`OverheadContact` 让装鼠泡泡在无支撑处自然下落，确认向下超过 400 cm/s 后经顶端碰撞反向上升。地面活捉笼另在双人 PIE 实际部署。 |
| B1 至 B6 | `SetDownAndExpiry` 用 0°、+85° 和 −85° 视角、遮挡墙、真实高台、包裹计时器和实际落地检查轻放。普通地面三种视角和手持到期均在 Z=67.24 cm 附近、保持 100 HP。360 cm 台外三种路径落差约 414.7 cm，均剩 6.3 HP。522 cm 高台手持到期时先释放活鼠，随后致死才产生同源一卡一本体及高落差三倍奖励。 |
| B7 | `ChargeAimAndCap` 按下与松手时使用不同方向，0.70、1.20、1.70 秒对应出手瞬间 725、1100、1100 cm/s。持有期间不会自动发射。双人日志采样在松手后的移动帧，向下投时重力会让后续合速度略超过 1100。 |

## 真实联机验收

在同机双人 Listen Server PIE 中，临时编辑器驱动通过各本地 `UGameViewportClient::InputKey` 发送 W、E、Q、左键和必要的跳跃按下/松开，按路径转向并用玩家控制器设置视线。使用真实交互射线、Enhanced Input、RPC、角色移动和关卡碰撞。没有用直接调用捕获或反击函数替代联机操作。这里的键鼠输入由程序送到游戏视口，没有人工按实体键或逐帧目视录像。观察者通过两个世界的持有槽、父组件、Actor 引用、位置、控制状态和 GameState 进行检查。

- 初次 `P3A61_Duo01.log` 记录服务器原箱已在手中而 Client 原箱未附着。后续轮次发现切换时的附着循环警告和脚本走位卡住，分别修正持物点关系、调整关卡平台与测试路线。下列结果来自重新开局后**同一局**的 `Saved/Logs/P3A61_Duo06.log`，独立槽 `P3A61_Duo06`，用时约 125 秒。
- Client 先在 A 位、Host 再在 B 位各自完成取枪、包箱、放枪、E 搬运、仰视轻放、再次 E 之后蓄力松手、追回原箱并按住 Q 到期。每次持有时原箱与外壳在各自视口中同属持有者，中心偏差小于 7 cm。投掷后从约 0.14 秒开始至约 0.70 秒的跟随采样中，Client 17 帧、Host 18 帧均未发现外壳与原箱脱离。视角和网络平滑会造成不同视口的绝对坐标差异。两组结束时手持槽都为空，进度仍为 0/3。最终日志未见附着循环警告。
- Host 发射泡泡，排球鼠反击，Client 被实际命中并恢复。Client 用风机吹撞排球鼠，100 HP 降至 5 HP，Host 布地面活捉笼并用致死夹捕获普通鼠和偷夹鼠。Client 拾卡与投料。双方 3/3 后才压第三具本体，Host 用 E 操作 NEXT ROUND。日志中的 `P3A6 PIE` 是沿用的测试驱动前缀。

```text
P3A61 Client TAP UP Z=54.6/49.0 both following
P3A61 Client released moving original paired frames=17 missing=0 X=224.0/223.1
P3A61 Host TAP UP Z=57.6/51.8 both following
P3A61 Host released moving original paired frames=18 missing=0 X=213.2/207.6
P3A6 PIE real return collision on Client, server and local player controlled, defender HP=100.0
P3A6 PIE three cards and three pressed bodies chips=3 phase=2
Team save 'P3A61_Duo06' restored: cards=3 codex=3 chips=3 belchUnlocked=0
P3A6 PIE PASS both peers start 0/3 with the saved chips after all three actual captures
```

### 额外双人裸箱试验

`Saved/Logs/P3A61_Wind01.log` 中第一次只吹约 0.16 秒，箱子先落地再滑到鼠边，未触发反击。`Saved/Logs/P3A61_Wind02.log` 中 Client 从出生点用 E 取风机，沿负 Y 侧路绕过鼠窝前区到蓝色站位，避免近距离惊走防守鼠。站在约 `(1101, 428)`，让裸箱遮住排球鼠，瞄向鼠的中心，按住左键约 0.27 秒松开。这一次箱子仍在空中就撞到鼠，服务器保留 Client 作为来源。两端都在同一关卡实例的原箱上读到对应的防守鼠，箱子全程没有包裹。

```text
Y=138.80 Z=82.43  Vy=-469.86  sim=1  defender=None/None
Y=123.14 Z=75.95  Vy=-469.86  sim=0  defender=None/None
Y=140.79 Z=75.71  Vy= 789.53  sim=0  defender=BP_Rat_Volley_C_0/BP_Rat_Volley_C_0
P3A6 PIE PASS Client blower drove unwrapped box off plinth into defender, original crate and last defender on both peers
```

前三行摘取位置、速度和组件状态。第二行显示运动已接管但尚未反击，第三行才出现真实命中后的反向速度。站位和按键时长是这次实测的参考值。现场取决于鼠的位置和风脉冲时机。

## 正式结果与验证边界

| 项目 | 2026-12-16 实际结果 | 工作区证据 |
| --- | --- | --- |
| 正式构建 | 移出临时输入驱动、还原 `MouseMouse.Build.cs` 后，UE 5.6.1 `MouseMouseEditor Win64 Development` 成功 | `Saved/Logs/P3A61_FinalBuild.log` |
| 地图和导航 | 已保存真实地图，最终平台位置调整后再次重建导航。日志记录 `RebuildAll` 和目标 umap 的 `LogSavePackage` | `Saved/Logs/P3A61_Map2.log`、`P3A61_Nav2.log` |
| 重新开图 | `MAP CHECK NODIALOG` 为 0 错误、0 警告 | `Saved/Logs/P3A61_FinalMapCheck.log` |
| 定向 | `MouseMouse.P3A61` 5 项全部通过，0 警告、0 失败 | `Saved/Automation/P3A61_Targeted/index.json`、`Saved/Logs/P3A61_Targeted.log` |
| 全量 | `MouseMouse` 45 项全部通过，34 项无警告，11 项带警告，0 失败、0 跳过。带警告的用例名与上阶段 `P3A6Final` 一致 | `Saved/Automation/P3A61_Full/index.json`、`Saved/Logs/P3A61_Full.log` |
| 双人 | 同机 Listen Server 的完整一局和另一次裸箱反击均 PASS | `Saved/Logs/P3A61_Duo06.log`、`P3A61_Wind02.log` |

```text
Lane 0 crate V(X=41.51, Y=0.01, Z=107.93) physics 0 returned 1
Lane 1 crate V(X=-44.84, Z=105.93) physics 0 returned 1
Lane 2 crate V(X=60.83, Y=-0.15, Z=20.00) physics 1 returned 0
Look up released V(X=61.07, Z=67.24) HP 100.0
Wall released V(X=-63.42, Y=104.46, Z=67.24) HP 100.0
Ledge expiry released V(X=61.07, Z=458.00) HP 6.3
High expiry released V(X=61.07, Z=620.00) HP 0.0
```

编辑器启动时仍有两条 `LogAutomationTest: Error: Condition failed`，在上阶段 `P3A6_FinalMapCheck.log` 也有，均发生在加载地图和执行项目用例前，具体来源未定位。导航命令在保存地图后另有创建 CrowdManager 时找不到 RecastNavMesh 的警告。以上记录与项目测试结果、重新开图的 Map Check 分开统计。

本次双人手持试验用的是原箱。装鼠泡泡的俯仰角、地面与高处到期、上方接触、墙面二次飞行及伤害结算通过服务器临时世界验证，其中二次飞行用的是投掷箱。没有在双人关卡逐项重演这些组合。备用 Shooter 变体只核对代码和编译，没有另开变体关卡试玩。未做跨机弱网、打包版本或人工目视验收。

## 执行命令

以下为本机 PowerShell 命令，路径与日志名采用本次验证工作区。`Saved` 下的导出报告和临时编辑器脚本仅保留在本机。正式代码没有 `UnrealEd` 依赖或测试控制台指令。手工复测按开头步骤操作。

```powershell
$root = 'D:/Code_UE/MouseMouse'
$bin = 'D:/UE_5.6/Engine/Binaries'
$project = "$root/MouseMouse.uproject"
$map = '/Game/MouseGame/Maps/Lvl_P3A6_VolleyRatPlaytest'
$cmd = "$bin/Win64/UnrealEditor-Cmd.exe"
$common = @('-DisablePlugins=EngineWire','-NoAssetRegistryCacheWrite','-SCCProvider=None','-unattended','-nop4','-nosplash')

& "$bin/ThirdParty/DotNet/8.0.300/win-x64/dotnet.exe" "$bin/DOTNET/UnrealBuildTool/UnrealBuildTool.dll" MouseMouseEditor Win64 Development "-Project=$project" -NoLiveCoding "-Log=$root/Saved/Logs/P3A61_FinalBuild.log"

# 地图已经保存。重建导航时运行
& $cmd $project -run=ResavePackages "-Package=$map" -BuildNavigationData -ProjectOnly -nullrhi @common -MouseTeamSaveSlot=P3A61_Nav2 "-abslog=$root/Saved/Logs/P3A61_Nav2.log"

foreach ($test in @('MouseMouse.P3A61','MouseMouse')) {
    $name = if ($test -eq 'MouseMouse') { 'Full' } else { 'Targeted' }
    & $cmd $project "-ExecCmds=Log LogMouseMouse Verbose,Automation RunTests $test" '-TestExit=Automation Test Queue Empty' "-ReportExportPath=$root/Saved/Automation/P3A61_$name" -nullrhi @common "-MouseTeamSaveSlot=P3A61_$name" "-abslog=$root/Saved/Logs/P3A61_$name.log"
}

& "$bin/Win64/UnrealEditor.exe" $project $map -nullrhi '-ExecCmds=MAP CHECK NODIALOG,QUIT_EDITOR' @common -MouseTeamSaveSlot=P3A61_FinalMapCheck "-abslog=$root/Saved/Logs/P3A61_FinalMapCheck.log"

# 仅记录临时驱动在场时的 PIE 启动方式。裸箱复测另加 -P3A61Wind -port=17791 并更换槽和日志名
& "$bin/Win64/UnrealEditor.exe" $project $map -d3d12 '-ExecCmds=MAP CHECK NODIALOG,sg.ShadowQuality 0,sg.GlobalIlluminationQuality 0,sg.ReflectionQuality 0,r.ScreenPercentage 65,Log LogMouseMouse Verbose,MouseMouse.TestP3A6' -Duo @common -MouseTeamSaveSlot=P3A61_Duo06 "-abslog=$root/Saved/Logs/P3A61_Duo06.log"
```
