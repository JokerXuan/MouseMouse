# P3-A8.4.2 偷夹鼠 · 发条包

基于 `main@d702333`。在 A101 原有的 `A101_Thief` 上更换表现。保留 `Rat.Thief`、原 DA、旧蓝图组件 ID、生命、速度、偷窃参数、导航、捕获和结算规则。未保存关卡改动。范围到偷夹鼠为止。

## 先看实机

[双人 Listen Server 主机画面，约 6 秒，原速 1280×720](P3A842/Heist_A101.mp4) · [口部近景](P3A842/Grip.png) · [验证记录](P3A842/Verification.txt)

视频取自 UE 5.6.1 打开 `/Game/MouseGame/Maps/Lvl_A101_House` 后的 PIE。主机使用跟拍相机，保留 HUD，抓取 168 个视口帧，按游戏时间戳在 30 fps 时间线上采样到 181 帧，无音轨。可以看到角色在夹子还未转移时停下拆夹，拿到后抬头、转身、跑开，最后松口。**灰色大方块是此图原有致死夹**。它使用 `BP_RatLethalTrap` 和 `SM_Door` 占位立方体，仍为 0.34 倍，边长 68 cm。黄色圆点是原拆夹提示。没有另造道具或缩小夹子。

| 接近 | 拆夹 | 搬运 | 松口 |
|---|---|---|---|
| [![接近](P3A842/Approach.png)](P3A842/Approach.png) | [![拆夹](P3A842/Dismantle.png)](P3A842/Dismantle.png) | [![搬运](P3A842/Carry.png)](P3A842/Carry.png) | [![松口](P3A842/Stash.png)](P3A842/Stash.png) |

| 风机打断 | 泡泡打断 | 起飞板触发 | 腾空 | 捕获本体 |
|---|---|---|---|---|
| ![风机](P3A842/Wind.png) | ![泡泡](P3A842/Bubble.png) | ![起飞板](P3A842/Board.png) | ![腾空](P3A842/Air.png) | ![本体](P3A842/Body.png) |

## 造型与资源

深紫灰背毛，奶油色胸腹，细长口鼻，折向脑后的粉耳。两片歪斜眼罩、左侧补线、挑高的浅金眉和小门牙保留俏皮感。背上塞了一个偏大的青色帆布包，露出玩具发条。包扣、发条、提手、眼罩和眉毛在 Blender 中分件可编辑。发条不参与拾取。沿背线分配包底和包顶权重，随骨盆和脊柱产生不同幅度的摆动。没有添加装饰骨骼。

| 正面 | 侧面 | 背面 | 约 45° |
|---|---|---|---|
| ![正面](P3A842/Front.png) | ![侧面](P3A842/Side.png) | ![背面](P3A842/Rear.png) | ![斜侧](P3A842/Quarter.png) |

[可编辑 Blender 5.3.1 工程](../../ArtSource/Characters/Rats/Thief/Rat_Thief.blend) · [重建与导出说明](../../ArtSource/Characters/Rats/Thief/README.md) · [骨架](P3A842/Rig.png) · [局部权重](P3A842/Weights.png) · [基础动作 GIF](P3A842/Basics.gif) · [专属动作 GIF](P3A842/Actions.gif)

- `ArtSource/Characters/Rats/Thief/build.py` 提供 sculpt、palette、pose 和步态。与 `preview.py` 分别调用相邻 Normal 目录的共用生成和检查入口。生成时先调整体表和眼睑，再采样局部短绒，最后仅合并导出副本。工程保存 63 个网格，23 个动作。GIF 为 Blender 动作抽帧预览，判断游戏节奏与真夹子的附着请看上方 PIE 视频。
- 标准 Idle 首帧含耳、尾和包的包围跨度约宽 55.71、长 93.07、高 52.81 cm，躯干宽 25.63 cm。躯干建模时横向收窄至 0.85，纵向拉到 1.045，降低肩背。口鼻和双颊连续变形，保留 LidHalf、LidShut。共享骨架不要求体表相同。
- 导出统计为 33,510 顶点，48,508 三角形，含 3,656 片局部绒毛，最多 3 个骨权，两个 UV 通道，单材质槽。与普通鼠共用短绒、虹膜和颜色通道。远景优先去除单片毛、补线与包扣小件，简化趾沟和眼窝，保留轮廓、耳、尾、颚和动作键。未做同屏压力测试或批量 LOD。

UE 内容以 `/Game/MouseGame/` 为根。

| 位置 | 用途 |
|---|---|
| `Blueprints/BP_Rat_Thief`、`Data/Rats/DA_Rat_Thief` | 原蓝图和定义。15 个无碰撞灰盒设为隐藏，保留拆夹提示。只在定义中接入标准 VisualProfile |
| `Characters/Rats/Thief/Meshes/SK_Rat_Thief`、`Characters/Rats/Thief/Blueprints/ABP_Rat_Thief` | 骨骼网格和继承 UMouseRatAnim 的动画蓝图，实际求值由原生代理完成 |
| `Characters/Rats/Thief/Animations/AS_Thief_*` | 8 段本鼠专属原地动作 |
| `Characters/Rats/Thief/Data/DA_Thief_Visual`、同目录 `DA_Thief_Slim`、`DA_Thief_Wide` | 1 个正式配置，另 2 个验证配置 |
| `Characters/Rats/Normal/Skeleton/SKEL_Rat`、`Characters/Rats/Normal/Materials/MI_MilkDrop` | 原 35 骨骨架和共享材质实例，使用 M_RatVelvet、T_RatFleece、T_RatIris |
| `Characters/Rats/Normal/Animations/AS_Rat_*` | 复用 Idle、Walk、Run、Sprint、Turn、Jump、Land、Hit、Eat、LookAround、Flee、Launch、Float、Wind、Rest |

`import_rat.py` 明确指定已有 Skeleton，导入前后校验骨架、单槽、眼睑和片段长度。编辑器中可在 DA_Rat_Thief 打开 VisualProfile 查看 Motions、StrideCm 和 TrapBite。测试其他比例时复制定义给临时实例，启动前指定 Slim 或 Wide，勿把正式定义保存成试验体型。


## 骨架、装配与动画接入

[三种配置的标准](P3A842/Carry.png) · [偏瘦](P3A842/Slim.png) · [宽躯干](P3A842/Wide.png) · [带夹逃跑和玩家比例](P3A842/Escape.png)

从 root 到 pelvis、spine_01、spine_02、neck 和 head，头部带 jaw、mouth、耳、眼和胡须，两对上下肢和 paw 独立，尾链 tail_01…09。沿用参考姿势和骨序。网格导入后鼻尖朝本地 +Y，组件偏航 -90° 对齐角色 +X。Actor 仍是 0.42 倍，A101 的胶囊半高 36.96、半径 14.28 cm，按此标定的 Visual 组件世界缩放为 1。耳朵、口鼻和尾巴超出胶囊，胶囊代表原有移动空间。网格无碰撞、不影响导航。身形、毛量、背包均不改生命或运动数值。

`FRatPose::Fit` 在组件空间调节躯干横向比例、关节高度和脚掌的前后行程。步距和脚掌位移使用同一 StepLength。下表来自 Blender --fit，每种 519 帧，单位 cm，三组最低足底均为 0。Float 按现有壳心计算，壳半径 47.31。

| Profile | TrunkWidth / ShortenLegsCm / StepLength | 实测躯干宽 | 最低尾部 | Float 最远点 | 张望高度 |
|---|---|---:|---:|---:|---:|
| Visual | 1 / 0 / 1 | 25.63 | 3.13 | 45.31 | 68.42 |
| Slim | 0.85 / 0.45 / 1.08 | 21.79 | 2.68 | 45.49 | 67.97 |
| Wide | 1.2 / 1.32 / 0.9 | 30.76 | 1.81 | 45.84 | 67.10 |

`--stride` 在四段专属移动中按着地相位检查脚骨相对预期路程的误差，三组均小于 0.01 cm。每组每段的包体与躯干三角面均保持相交接触。它检查源动作和 Fit 参数，实际转弯、过渡以及网络平滑仍可能有轻微滑步。

### 真实调用链

- [MouseRatCharacter.cpp](../../Source/MouseMouse/Rat/MouseRatCharacter.cpp) 中 OnConstruction 和 PostInitializeComponents 都按 RatDefinition 调用 Configure。原 CharacterMesh0 隐藏，实图读到的是榴弹发射器占位骨骼网格，AnimClass 为空。旧造型来自静态组件。现在保留父组件来继承网络平滑，子组件 `UMouseRatVisual` 显示新网格和 ABP。正式捕获仍由 CommitCapture 把当前 Profile 传入本体，播放 Rest，沿用物理根和原倍率。
- [MouseRatToolTheft.cpp](../../Source/MouseMouse/Rat/MouseRatToolTheft.cpp) 中服务端 SeekStealableTool 选取已设防且可接近的致死夹，FindToolApproach 避开捕获区。UpdateToolTheft 检查玩家、距离、目标版本及位置，转向并亮提示，再由 TryStealTool 复核。该操作仍在既有安全距离发动。拆卸表现为隔空伸爪，转移瞬间夹子吸附到嘴边，尚未做手爪到机关的接触 IK。
- TryStealTool 通过 [AMousePickupActor::TryClaim](../../Source/MouseMouse/Items/MousePickupActor.cpp) 建立 CarriedTool、HolderCharacter 和 Owner。ApplyHolderState 关闭物理和碰撞，用 SnapToTargetNotIncludingScale 把原夹子装到 Carry Point。工具自己的 OnHolderChanged 将 ToolState 置为 Held。更新动作不会创建夹子或变更归属。
- [MouseRatVisual.cpp](../../Source/MouseMouse/Rat/MouseRatVisual.cpp) 的 ApplyProfile 把参考网格坐标 TrapBite = (0,30.98,22.68) 用 jaw 的逆绑定矩阵转到颚骨空间。FinalizeBoneTransform 在姿势求值后更新原 Carry Point，将夹子局部包围盒的 (MinX,MaxY,MinZ) 角贴在接触点。朝向跟随角色平滑后的前向，偏转 45°，依据离胶囊底部的余量和夹子对角线限制俯角。保留真实尺寸，不继承颚骨的非均匀缩放。夹子离手后恢复原锚点，食物继续走旧接口。以后换掉立方体时应改用真实夹柄标记，并复验放下和靠墙表现。
- UpdateEscapeWithTool 在到达安全目标或超时时调用 DropCarriedTool。TryRelease 清除持有、解除附着、恢复 Inactive 与物理。成功后才通知 OnToolDeposited。现有藏匿是把原夹子丢在场景中，不会消失或计入食物库存。
- 风机调用 ApplyExternalHorizontalVelocityChange，泡泡调用 TryWrapInBubble，板面调用 ApplyExternalLaunch。原流程释放夹子并执行 InterruptForExternalMovement，ResetBehavior 清掉拆夹目标。外力、受击、包裹、落地优先于偷窃。夹子立即脱离，下一次表现采样切换动作，短暂混合旧姿势。回球沿用飞行与碰撞状态。释放、中断、销毁均不伪造正常藏匿。

| 服务器读到的状态 | 表现 |
|---|---|
| 无夹闲逛、静止 | Sneak、Idle、LookAround，转向沿用 Turn |
| Fleeing 的最初约 0.33 秒 | Suspicious 先歪头，运动时用 Flee 补足四肢，随后沿用逃跑动作，不新增 AI 等待 |
| ApproachingTool、IsDismantlingTool | ApproachTrap、StealTrap。工具仍为 Armed，玩家可中断 |
| 持有确认、普通搬运 | Celebrate 抬头眯眼，随后 CarryTrap，运动中用 CarryTrap 补足庆祝时的步态 |
| EscapingWithTool 且存在威胁 | IsEvadingWithTool 只读判断，切换 EscapeWithTrap |
| 正常放下 | HideTrap 约 0.4 秒，移动中下身继续走路 |

[MouseRatVisual.h](../../Source/MouseMouse/Rat/MouseRatVisual.h) 的 `UPROPERTY(EditAnywhere)` 对表现配置开放 TrapBite，零向量保持旧挂点。服务器独占 AI、伤害、持有、释放与捕获，Sample 只选择表现。沿用 `DOREPLIFETIME_CONDITION` 对 Profile 的初始复制和 `ReplicatedUsing=ApplyProfile`，Motion、StartedAt 及原有注视输入继续复制。动作转换时请求网络更新，没有逐帧可靠 RPC。玩家 Owning Client 提交输入，野鼠在玩家端是 Simulated Proxy。主机和客户端均由 UMouseRatAnim 创建 FRatPose，PreUpdate 取快照和服务器时间，Evaluate 取样、混合、Fit、Look。步态按实际速度、缩放和步距推进。网络核验比较动作名、组件及持有关系，不承诺每帧脚掌相位逐骨完全相同。


## 验证与复测

### 构建与自动化

- UE 5.6.1，Win64 Development。游戏目标和编辑器目标均构建成功。初次编译修正了成员遮蔽。游戏目标独立编译测试时还暴露了原用例对 EPathFollowingStatus::Idle 的间接包含依赖，已在测试源文件显式包含 Navigation/PathFollowingComponent.h。
- [MouseRatAITests.cpp](../../Source/MouseMouse/Tests/MouseRatAITests.cpp) 新增 `MouseMouse.P3A842.RealTheftGripAndInterrupts`。用 `IMPLEMENT_SIMPLE_AUTOMATION_TEST` 注册。三次建立带 Recast 的服务端临时世界，沿用现有夹具把初始目标置为 Armed，未写入偷窃成功状态。AI 自行寻路、拆夹、取得、转身和移动。检测同一工具、缩放和夹角位置，再分别检查自然放下、包裹和外力弹射。三体型的夹子底角到设定咬点的最大测量误差均显示 0.000 cm，夹子底角最低距测试地面 6.04 cm。这是几何锚点误差，不能替代口部实拍。
- `Automation RunTests MouseMouse.P3A842` 专项通过。收紧移动中采样后再跑 `Automation RunTests MouseMouse`，全量 69/69，56 项无警告、13 项带警告，0 失败、0 漏跑。新用例三次临时世界各有一条 UCrowdManager 查找 RecastNavMesh 的警告，实际投影、寻路、夹具状态转换均成功。引擎启动、队列开始前仍出现两条既有 Condition failed。没有抑制它们。
- 中途全量复跑曾有一次 68/69。旧用例 `MouseMouse.P3A2.DismantleInterruptionsAndContention` 在玩家拿走夹子和下一轮重新设防之间允许随机闲逛。测试把两鼠移回起点，残留的移动请求可能经过重新启用的触发区。仅在此临时世界把两只参赛鼠的 WanderRadius 设为 0，保留真实偷夹寻路、争抢、风机打断和原有断言。最终全量结果见上。另以 `-TestLoops=8` 联跑旧争抢与新咬合用例，各 8 次均成功。
- 最后用 UE 重新打开 A101 和 Lvl_P3A3_ThiefRat，均读到 DA_Rat_Thief、SK_Rat_Thief，旧 Thief 静态组件均不可见。两图 Map Check 均为 0 错误、0 警告。三个表现配置在 A101 的实际胶囊扫掠均可经过茶几下、沙发前和床下。相应同步寻路返回完整路径，约 292.7、240、312 cm。第一条导航路径有绕行。该项测量路径和通行净空，没有强制每只 AI 沿三条直线穿行。Visual 不参与导航，未改阻挡或重建地图。

### 程序驱动 A101 PIE

使用保存的正式地图、同进程双人 Play As Listen Server 和独立的 `-MouseTeamSaveSlot=Thief842_*`。起飞板用已有许可的存档副本，个人配置槽另隔离。临时编辑器探针已移除，Build.cs 恢复。使用实机渲染、程序控制相机与角色起点，均非真人试玩。

| 验收项 | 结果与边界 |
|---|---|
| 1–3 待机、寻路、潜行 | Wild 保留地图原鼠和 AI，自主取食、寻路，主客端均采到 Idle、Turn、Sneak、Eat、Run |
| 4、10 发现玩家与中止拆夹 | Block 在拆夹窗口把 Client 移入干扰范围。双方采到 Suspicious、Sprint，夹子仍 Armed，无持有者 |
| 5–8 接近、偷走、搬运、藏匿 | Movie 中主机通过原拾取接口拿到关卡夹子，视口按住并释放左键部署。移开玩家后将原鼠放在客厅起点，设临时巢点，清除旧寻路请求后 AI 自主选择目标。双方看到 ApproachTrap → StealTrap → Celebrate → CarryTrap → HideTrap，释放同一物体，状态回到 Inactive |
| 9 叼夹逃跑 | Pursuit 在鼠已运动后把 Client 移到后方形成威胁。两端采到 EscapeWithTrap，速度 250 cm/s，Holder 仍是原鼠 |
| 11、12 风机和泡泡 | Client 通过现有持有接口装备，视口左键施风或发射真实泡泡。搬运中断后原夹子无持有者、无附着，双方分别进入 Wind、Float。裸鼠风机为原有水平推力，没有增加垂直发射 |
| 13、14 弹射、落地和恢复 | 主机先部署板再部署夹。鼠叼夹自行踏板，释放工具，双方进入 Launch，采到腾空、落地受击 Hit、Idle，之后 AI 恢复为 Wandering/Sneak，实测地面速度约 215 cm/s。受击反应优先于普通 Land |
| 15、16 捕获与本体 | Catch 将鼠置于已部署夹上方使其下落进入捕获区，捕获后本体两端都是 DA_Thief_Visual / Rest。未手动清血或创建本体 |
| 17 同步与晚加入 | 主客两端核对 Profile、Motion、动画实例、Holder、Held、父 Actor 与 Carry Point。Join 在确认持有后请求第三人加入，等待时将服务器时间临时调到 0.12 倍，挂点同步后恢复。两客户端都采到 CarryTrap 和放下后的 HideTrap |
| 变体 | Slim、Wide 另开 PIE，以同一 BP 类的临时实例在首次复制前指定不同 Profile，保留同一 RatId。两端都完成偷夹与释放。临时实例使用类默认感知半径 800 cm，原关卡实例是 295 cm，未保存任何参数变化。只据此判断适配，不据此比较难度 |

### 复测方法与后续边界

1. 打开 A101，选择 `A101_Thief` 核对原定义，运行双人 Listen Server 并使用独立槽。把原致死夹放在偷夹鼠活动区可达的空地，留出侧向操作位置。两人退到感知范围外，观察黄色提示、抬头、咬住夹角、转身和松口。想观察逃跑时，等搬运后再从后方接近。
2. 分轮在黄色提示期间走近、叼走后从侧后方补风、用泡泡打包枪命中、让回程经过已部署的板。看夹子解除附着并可重新拾取，鼠在外力结束后恢复移动。另用有效致死夹捕获，检查本体外观。可在口部近景和远端视角交替观察。
3. 保持用户存档与工作区隔离。专项可在编辑器控制台运行上述 Automation 命令。变体几何复检见源工程 README。

本轮没有做真人双机、弱网丢包、专用服务器、打包、大量同屏和所有窄角转弯验证。夹子的原立方体很大，近墙有视觉穿插风险。未单独实测排球鼠回击叼夹鼠。未来排球鼠可先复用 SKEL_Rat、基础片段和 Fit，以专属 Profile 和既有顶球状态驱动头部动作。只有脊柱拓扑、接触点或尾链无法合理兼容时再评估独立骨架和重定向。本轮没有制作排球鼠和新工具。
