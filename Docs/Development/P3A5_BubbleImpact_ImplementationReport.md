# P3-A5 泡泡打包枪、鼠鼠生命值与碰撞击败

当前版本的泡泡 E 和笼捕都要求 0 < HP ≤ 10。用侧路低台从满血削到可活捉的步骤见 [P3-A5.1 活捉复测](P3A51_LowHealthLiveCapture_ImplementationReport.md)。

开发基线为本地 `main` 的 `47ec48d`，开始时工作区干净。项目使用 Unreal Engine 5.6.1。本轮复制 P3-A4 灰盒，在同一套角色、鼓风机和服务端结算中加入泡泡。

## 试玩入口

在内容浏览器打开 `/Game/MouseGame/Maps/Lvl_P3A5_BubbleImpactPlaytest`。出生区配有泡泡枪、鼓风机、夹和笼。压片机在绿色练习区入口旁。测试存档可通过启动参数 `-MouseTeamSaveSlot=P3A5_Playtest` 隔离。

- **绿色活捉区**。按 **E** 拿泡泡枪，瞄准鼠后点按左键。靠近泡泡鼠并按 **E**。拾卡后用 **Q** 放下鼠卡，再拾本体。对准压片机的投入口按左键投料。
- **橙色撞墙区**。从鼠和橙色墙的相反一侧站位。一人打泡泡，一人沿墙面法线方向按住左键，把泡泡鼠推向墙。
- **蓝色高坠区**。从蓝色楼梯上平台，从平台内侧打泡泡。队友用普通吹风把泡泡鼠吹过蓝色边沿，随后松开左键，在下方回收产物。也可在开阔处向上抬准星吹风，再松开左键观察落地。
- **侧路低台**。把鼓风机放在台阶旁，先打泡泡再换鼓风机，从台内侧吹过绿边就松手。鼠落地后继续活动，可以用泡泡枪再命中，准星指向时会看到剩余 HP。关内共四只练习鼠，本局任选三张正式鼠卡即可胜利。
- **工具切换**。单人可先把鼓风机放在射击点附近，打中后按 **Q** 放枪、按 **E** 换鼓风机。双人用 **Play As Listen Server** 和两个 PIE 玩家。按 **E** 拾起本体，按 **Q** 放到队友可见的位置。
- **轻杂物**。侧路的蓝箱可以被泡泡临时包裹，也能被风推动。原 P3-A4 关仍可打开，用原有鼠、夹笼、升级站和开局台复测旧玩法。
- **下一局**。收满三张卡后，单人玩家或房主面向压片机旁的橙色 **NEXT ROUND** 台按 **E**。已受理压片先结算，随后重载地图，从 0/3 开始并恢复团队资产。

## 可调参数

- `BP_BubbleGun` 继承 `AMouseBubbleGun`。默认飞速 600 cm/s、寿命 1.3 秒、两发至少间隔 0.85 秒。
- 鼓风机沿用 1000 cm 普通风场和原鼠鼠受力参数。飞行泡泡的风力加速度系数默认 2600 cm/s²，可在鼓风机配置中调整。
- `AMouseRatCharacter` 的 Bubble 配置默认为 100 HP、包裹 6.5 秒、初次抬升 365 cm/s、受力响应 1.15、速度上限 1650 cm/s、破泡踉跄 0.75 秒。包裹期间空中横向制动摩擦系数默认 1.2。可在鼠 Blueprint 调整，角色上的实例属性也可单独配置。
- `FRatBubbleImpactSettings` 取碰撞前速度在接触面法线方向上的闭合速度 `Vn`。撞墙需超过 350 cm/s，伤害为 `(Vn - 350) × 0.19`。落地需超过 480 cm/s 且有效落差至少 55 cm，伤害为 `(Vn - 480) × 0.09 + (高度 - 55) × 0.15`。默认单次伤害上限 140。
- 普通摔落 ×1、重撞墙 ×2、有效落差至少 330 cm 的高坠 ×3。倍率只取真正把 HP 降到零的那次碰撞。压片基础收益沿用 `URatProcessingRules::FixedChipYield`，旧本体缺省倍率为 1。
- 打包上限默认为 35 kg。杂物泡泡持续 3 秒，碰撞击败的本体泡泡持续 1.6 秒。物理网格、持有关系、败因和倍率保留在原 Actor 上。

## 源码调用链

### 泡泡命中、受力和扣血

`AMouseMouseCharacter::PrimaryUseStartedInput` 把左键按下交给手持道具。泡泡枪在本地持有人操作时请求 `ServerFire`。服务端核对 `Holder`、`Owner`、当前手持物、回合、射击间隔以及从眼位到弹道枪口的球扫掠，再用 `SpawnActorDeferred` 在首次物理更新前写入世界方向和速度。

`AMouseBubbleProjectile` 用 `UProjectileMovementComponent` 扫掠碰撞，服务端监听 `OnProjectileStop`。活鼠命中时 `TryWrapInBubble` 暂停 AI 并沿用角色移动。合格杂物命中时 `AMousePackedPropShell::TryPack` 给原模拟物体挂一个可复制外壳。

普通吹风、吸风和反喷共用 `AMouseRatBlowerActor::ApplyWindPulse` 的距离、风锥和遮挡检查。飞行泡泡改变弹道，包裹中的鼠经 `ApplyBubbleWind` 获得三维速度。原有普通鼠、队友、工具和场景物体仍走各自的受力路径。

`UMouseRatMovementComponent::MoveUpdatedComponentImpl` 按一次离地过程记录实际最高点。`HandleImpact` 和 `ProcessLanded` 把碰撞前的 `Velocity` 与服务端 `FHitResult` 交给 `RecordBubbleImpact`。速度与法线的点乘得到闭合速度。有效伤害当场扣血、清掉泡泡并进入恢复期，后续触点不会再消费同一个泡泡。

### 活捉或击败生成鼠卡与本体

鼠实现 `IMouseInteractable`。按 **E** 走原有角色交互，服务端复核包裹、存活、距离和视线后提交 `FRatCaptureContext::BubbleCatch`。夹和笼沿用 `TryCapture`。致死碰撞先用 `TOptional<FRatCaptureContext>` 锁住终局，移动结束后的 Timer 再生成产物。已锁定的碰撞可完成同一轮的提交，即使另一张卡恰好先触发胜利。

`CommitCapture` 沿用原有成对提交。鼠卡初始化出 GUID，本体复制同一 GUID、鼠种和种子。败因和倍率写入 `FCapturedRatBodyData`。两件产物均准备好后才开放碰撞和拾取。正式鼠卡首次拾取沿用现有 GameState 与 GameMode 的入库和计数。

落地鼠卡贴近地面时，若准星和枢轴两条服务端射线都未命中，拾取物允许额外检查距视点最近的碰撞表面。新射线仍必须先命中该道具，平台、地板或其他角色能照常遮挡拾取。

### 本体倍率进入鼠片余额

本体的复制数据随同一个 Actor 搬运、丢下、受风和换持有人。压片机从 `ScanIntake` 到 `FinishProcessing`，由 `URatProcessingRules::CalculateRatChipYield` 把基础收益乘本体倍率。`AMouseMouseGameState::TryCommitRatChips` 按卡 GUID 去重并增加余额，再由 `SaveTeamAssets` 保存长期资产。

## 联机职责

- **Server** 管理 HP、包裹 Timer、碰撞结果、终局、鼠卡、本体、工具占有与鼠片余额。
- **Owning Client** 传递正常按键并在本地扫描准星，使用已有复制数据绘制血条或败因。查看血条无需向服务端发 RPC。
- **其他客户端** 观察角色及弹道移动，以及通过 `ReplicatedUsing` 和 `OnRep_Health` 更新的泡泡和血条。本体数据在 Actor 首次同步时复制。

## 主要文件

- `Content/MouseGame/Maps/Lvl_P3A5_BubbleImpactPlaytest.umap`、`Content/MouseGame/Blueprints/BP_BubbleGun.uasset`、`Content/MouseGame/Materials/M_RatBubble.uasset`
- `Items/Tools/MouseBubbleGun`、`MouseBubbleProjectile`、`MouseBubbleVisualComponent`、`MousePackedPropShell`、`MouseRatBlowerActor`
- `Rat/MouseRatCharacter`、`MouseRatBubble.cpp`、`MouseRatMovementComponent`、`RatBubbleImpactSettings`
- `Capture/RatCaptureTypes`、`Items/RatBody`、`Processing/RatProcessingRules.cpp`、`UI/MouseWorldStatusComponent`、`MouseMousePlayerController`
- `Tests/MouseRoundObjectiveTests.cpp` 收录 P3-A5 服务端回归。

## 验证记录

UE 5.6.1 的 Win64 Development Editor 已成功编译。新增关缩小高坠横向漂移后重建并保存导航，实际打开独立地图的 Map Check 为 0 错误、0 警告。

PIE 驱动向实际视口发送 W、E、Q 和鼠标按键，瞄准使用玩家控制器的旋转。弹道、寻路、碰撞和入账均由游戏运行。每次测试使用独立槽。

- `Saved/Logs/P3A5_Solo05.log`。从正常出生点按 E 拿枪，左键命中，再按 E 活捉。拾正式卡进入 1/3，搬本体并投料，获得 1 鼠片。实际视口截图 `Saved/Screenshots/P3A5_LiveBubble.png` 显示泡泡壳和 100 HP 活捉提示。
- `Saved/Logs/P3A5_Low05.log`。单人先把鼓风机放在低台台阶旁，打中后转身把枪放在平地，再换鼓风机吹鼠下台。落差 143.3 cm，扣 17.1 HP 后 AI 恢复移动。玩家从平地拾回同一把枪，再命中时读取到 82.9 HP。世界血条显示向上取整的 83 HP，截图在 `Saved/Screenshots/P3A5_RemainingHP.png`。
- `Saved/Logs/P3A5_Duo04.log`。Host 打泡泡，Client 先用普通风撞墙，最后一击为 105.7 伤害，双方本体显示 ×2。交换工具后，Client 打泡泡，Host 把鼠吹出高台，实际落差 640.5 cm，双方本体显示 ×3。两具本体均经队友拾取、换位、放下再压片。两端确认余额先到 2 再到 5，拾取两张独立鼠卡后进度一致为 2/3。
- `Saved/Logs/P3A5_DuoLow01.log`。Host 打中低台鼠，Client 用普通风吹落。落差 143.3 cm，扣 17.1 HP 后存活，双方收到同一剩余血量。
- `Saved/Logs/P3A5_Race01.log`。Client 先把鼠撞到剩 37.1 HP。再次包住后，Client 对墙边鼠再开风，Host 同时按 E。服务端接受活捉，两端只看到一张卡和一具同 GUID 的本体，未拾卡前计数保持 0/3。
- `Saved/Logs/P3A5_OldBelch01.log`。P3-A4 双人 Listen Server PIE 用隔离的已升级槽验证吸风、提前松开、偏喷、Client 调整后反喷入笼及晚加入。旧槽恢复了 3 张卡、图鉴、1 鼠片和团队升级。
- `Saved/Logs/P3A5_OldTravel01.log`。P3-A4 双人从空槽正常布笼、观察偷夹、Client 吹落并回收重布、捕获与拾卡。房主在加工最后一具本体时用 E 开下一局，两端回到 0/3，恢复 3 张同 GUID 的卡、2 个图鉴条目和 3 鼠片。
- 最终交付源码已移出临时 PIE 驱动并重新编译，日志为 `Saved/Logs/P3A5_FinalBuild.log`。`Automation RunTests MouseMouse` 共 35 项通过，其中 11 项既有用例伴随警告，新增三项均无警告。覆盖枪口和 E 交互遮挡、实际掠墙、轻摔、高坠、竞态产物、压片倍率、风拨飞行泡泡，以及轻箱在原 Actor 保持物理。完整结果见 `Saved/Automation/P3A5Final/index.json`。
