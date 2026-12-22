# P3-A7 鼠鼠起飞板与组合捕鼠

2026-12-18 · UE 5.6.1 · Windows Win64 · 基线 `5652a5e`

**2026-12-22 更新**　[P3-A7.1 连续飞行修复与验收](P3A71_ContinuousFlightFix_Report.md) 记录了后续源码、双人抱鼠踩板、撞墙接力和复测结果。下文标注 12 月 18 日的实测数据保留为历史记录。

从内容浏览器打开 [Lvl_P3A7_LaunchPadPlaytest](../../Content/MouseGame/Maps/Lvl_P3A7_LaunchPadPlaytest.umap)。资源路径为 `/Game/MouseGame/Maps/Lvl_P3A7_LaunchPadPlaytest`。原默认地图和 P3-A6.1 关卡保持原样。目标仍为本局拾取三张正式鼠卡，无强制倒计时。

## 第一次试玩

1. 使用独立存档。第一局补给框为空。可先拿泡泡枪对排球鼠射击，注意回球会找队友。用鼓风机把排球鼠吹向橙墙，剩 1–10 HP 时布笼。普通鼠在侧路矮台，偷夹鼠在远端鼠窝附近，可以用致死夹。活捉笼和手持装鼠泡泡左键仍统一检查 `0 < HP ≤ 10`。
2. E 拾卡后用 Q 放下。拿起同源本体，对压片机入口按左键投料。每具基础产量 1 鼠片，第三张卡触发胜利后仍能加工。攒够 3 鼠片后在 **LAUNCH PAD LICENSE** 台按 E。邻台是 2 鼠片的打嗝吸鼠器，第一轮想试板就把钱留给许可。
3. 购买后旧局台面显示下局可用。房主在 **NEXT ROUND** 台按 E。两端一起换局，目标回到 0/3。去薄荷绿框 **TEAM SUPPLY** 取唯一一块板。
4. E 取板，面向出射方向，长按左键约 0.4 秒出现本地预览，瞄准平地后松开。看箭头确认方向，橙色准备、亮绿色就绪，触发后压下回弹，约 1 秒恢复。E 可在准备或冷却中回收。Q 丢下仍是普通物品，必须重新部署。
5. **登高**。从结算台一侧朝带有 STEP UP 标牌的低台看，在地面蓝方块上部署，箭头对着虚线，保持 W 踩过板。可在空中转头。带着枪踩板时持有槽不变。
6. **两人接力**。到侧路矮台，在楼梯前平地把板朝开阔方向放好。拿枪射普通鼠，短按 Q 放枪，靠近按 E 搬运装鼠泡泡。站在板后方约 1.3 米，朝板面短按 Q。队友在侧前方看见鼠升空后，瞄着鼠短按鼓风机左键。横吹改落点，稍仰吹可增加落差。长按 Q 松开仍是蓄力投掷，1.2 秒满蓄。手持泡泡按左键才申请活捉。
7. **回球和结算**。从近处让出射弧线经过排球鼠胶囊，可以借台阶或落差对准。落点处的排球鼠也能接正上方来球。让受伤鼠撞墙或高坠，核对一张卡和一具本体。把本体再弹出去，回收压片，确认仍按原击败倍率入账。

## 工具与网络调用链

| 位置 | 负责的事情 |
| --- | --- |
| [MousePlaceablePickup](../../Source/MouseMouse/Items/MousePlaceablePickup.cpp) | 从夹笼移动过来的长按计时、预览、地面射线、净空检查、提交与松手清理。夹笼仍由 [MouseDeployableCaptureTool](../../Source/MouseMouse/Capture/MouseDeployableCaptureTool.cpp) 管捕获盒、偷夹和风推。 |
| [MouseLaunchPad.h](../../Source/MouseMouse/Items/Tools/MouseLaunchPad.h) 与 [实现](../../Source/MouseMouse/Items/Tools/MouseLaunchPad.cpp) | `AMouseLaunchPad` 继承 `AMousePlaceablePickup`，后者沿用 `AMousePickupActor` 的唯一持有关系。板没有捕获盒。 |
| [BP_LaunchPad](../../Content/MouseGame/Blueprints/BP_LaunchPad.uasset) | 直接父类为 `AMouseLaunchPad`。打开事件图，`BP_OnPadStateChanged` 连到 `Switch on EMousePadState`，五条执行线各自调用 `SetPadAppearance`，配置板面、箭头材质、抬升高度和触发声。Recovering 分支把 Lift 降到 0，并传入原创 0.35 秒 PCM 音效 `S_LaunchPad`。C++ 表现函数在 0.14 秒后回弹，Ready 分支抬到 5 cm。 |
| [关卡](../../Content/MouseGame/Maps/Lvl_P3A7_LaunchPadPlaytest.umap) | 沿用三种鼠、压片机、开局台、两档高差和原练习箱。新增补给框、起飞线、156 cm 高台、带标线的撞击墙和侧路备用枪、风机。外围挡墙防止飞出练习场。 |

- **Owning Client** 走角色已有 E、Q 和左键输入。E 经交互射线、服务器距离与视线检查后 `TryPickupActor → TryClaim`。长按只在本机创建不复制、无碰撞的临时预览和箭头。松手只发一次 `UFUNCTION(Server, Reliable) ServerRequestDeploy`，Host 在本地走相同校验。
- **Server** 核对 Holder、角色持有槽、Owner 和 Held 状态，按服务端眼位重做射线、地面坡度、净空与候选点距离检查。板接受静态、阻挡 Pawn 的支撑面。最终 Yaw 来自水平视向。成功后释放持有槽，调用 `OnPlaced`。最近部署者保存在弱引用 `LastDeployer`，释放后不再依赖 Owner。
- **Simulated Proxy** 根据原有附着、移动复制和 `UPROPERTY(ReplicatedUsing=OnRep_PadState)` 展现工具。`DOREPLIFETIME` 注册状态，服务端也调用相同表现逻辑。持有和板状态分别到达时重新应用持有规则。客户端不执行目标扫描、伤害和购买事务。
- **调参** 在 BP 的 Class Defaults 中修改。默认出射速度 990 cm/s，仰角 46°，水平分量约 688 cm/s，垂直分量约 712 cm/s。准备 0.55 秒，恢复 1 秒，板上触发高度 78 cm。预览使用原有合法与非法放置材质。触发时使用同一固定初速度覆盖原速度。

### 为什么冷却结束不会漏掉箱子

`OnPlaced → Arming → BecomeReady → ScanSurface`。仅处于 Ready 或 Recovering 的板在服务器每 0.04 秒做一次有向盒查询。恢复阶段继续移除已离开的接触，转 Ready 时立即重查。这样也能发现没有开启重叠事件的刚体。回收和 EndPlay 都会清理定时器，未增加目标 Tick。

先把壳换成原鼠或原物，再以根组件中心在140 × 140 cm 板面的局部 XY 内、中心高于板面和底部高度范围筛选，给贴地箱保留底座厚度与少量接触容差。已附着、持有、加工中的本体被排除。候选表以 Actor 为键，`LaunchedHere` 用弱引用记住当前接触。先转 Recovering，再遍历这一次的所有候选。目标必须实际离开判定区后再进入。玩家用 `LaunchCharacter(V, true, true)`，仍用原视角和空中控制。

P3-A7.1 在候选入表前增加 `IsSurfaceBlocked`。从物理板面检查到原物碰撞体的底面。有相互阻挡的静态平台时，板保持就绪，撤掉平台后下一次扫描即可发射。78 cm 范围不变。贴地刚体移交给飞行组件时做一次向上 0.5 cm 的扫掠，避免地面零深度接触让弹道立即停止。

## 外力、反击和捕获

[MouseRatBubble.cpp](../../Source/MouseMouse/Rat/MouseRatBubble.cpp) 的 `ApplyExternalLaunch` 检查权威、回合、生命和移动模式，放下偷来的工具，调用 AI 的 `InterruptForExternalMovement` 停止路径和当前任务，然后切入 CharacterMovement 的 Falling 并写速度。AI 每次决策都看 `IsExternalMovementActive`。P3-A7.1 起，非致死墙撞只消耗 `bImpactDamageConsumed` 所记录的伤害机会，`bImpactFlight` 继续覆盖裸鼠补风与排球反击。空中再进板区可重新起飞，不能重复扣血。真正落地后结束飞行，硬直结束才能恢复寻路。

| 问题 | 依据 |
| --- | --- |
| 这次击败归谁 | `ERatFlightSource` 记录 Bubble、Wind 或 LaunchPad。明确投掷或脱离支撑的自由泡泡开启 Bubble，原先未飞行而由风开启时记 Wind，板触发记 LaunchPad。发射者放在原载荷的 Instigator。另一块板或新投掷可换来源。连续风脉冲和回球保留该段发射来源，只有新开一段飞行才重置峰值。 |
| 能否回球 | [移动组件](../../Source/MouseMouse/Rat/MouseRatMovementComponent.cpp) 在 `HandleImpact` 与 `ProcessLanded` 都优先处理真实接触。判定依据是正在外力飞行、未手持和实际阻挡碰撞。原来的主动接近自由泡泡行为继续独立工作。[TryVolleyFlight](../../Source/MouseMouse/Rat/MouseRatVolley.cpp) 可选择发射者或其他玩家，防守者和目标单独记录，后续实际命中才产生玩家效果。 |
| 是否仍有泡泡 | `bBubbleWrapped` 与 `bBubbleCarried` 控制当前包裹与搬运。`bFlightHadBubble` 只记录本段飞行曾包裹。到期不刷新计时、不清除仍在飞行的速度与峰值。失去包裹后仍可发生跌落击败。 |
| 物体由谁移动 | [MousePackedPropShell](../../Source/MouseMouse/Items/Tools/MousePackedPropShell.cpp) 保留 Payload。鼠走角色移动，物品由 [UMouseDeflectableFlight](../../Source/MouseMouse/Items/Tools/MouseDeflectableFlight.cpp) 关闭刚体模拟后接管原物，停止后交回 Chaos。轻漂浮在强外力期间让出速度，仍包裹的自由载荷在近地恢复漂浮。 |
| 风如何接力 | [ApplyWindPulse](../../Source/MouseMouse/Items/Tools/MouseRatBlowerActor.cpp) 沿用服务器风锥、距离衰减和遮挡检查。裸鼠在 `IsInImpactFlight()` 时也接受三维风，普通地面鼠仍走原水平分支。 |

[伤害评估](../../Source/MouseMouse/Rat/RatBubbleImpactSettings.cpp) 使用碰撞前法向速度和实际峰值落差。弹射当下无伤害。致死时先在 [FRatCaptureContext](../../Source/MouseMouse/Capture/RatCaptureTypes.cpp) 锁定 `Capture.Method.LaunchPadImpact`、DefeatMethod、倍率和瞬态 `bHadBubble`，再清壳。原 BubbleImpact 的残留判断仍兼容。下一移动步后 `ResolveBubbleDefeat → CommitCapture` 生成一张独立鼠卡和一具同源 GUID 本体。残留由原有约 1.6 秒的视觉组件表现，本体可以立即搬运。

[压片机](../../Source/MouseMouse/Processing/MouseRatPressActor.cpp) 仍以来源卡 GUID 交给 GameState 的 `TryCommitRatChips` 单次入账。普通落地 ×1、重撞墙 ×2、高坠 ×3。再次发射本体不会改写 BodyData。鼠卡入库、鼠片和许可全队共享。

## 许可与补给配置

- [AMouseBlowerUpgradeStation](../../Source/MouseMouse/Core/MouseBlowerUpgradeStation.h) 新增 `EMouseTeamUpgrade`。默认 BelchBlower 保留旧蓝图和 `UpgradePrice=2`。关卡中选中 `P3A7_Upgrade`，Team Upgrade 为 LaunchPad，`LaunchPadPrice=3`，`SupplyClass=BP_LaunchPad`，`SupplyPoint=P3A7_TeamSupply`，位置为 (205, 1030, 22)。地图不预放板。
- [GameMode](../../Source/MouseMouse/MouseMouseGameMode.cpp) 的 `TryBuyTeamUpgrade` 复查买家控制权、当前世界、胜利、余额、切图与已购状态。只在候选快照中扣款并置位，`WriteTeamAssets` 同步写成功才 `ApplySavedPurchase`。同帧第二个请求看到已购买。写失败时余额、资格都保持原值。
- [GameState](../../Source/MouseMouse/Core/MouseMouseGameState.cpp) 的 `FMouseTeamEconomy` 同步余额、Unlocked 和 Available。`OnRep_TeamEconomy` 比较旧值，触发余额和升级委托。台面订阅 `OnTeamLaunchPadChanged`，同时根据 `LastResult` 显示交互结果。购买局只更新长期解锁。下个世界 `InitGameState → RestoreTeamAssets` 才启用 Available，`StartPlay` 按第一个配置完整的补给点生成一块可复制工具。加入和重生路径均不发放。
- [SaveGame](../../Source/MouseMouse/Persistence/MouseTeamSaveGame.h) 在版本 1 新增可选标签字段 `bLaunchPadUnlocked=false`。仅持久化许可，不保存板的位置、冷却或本局可用标记。原子替换、校验和及拒绝坏档的逻辑沿用旧实现。

## 2026-12-18 验证记录

[原始日志摘录](P3A7_Verification.txt) 保留了阶段、文件名、时间戳、关键样本和全部测试名。完整日志留在本机 `Saved/Logs/P3A7_*.log`，自动化以 `Saved/Automation/P3A7_{Verify,Regression}/index.json` 中的结果和逐项错误数为准。

| 验证 | 结果 |
| --- | --- |
| 正式构建 | UE 5.6.1-44394996，`MouseMouse Win64 Development` 和 `MouseMouseEditor Win64 Development` 均成功。首次游戏目标编译暴露了排球鼠及新增测试缺少寻路枚举定义的问题，两处都已直接包含 `Navigation/PathFollowingComponent.h`。已移除临时编辑器命令及其模块依赖。 |
| 内容 | 重载并编译 BP、核对 0.35 秒 PCM 音频后保存，0 错误、0 警告。导航日志出现 Recast RebuildAll 和目标 umap 保存，0 错误，1 条 CrowdManager 初始化时找不到 Recast 的警告。最终地图 Map Check 为 0 错误、0 警告。 |
| 专项 | `MouseMouse.P3A7` 共 6 项，5 项无警告，1 项带警告，0 失败，0 未运行。 |
| 全量及回归 | `MouseMouse` 共 51 项，39 项无警告，12 项带警告，0 失败，0 未运行。包括 P3-A4 购买和反喷、P3-A5 伤害与活捉、P3-A6 排球以及 P3-A6.1 顶部命中、裸箱和轻放。11 项既有警告来自无效捕获、坏档、写失败、无巢和临时世界导航等，新增 1 项来自故意把隔离存档设为只读。 |

启动日志仍有两条 `LogAutomationTest: Error: Condition failed`，在 `Initializing Engine` 和测试队列之前出现，P3-A6.1 已记录同一现象。这里保留记录，未定位引擎启动断言的根因。首次导入音效时触发过 Bink 解码 ensure，改用 PCM 后重新加载检查通过。导航警告在 PIE 结束阶段也出现过。

### 服务器临时世界

[MouseLaunchPadTests.cpp](../../Source/MouseMouse/Tests/MouseLaunchPadTests.cpp) 和 [MouseRoundTestWorld.h](../../Source/MouseMouse/Tests/MouseRoundTestWorld.h) 复用原单局测试环境。以下测试名共用前缀 `MouseMouse.P3A7.`。这些测试通过准备初始位置、鼠种参数、HP、存档和输入来构造场景，再推进真实 UE 世界。测击败和拦截时依靠实际移动与碰撞。

| 名称 | 关键断言和实测值 |
| --- | --- |
| DeployContactAndRecovery | 实例化真实 BP，拾取长按部署。玩家和自由鼠同时升空，玩家抱着的鼠继续附着。擦边无效。装物泡泡仅原箱具有飞行组件，刚体模拟关闭。冷却期进入的第二个箱子在就绪时触发，低顶下留在板面不连发，移出再进入才触发。冷却中回收并普通丢下，旧定时器不激活。 |
| FlightPausesAIAndSurvives | 普通、排球、偷夹三种配置起飞瞬间都保持 100 HP。0.68 秒后路径仍空闲，实际落地硬直后恢复决策。同高落差 271.0 cm，伤害 55.6，余 44.4 HP。 |
| BubbleAndBareWind | 玩家持真实鼓风机，从侧下方瞄准原鼠。0.14 秒内裸鼠速度由 (233, 0, 281) 变为 (63, 410, 392)，包裹鼠由 (233, 0, 281) 变为 (48, 469, 432)，单位为 cm/s。 |
| RealVolleyContacts | 四条独立弧线命中台阶上的排球鼠，裸鼠、鼠泡泡、裸箱和已有本体均记录同一场景内的防守者，X 速度反向且发射者不变。本体来自已有风击捕获，二次发射后 GUID、方法、击败方式和 ×3 倍率都保留。 |
| ExpiredBubbleImpactPair | 初始 20 HP，0.35 秒泡泡到期，空中加风并在下降到 300 cm 以下再补一次。按先前峰值算出落差 528.2 cm、伤害 119.8。仅一对同 GUID 产物，LaunchPadImpact、高坠、×3。残留消退，本体仍可压片并实际到账 3。 |
| LegacyTeamPurchaseAndSupply | [P3-A4 旧测试档](../../Source/MouseMouse/Tests/Fixtures/P3A4_Duo.sav) 复制到随机隔离槽，恢复 3 卡、1 鼠片和吸鼠器，新许可关闭。局中、余额不足、只读写失败均未购买。另设 7 鼠片，两名玩家同帧请求只扣至 4。下局恢复两项资格，3 次 PostLogin 仍只有原板。真实联网晚加入另见下表。 |

### 程序输入驱动的有渲染 PIE

在保存后的新地图运行。临时驱动通过视口 `InputKey` 发送 W、E、Q、空格和鼠标左键等，控制器设定视角，通过正式交互、RPC、碰撞和存档推进。双人使用同进程的 Listen Server 和独立客户端世界。名称对应 `Saved/Logs/P3A7_<名称>.log`。

| 记录 | 操作和结果 |
| --- | --- |
| Solo01，59.8 秒 | 空槽 `P3A7_Solo01` 未解锁、无板。泡泡枪来球被顶回击中发射者，鼓风机将排球鼠吹撞墙剩 5 HP，笼捕。其余两只用夹。拾取 3 卡、压 3 本体，花 3 鼠片，NEXT ROUND 后 0/3，补给点 1 块。 |
| Duo01，86.8 秒 | 空槽 `P3A7_Duo01`，回球实际命中 Client。两人完成 3 次捕获、拾卡和压片。Client 购买，两端余额 0，已解锁、尚不可用。Host 确认换局，恢复 3 卡、3 图鉴、0 鼠片，两端 0/3，许可可用、补给点仅 1 块 Inactive。 |
| HostFinal，23.7 秒 | 重开已购的 Duo01。Host 拾板、长按部署，枪包普通鼠、放枪、E 搬运、短 Q 上板。Client 补风，原鼠速度从 (−688, −17, 712) 到 (−140, −517, 531)。双方都检测到原鼠升空，落差 405.3 cm，余 5 HP。Host 持枪误踩后仍持枪。第三人晚加入仍共用原板。 |
| ClientFinal，25.6 秒 | 重开已购的 Solo01，交换操作者。Client 部署及送装鼠泡泡上板，Host 补风。双方读到板 Yaw −178.6°，发射者为 Client，原鼠速度从 (−687, −17, 712) 到 (−103, −503, 487)。落差 390.6 cm，余 5 HP。Client 带枪误踩、第三人晚加入检查通过。 |
| Ramp02，12.8 秒 | 单人从 (206, 624, 7) 附近的板保持 W 踩过，落到标记的 156 cm 高台，角色中心 (903, 620, 254)。 |

**验证边界**。经济流程先跑通，随后整理标牌、边界和起跳路线，再跑换手、晚加入和登高。PIE 中击中玩家的回球来自泡泡枪，板上四种载荷的反击由临时世界验证。PIE 后新增“抱鼠同时踩板”用例发现外壳查找会误认持有者，现已要求 `Shell->GetPayload() == &Actor`。修复后复跑了正式构建、专项和全量，未再重复整段 PIE。

已查看本机 `Saved/Screenshots/P3A7_{Supply,Preview,Ready,Jump,Landing}.png` 的 D3D12 画面，核对补给标识、预览、方向、颜色与登台。尚无真人连续操作、人工听音、跨机器弱网或打包版实测。临时 PIE 命令 `MouseMouse.TestP3A7` 及其 `-Duo`、`-PadCombo`、`-ClientFirst` 参数仅用于上述历史记录，交付版本没有这些入口。

## 交付版本复测

以下命令在仓库根目录的 Windows PowerShell 中运行，修改 `$engine` 即可切换本机 UE 安装位置。先关闭正在使用该项目的编辑器。脚本每次产生新的日志、报告和隔离槽名。测试结果要读 JSON，进程返回码单独不能说明用例是否通过。

```powershell
$root = (Get-Location).Path.Replace('\','/')
$engine = 'D:/UE_5.6/Engine'
$project = "$root/MouseMouse.uproject"
$cmd = "$engine/Binaries/Win64/UnrealEditor-Cmd.exe"
$map = '/Game/MouseGame/Maps/Lvl_P3A7_LaunchPadPlaytest'
$run = 'P3A7_' + [Guid]::NewGuid().ToString('N').Substring(0,8)
$common = @('-DisablePlugins=EngineWire','-NoAssetRegistryCacheWrite','-SCCProvider=None','-unattended','-nop4','-nosplash')
foreach ($target in 'MouseMouse','MouseMouseEditor') {
    & "$engine/Build/BatchFiles/Build.bat" $target Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE "-Log=$root/Saved/Logs/${run}_$target.log"
    if ($LASTEXITCODE -ne 0) { throw "$target build failed" }
}
foreach ($filter in 'MouseMouse.P3A7','MouseMouse') {
    $name = "${run}_" + $filter.Replace('.','_')
    $out = "$root/Saved/Automation/$name"
    & $cmd $project "-ExecCmds=Log LogMouseMouse Verbose,Automation RunTests $filter" '-TestExit=Automation Test Queue Empty' "-ReportExportPath=$out" -nullrhi @common "-MouseTeamSaveSlot=$name" "-abslog=$root/Saved/Logs/$name.log"
    if ($LASTEXITCODE -ne 0) { throw "$filter process failed" }
    $j = Get-Content -Raw -Encoding UTF8 -ErrorAction Stop "$out/index.json" | ConvertFrom-Json
    $j | Select-Object succeeded,succeededWithWarnings,failed,notRun
    if ($j.failed -or $j.notRun -or !$j.tests) { throw "Check $out/index.json" }
}
$log = "$root/Saved/Logs/${run}_MapCheck.log"
& $cmd $project $map -nullrhi '-ExecCmds=MAP CHECK NODIALOG,QUIT_EDITOR' @common "-MouseTeamSaveSlot=${run}_Map" "-abslog=$log"
Select-String -Path $log -Pattern 'MapCheck:'
```

修改关卡几何后，可用同一组变量执行下面的导航保存命令。它会重写目标 umap，日常只读检查可跳过。

```powershell
& $cmd $project -run=ResavePackages "-Package=$map" -BuildNavigationData -ProjectOnly -nullrhi @common "-MouseTeamSaveSlot=${run}_Nav" "-abslog=$root/Saved/Logs/${run}_Nav.log"
```

### 编辑器短测

1. 在以上 PowerShell 会话中执行下方命令打开新关。隔离槽由启动参数传给房主。要接着玩，保留本次 `$run` 的值。

   ```powershell
   & "$engine/Binaries/Win64/UnrealEditor.exe" $project $map "-MouseTeamSaveSlot=${run}_Play"
   ```

2. Play 选 1 人 Standalone 或 2 人 Play As Listen Server，同进程、新编辑器窗口。按本文开头流程完成首局。在控制台运行 `MouseMouse.DumpTeamSave`，核对付款前后 3 → 0 和 `launchPadUnlocked=1`。确认换局前场地无板，NEXT ROUND 后两端各看见同一块。
3. 一人部署到蓝框，另一人踩上高台。用 E 回收，Q 丢地等两秒，确认踩过不弹。再部署到侧路，完成泡泡接力，交换操作者。等绿色再踩，手持物应留在原槽。让第三位玩家晚加入，核对板数量、状态、位置和团队许可。
4. 在排球鼠附近用泡泡枪试一次回球。要试板上抛球，先让排球鼠站在弧线途经的台阶或落点处。检查被顶回的原载荷、真正命中后的反应和高坠产物。直接命令行复现稳定碰撞场景可运行上面的专项测试。
5. 换手复测抱鼠踩板。E 拾枪、左键包普通鼠、短 Q 放枪、E 拿泡泡，保持持有，直接 W 踩就绪板。观察者核对同一只鼠及其可见外壳在升空和落地后仍跟着持有者。交换 Host 和 Client 重试。另用短 Q 放到板上，由队友朝侧上方补风。撞墙后的摆位和验收数值见 [P3-A7.1](P3A71_ContinuousFlightFix_Report.md)。
