# P3-A3 偷夹鼠围捕试玩关

当前版本的活捉需要先把鼠打到 10 HP 或以下。出生区的泡泡枪与主路北侧低台操作见 [P3-A5.1 活捉复测](P3A51_LowHealthLiveCapture_ImplementationReport.md)。

## 打开关卡

在内容浏览器打开 `/Game/MouseGame/Maps/Lvl_P3A3_ThiefRat`，从默认出生点开始 PIE。从内容浏览器可直接进入本关。开发基线是核实过的 GitHub `main` `a784e5a1788eefe0b2c56fae64cbb631487effeb`，本地起点与远端一致。

本关在出生区放致死夹、活捉笼、鼓风机和压片机。绿色前区有第一只普通鼠，蓝色侧路有第二只。橙色主路通向试夹点和观察位，蓝色侧路从主路旁绕到鼠窝前的截击位。两条路在开阔的鼠窝前区汇合。两块推荐部署圆盘只提供地面提示，捕获由玩家布下的工具触发。

## 改动文件

- `Content/MouseGame/Maps/Lvl_P3A3_ThiefRat.umap` 保存关卡实例、墙体、标牌、推荐布置点、两个出生点、鼠窝、灯光、明确的 GameMode 配置和已烘焙导航。
- `Content/MouseGame/Maps/P3A3/` 保存试玩关的两个鼠鼠 Blueprint 子类和五个灰盒材质。侧路用蓝色标线，主路用橙色标线。威胁距离、逃跑距离、觅食距离和窝点在关卡实例设置。
- `Docs/Development/ProjectMemory.md` 记录试玩关入口和验证状态。

## 复用的流程

- 玩家用 **E** 触发交互，`TryExecuteInteraction()` 在服务器核实距离和遮挡，`AMousePickupActor::TryClaim()` 设置持有关系。**Q** 和持有人失效共享 `TryRelease()`。
- `AMouseDeployableCaptureTool` 在玩家按住左键时预览，松开提交服务器部署请求。夹、笼经过激活延时进入 Armed，捕获后进入 Triggered，可拾起后重新部署。
- `AMouseRatAIController` 用现有导航和 Timer 找夹、从侧后接近、显示黄色提示并叼走夹子。鼓风机的服务端风脉冲调用 `ApplyExternalHorizontalVelocityChange()`，命中可打断拆除或释放已叼走的夹子。落地后的夹子可回收。
- `URatCaptureAreaComponent` 的服务端重叠进入 `TryCapture()`，生成同 GUID 的鼠卡和本体。第一次拾卡才由现有 GameMode / GameState 更新本局目标。第 3 张卡触发胜利，原 HUD 从复制的对局快照读取结果。压片机按本体 GUID 结算，本局进度与长期存档分别处理。

## 复测步骤

1. 单人选择 **Play Standalone** 或单人 PIE。按 **E** 拿夹或笼，在绿色前区对地按住左键，看到预览后松开。可先在远处布一次空笼，再用 **E** 回收重布。捕获后分别试拾卡和用左键把本体投入压片机。
2. 沿蓝线找第二只普通鼠，再把笼搬到鼠窝前的蓝色圆盘附近。单人先布笼，再回去换鼓风机。双人把 **Net Mode** 设为 **Play As Listen Server**、人数设为 2，Host 可走蓝线带笼截击，Client 负责橙色主路上的试夹与追鼠。
3. 把致死夹放在主路橙色圆盘附近，退到观察位。看见黄色提示和叼夹后，追鼠者朝鼠鼠按住左键吹风。拾回夹子再部署。让队友先布笼，再从侧后方把鼠吹向笼口；直接用已有捕鼠工具抓到偷夹鼠也会产卡。
4. 用 Client 拾取第 3 张卡，查看两端 HUD。胜利后投入一个尚未加工的本体。可让第三个客户端在胜利后加入，再让一个持工具的客户端断开，确认原玩家能用 **E** 接手。
5. 用 `-MouseTeamSaveSlot=自定义槽名` 隔离复测。重开同一地图时，本局为 0/3。可用 `MouseMouse.DumpTeamSave` 查看长期收藏、图鉴和鼠片。

## 实测

### 单人 PIE

有渲染的 PIE 从正常 `PlayerStart` 开始。临时验证驱动通过游戏视口输入 **W**、**E**、**Q** 和鼠标左键并瞄准，角色按正常移动速度通过关卡，鼠鼠由实际 AI 和捕获重叠驱动。先在远离练习鼠的位置布空笼，回收重布后捕获第一只普通鼠。随后完成第二只普通鼠、实际偷夹、风力掉落、回收重布、活笼捕获偷夹鼠及 3/3 胜利。胜利后投料得到第 3 枚鼠片。到验证结束用时 102.9 秒，包含熟悉路线的脚本操作；5–8 分钟仍是首次玩家试玩的节奏目标，尚无首次玩家计时。日志 `Saved/Logs/P3A3_Solo_03.log`。

### 双人 Listen Server PIE

两名玩家均从本关出生点进入，Host 沿蓝色侧路把笼布到鼠窝前，Client 走主路布夹并撤开。现有 AI 亮起黄色拆夹提示、叼走夹子。Client 通过视口长按左键吹落夹子，用 **E** 回收并重新部署，再拾取第 3 张卡。两端的工具状态、3/3、胜利、3 张卡和 3 鼠片一致。第 3 个游戏视口在胜利后实际加入，收到同样的对局和工具状态。随后 Client 持笼断开网络连接，笼变为 Inactive，清除持有者、Owner 和附着，Host 用 **E** 拾回。用时 88.9 秒，含胜利后压片、晚加入和断线验证。日志 `Saved/Logs/P3A3_Duo_01.log`。

### 存档和经济

隔离槽 `P3A3_Solo_03` 中，第一只普通鼠先压后拾，第二只先拾后压，偷夹鼠在 3/3 胜利后压片。第 1 张卡放下再拾后仍为 1/3。退出编辑器 PIE 后，用独立游戏进程重新打开关卡，确认 0/3、3 个原 GUID 鼠卡、普通鼠图鉴计数 2、偷夹鼠图鉴计数 1 和 3 鼠片。日志 `Saved/Logs/P3A3_SaveRestart.log`。

### 自动化

`Automation RunTests MouseMouse` 29 项通过，0 失败，10 项带警告。结果 `Saved/Automation/P3A3/index.json`。

### 编译和重新打开

UE5.6.1 `MouseMouseEditor Win64 Development` 编译通过。重新打开试玩关后，编辑器地图检查为 0 错误、0 警告。复测驱动只用于编辑器验证，交付改动由地图、资产和文档组成。日志 `Saved/Logs/P3A3_Build.log`。
