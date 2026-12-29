# MouseMouse 仓库开发规范

《鼠鼠我呀今天不回家吃饭了捏》是 Windows PC 第一人称合作捕鼠游戏，UE 5.6.1，支持单人和多人 Listen Server。可玩性优先，让鼠鼠、工具、环境物理和队友误操作引发连锁笑料。

## 开始任务

1. 读本文件和 [项目记忆](Docs/Development/ProjectMemory.md)，按需查实施报告和验证记录。设计见 `项目长期指令.txt`。核对源码调用链、配置、资产和测试，旧报告只代表当时版本。
2. 核对分支、HEAD、`git status -sb` 和差异，保护已有改动。用户要求查远程时重新访问 GitHub 最新提交并比较，失败说明限制，勿凭记忆判断。
3. 小改直接做。复杂任务先分析归属、数据流、网络权威、资产依赖、兼容性和测试，再渐进实施。只做指定任务，不擅自重构、改无关资产、切分支、重置、清理、覆盖、提交或推送。

## 工程入口

- 模块 `Source/MouseMouse/` 和资产目录 `Content/MouseGame/` 并存，勿改名。`Config/` 管启动、输入和打包。默认地图 `/Game/MouseGame/Maps/Lvl_A101_House`，第一人称蓝图在 `Content/FirstPerson/Blueprints/`。
- `AMouseMouseGameMode` 管目标、购买、存档与换局。`AMouseMouseGameState` 复制阶段、进度和团队资产。`AMouseMousePlayerController` 配置本地输入和 HUD，界面绑定委托后立即读快照。
- `AMouseMouseCharacter` 管相机、输入和单个持有槽。`UMouseInteractionComponent` 查目标，服务端复核距离、视线及接口。`AMousePickupActor` 统一拾取和释放。杂物和铰链门见 `World/`。
- `Rat/` 的 `AMouseRatCharacter` 管生命、外力和捕获，`AMouseRatAIController` 管寻食、避险、偷夹和顶球。夹笼见 `Capture/`，风机、泡泡和起飞板见 `Items/Tools/`。
- `AMouseCrewPlayerState` 校验并复制外观 ID 和颜色，与团队经济分离。保留胶囊、相机和 `HoldPoint`，核对本地手部与远端全身。

## UE 与联机

- 核心 Gameplay、权威状态和高频逻辑优先 C++，表现与调参优先 Blueprint、Data Asset。复用接口与组件，优先组合和数据驱动。避免深继承、多余 Manager、Subsystem、Tick、RPC 和重复扫描。GAS、StateTree、Mass 按需引入，别为设想搭框架。
- 改反射、枚举、复制、序列化和引用前检查蓝图子类、关卡实例、Cook 与旧档兼容，保持 ID 稳定。
- Server 决定鼠 AI、生命和伤害、捕获资格及产物、本体与工具状态、鼠卡生成入库、压片、库存、购买解锁、存档恢复和目标胜负。Owning Client 管输入、预测、UI 和视听反馈，通过自己拥有的对象发 RPC。Simulated Proxy 按复制结果表现远端。
- 服务端复核权限、阶段、持有和目标，防重复触发与同帧争抢。用 Replication 和 OnRep 恢复状态，考虑引用顺序、房主刷新、晚加入、断线释放及换局。

## 玩法约束

- 默认目标驱动，无统一强制倒计时。正式卡首次有效拾取按 GUID 入库并登记图鉴，仅进行中计目标，交接不重复。预放测试卡只影响本局图鉴显示。胜利冻结目标，已有本体仍可加工。
- `CommitCapture` 统一检查活捉门槛 `0 < Health <= 10`，含 10。撞击归零或致死夹命中走击败。包裹和搬运不算活捉。E 拿泡泡，手持装鼠泡泡按左键尝试活捉。壳与原物共用一槽。
- 风机尽量影响可移动物和队友，考虑遮挡、质量、状态与能力。保留风机、泡泡枪、起飞板、鼠种与环境的接力。板面到原物底部有静态阻挡时不得穿层触发。
- 碰撞看法向速度，落地还看有效落差。分开维护 `bImpactFlight` 和 `bImpactDamageConsumed`。非致死撞墙后仍能三维补风和碰撞回球，AI 暂停寻路。补风与回球保留来源、峰值和泡泡历史，同段最多扣血一次，落地、拾取或捕获时清理。
- `URatDefinition` 定义鼠种，`FRatCardInstance` 标识收藏个体。捕获或击败成对生成同源 GUID 的卡和本体，失败回滚。本体记录捕获方式、击败方式和倍率。压片完成时按倍率计鼠片，GameState 按来源 GUID 防重。
- 持有不改变归属。团队共享鼠卡、正式图鉴、鼠片和解锁，由 `UMouseTeamSaveGame` 保存。购买先保存再公布，下局生效。房主换局等在制批次结算，重置目标、清空场上本体。有许可和补给配置时开局只发一块起飞板，晚加入不增发。

## 物理与资产

- 用 Chaos 制造意外，伤害、捕获和收益由服务器确认。保留拾取、投掷、释放与物理恢复链，检查持有槽、Owner、附着、碰撞和质量。杂物不直接伤鼠或发奖。
- 分开视觉、简单碰撞和导航阻挡。对齐底面和支撑面，防穿插与共面闪烁，检查鼠道、门、射线和部署。地图文字同步维护 `Content/MouseGame/Localization/Map/` 中英表，默认简体中文。
- 保护 `ArtSource/` 下 Blender 源文件和 UE 导入关系，先查脚本覆盖范围。勿随意改名或删除资产。遵循 `.gitattributes`、Git LFS 和 `.gitignore`。勿提交 Binaries、Intermediate、Saved、DerivedDataCache。

## 构建与验证

纯文档免构建。改 C++ 在根目录运行，按安装位置改路径，必要时换成 `MouseMouse Win64 Development`。

```powershell
& 'D:/UE_5.6/Engine/Build/BatchFiles/Build.bat' MouseMouseEditor Win64 Development "-Project=$PWD/MouseMouse.uproject" -WaitMutex -NoHotReloadFromIDE
```

- 用例在 `Source/MouseMouse/Tests/`。编辑器控制台用 `Automation RunTests MouseMouse`，专项换用 `MouseMouse.P3A7` 等前缀。查失败、警告和漏跑。批处理见 [起飞板报告](Docs/Development/P3A7_LaunchPad_ImplementationReport.md)。
- 非 Shipping 启动用新槽如 `-MouseTeamSaveSlot=Review_01`，房主用 `MouseMouse.DumpTeamSave` 对照运行值与磁盘。换装用 `CrewPreset 1`。
- 单人 PIE 后选 2 人 Play As Listen Server，由 Client 实际输入并核对两端。按需测争抢、断线、晚加入和跨局恢复。改关卡做 Map Check，改几何或导航阻挡后重建并保存导航。改 A101 家具跑 `Automation RunTests MouseMouse.A101.VerticalClearance` 并低视角走查。

## 交付

- 运行 `git diff --check`，检查工作区和新文件。功能开发后更新项目记忆中的状态、验证与限制，重要阶段在同目录补报告。如实区分静态检查、编译、自动化（含服务端临时世界）、脚本驱动 PIE、真人试玩及未验证项。
- 说明文件变更、限制、编辑器配置、人工复测步骤和预期。新增或审查代码时按复杂度结合源码讲清类和函数、C++ 语法、UE 宏、调用链、两端职责和复制、蓝图配置、测试与常见问题。
