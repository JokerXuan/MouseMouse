# P3-A8.2.1｜A101 住宅客厅卡通视觉样板

2026-12-28 · UE 5.6.1 · [基线 f6602da](https://github.com/JokerXuan/MouseMouse/commit/f6602da2a2ed08197559cac48106502d20381bad) · [正式关卡](../../Content/MouseGame/Maps/Lvl_A101_House.umap) · [Blender 源文件](../../ArtSource/A101/A101_Lounge.blend) · [运行记录和文件摘要](P3A821/Verification.txt)

**范围到客厅为止。** 原 700 × 600 cm 净空、门洞、出生点、房间连接、补给点及其余七区沿用灰盒版本。打开 `/Game/MouseGame/Maps/Lvl_A101_House` 直接可见新家具。没有改启动地图、工具蓝图、捕获或经济规则。

![原生第一人称相机看向沙发和茶几](P3A821/07_FirstPerson.png)

## 在 UE 中复查

1. 打开 `MouseMouse.uproject`，在内容浏览器双击 `/Game/MouseGame/Maps/Lvl_A101_House`。大纲中展开 `A101/02_Lounge/Art`，选中 `A101_Art_Sofa` 按 F 聚焦。用 Lit 看材质，按 P 看导航，用 Player Collision 看阻挡。原有简化阻挡体归入同级 `Collision`。
2. 在新编辑器窗口 Play，从出生区穿过已开启的门。第一张图的角色站位约为 (159, 183, 98)，朝向 Yaw 32°、Pitch −16°。试着从沙发两侧绕到背后，再走到茶几和电视柜之间。
3. 联机选择 2 Players、Play As Listen Server。可在启动编辑器时指定独立的 `-MouseTeamSaveSlot=A821_Review`，避免碰到日常团队存档。空槽按原规则先花 3 鼠片购买弹射板许可，下一局在 TEAM SUPPLY 取板。看家具和五件杂物无需许可。

## 画面对比与取景

[改造前的客厅](P3A821/00_Graybox.png) 来自 12 月 22 日灰盒 PIE 留档。原场景用方块拼成底座、座垫和靠背，茶几是薄板加方腿，电视是黑屏和彩色圆片。原有五件可拾物以基本形状区分。

这一版以杏橙色三座沙发、青绿色单椅和花瓣地毯围出活动区。靠背逐块鼓起，坐垫配滚边，桌脚和椅脚统一用外撇木腿和金色脚套。圆角电视有双天线、旋钮、扬声器和原创落日鼠脸图案。画框、太阳钟、窗帘、护墙板和拼木地面只覆盖客厅内侧。

下列图片均由 D3D12 在正式 A101 的 PIE 视口直接保存。01–06、08 使用临时相机，07 使用角色自身第一人称相机。截图请求关闭了屏幕 UI，世界空间的拾取提示仍可见。05、06 调整了角色和鼠的起点以便同框，弹射板由输入部署，泡泡由枪弹命中产生。06 拍的是板已就绪时的包裹效果，另一次踩板起飞的记录见下文。

| 视角 | 重点 |
| --- | --- |
| [01 入口](P3A821/01_Entrance.png) | 看沙发、茶几、柜后通道与三个出口的相对位置 |
| [02 俯视全景](P3A821/02_Overview.png) | 看两侧绕行空间、供给区和开门扇 |
| [03 沙发与茶几](P3A821/03_Sofa.png) | 看布纹、滚边、扶手、坐垫分层和桌脚 |
| [04 电视柜、单椅与窗饰](P3A821/04_TV.png) | 看电视下方原有洞口与周围支撑 |
| [05 玩家与鼠的实际比例](P3A821/05_Scale.png) | 玩家胶囊高 192 cm，普通鼠高 73.92 cm |
| [06 鼠泡泡与弹射板](P3A821/06_PadBubble.png) | 原鼠、外壳、世界交互提示、起飞板和家具同框 |
| [07 第一人称](P3A821/07_FirstPerson.png) | 角色站在入口内侧的常规视野 |
| [08 桌面近景](P3A821/08_Props.png) | 看遥控器按键、精装书、杯把和抱枕细节 |

![沙发与茶几](P3A821/03_Sofa.png)

![电视柜、单椅与窗饰](P3A821/04_TV.png)

![装鼠泡泡和已部署的弹射板](P3A821/06_PadBubble.png)

## 资产和制作方式

先读回 UE 场景并检查项目资产。原有模型库以基础体、原型门和工具为主，未找到可直接替换整组客厅家具的成套资源。使用本机 Blender 5.3.1 后台建模，按厘米制作、分材质槽、生成 UV 和法线，经 FBX 导入 UE Static Mesh。未下载外部模型或贴图。源文件已重新打开核对，包含 20 个可编辑网格、打包的纹理和 `UE_Palette.json` 文本。源文件按类型分组展示，单独重新导出时把目标对象移到原点，保持单位比例 0.01，前向 −Y、上向 Z。中间 FBX 放在本机 `Saved/Temp/A821/fbx`，换机重导可从 Blender 源文件重新导出，再用 Reimport With New File 选取。

- [模型目录](../../Content/MouseGame/Environment/A101/Meshes/Furniture/LivingRoom) 对应 `/Game/MouseGame/Environment/A101/Meshes/Furniture/LivingRoom/`。下表名称统一省略 `SM_A101_`。20 个网格在地图中使用 32 次，包括 27 个纯视觉实例和五件实体杂物。
- [材质目录](../../Content/MouseGame/Environment/A101/Materials) 对应 `/Game/MouseGame/Environment/A101/Materials/`。UE 主材质 `M_A101_ToyHouse` 配 39 个 `MI_A101_*`，用 Paint、Finish、TextureStrength、Roughness 和 Warmth 调整颜色、纹理通道、强度、粗糙度及微量自发光。共用 [T_A101_Grain](../../Content/MouseGame/Environment/A101/Textures/T_A101_Grain.uasset)，1024 × 1024，RGB 分别为木纹、编织和细斑点，按线性 Masks 采样。沙发用 Apricot / Melon / Tomato，单椅用 Robin / Surf / Lagoon，桌面与柜体用 Maple / Oak / Walnut。
- 保留全图定向光与天光。客厅原有 `A101_LivingLight` 保留供电标签，调整到 (230, 394, 224)，强度 32、影响半径 265 cm。窗侧新增一盏局部柔光，强度 19、半径 335 cm。两灯开启投影，光源半径 26 和 46 cm。未改全局后处理、Bloom 或曝光。
- 沿用 `/Game/MouseGame/Maps/A101/BP_A101_Normal` 和 `/Game/MouseGame/Blueprints/` 下的 `BP_BubbleGun`、`BP_RatBlower`、`BP_LaunchPad`、`BP_RatCage`、`BP_RatLethalTrap`。未新增家具蓝图或开关。门和杂物继续用原有 C++ Actor。仅对这份 Blender 源文件及本报告图片目录增加 Git 忽略规则例外。

## 碰撞和实际尺寸

下表为 UE 读回的近似世界包围盒，单位 cm，顺序为 X × Y × Z。圆角、脚套和天线计入可见外廓。装饰网格全部为 NoCollision，不生成重叠，不影响导航。大型家具继续用独立的隐藏 BlockAll 盒体，关闭其可见性与阴影。没有用细分网格作导航碰撞。

| 网格 | 外廓 | 实际阻挡与通路 |
| --- | --- | --- |
| Sofa | 237 × 96 × 131 | 保留原 228 × 86 底座、靠背和两扶手四个盒体。后方及两侧通路不变 |
| Chair | 90 × 82 × 105 | 原 76 × 79 底座与椅背，保留入口门扇间隙 |
| Table | 128 × 62 × 89 | 桌面盒 128 × 62 × 10，中心高 84.5。四条腿各 12 × 12 × 80。桌面阻挡物体和射线，导航只受桌腿影响 |
| Console、Broadcast | 229 × 62 × 116，182 × 49 × 160 | 保留原四腿与柜板，柜板下净高 106。电视主体阻挡改为 182 × 32 × 110，中心高 176，天线不阻挡。通向墙后的小洞保持畅通 |
| Sideboard | 148 × 60 × 76 | 原 144 × 54 × 74 实体盒支撑装饰盒 |
| Lamp、Plant | 62 × 62 × 188，80 × 70 × 124 | 沿用无阻挡装饰策略，小盆栽复用 0.52 倍模型 |
| Rug、Parquet | 344 × 258 × 2，700 × 600 薄饰面 | 原结构地板继续承受角色、投掷物和工具放置检测 |
| Landscape、Clock、Window、Panel、Pelmet | 画框宽 117，钟直径约 97，窗饰宽 202 | 贴在客厅内侧，分段避开门洞、标牌及电视柜鼠洞 |

**茶几高度是本轮最影响玩法的调整。** 原来桌底高 44，鼠胶囊高 73.92，实际无法穿过。保留原 XY、腿位和桌面厚度，将桌底抬到 79.5、桌面顶到 89.5。普通鼠站立时中心约 39.11，胶囊顶约 76.07。实走时从 Y=146 一侧穿到 Y=320 一侧，桌下采样 (374.81, 229.32, 39.11)。因此这张茶几比例偏高，评审时请结合 05 和 07 看实际观感。

### 可拾取物

沿用五个关卡实例。下列外廓为网格本地尺寸，不包含摆放旋转。原先五件均为 0.38 kg。保留 CCD、忽略 Pawn、不影响导航，碰撞音沿用原有设置。没有新的伤害、捕获、结算或掉落逻辑。

| 原 Actor 与网格后缀 | 外廓 cm | 质量 kg | 简单碰撞 |
| --- | --- | --- | --- |
| A101_Remote / Remote | 12 × 25 × 6.1 | 0.18 | 1 盒 |
| A101_Novel / Novel | 25.5 × 34.5 × 8 | 0.43 | 1 盒 |
| A101_Mug / Mug | 25.9 × 18.8 × 20 | 0.34 | 1 个 26-DOP 凸包，杯把孔不单独模拟 |
| A101_Pillow / Pillow | 42.8 × 36.8 × 23.5 | 0.29 | 1 个 26-DOP 凸包 |
| A101_Keepsake / Keepsake | 34.4 × 30.4 × 30.9 | 0.56 | 1 盒 |

[AMousePickupActor](../../Source/MouseMouse/Items/MousePickupActor.cpp) 继续管理持有人、附着和复制。[AMouseHouseholdProp](../../Source/MouseMouse/World/MouseHouseholdProp.cpp) 的 OnConstruction 应用质量，OnHolderChanged 对释放路径做盒扫，PrimaryUseStarted 请求 ServerThrow，由服务器释放并设置线速度与角速度。OnPropHit 仍仅在已配置 ImpactSound 时触发原有的轻响。未添加声音资产或修改 RPC。

## 实际验证

[摘录](P3A821/Verification.txt) 按本机 `Saved/Logs/A821_*.log` 场次分组，并附地图、源文件、截图的 SHA-256。临时编辑器探针已移到本机 `Saved/Temp/A821`，构建规则已恢复，正式 `Source` 无改动。

| 检查 | 结果与证据 |
| --- | --- |
| 范围复核 | 改前读取 623 个 A101 标签，保存后重新打开读到 609 个。排除客厅替换对象与客厅灯后，含保留的夹笼、标牌和补给区在内，557 个对象的记录字段差异为 0。核对类、目录、变换、标签及适用的网格、材质、碰撞预设、导航、物理、包围盒、重量、标牌文本和点光强度。未对每个蓝图内部属性做二进制比对 |
| Win64 Development | 移除探针后运行 MouseMouse，UBT 返回 Target is up to date、Succeeded。MouseMouseEditor 重新编译并链接成功 |
| 导航 | 仅对正式关卡执行 ResavePackages 的 BuildNavigationData，Recast RebuildAll 后写回 umap。退出 0，清理阶段有一条 CrowdManager 找不到 Recast 实例的警告。PIE 下茶几、沙发、电视柜、三个存粮点及原房间路径均可达 |
| Map Check | `MAP CHECK NODIALOG` 为 0 错误、0 警告。首次完成后普通 Quit 没有退出无窗口编辑器，关闭该次检查进程后以 QUIT_EDITOR 复跑，结果相同，退出 0 |
| 服务端临时世界自动化 | `Automation RunTests MouseMouse.A101` 两项均成功，覆盖门净空、持有槽和释放。[测试源码](../../Source/MouseMouse/Tests/MouseHouseTests.cpp) |
| 全量自动化 | `Automation RunTests MouseMouse` 共 56 项成功，其中 44 项无警告、12 项带警告，失败和未运行均为 0。按用例路径比对，警告计数与灰盒版一致。报告为本机 `Saved/Automation/A821_House/index.json` 和 `A821_Full/index.json`。编辑器启动时另有两行已在基线出现的 `LogAutomationTest: Error: Condition failed`，独立 Map Check 启动也有，未归入测试失败 |

### 正式地图程序输入 PIE

通过临时编辑器命令启动真实 PIE。联机为单进程两窗口、2 Players、Listen Server，按场次使用独立 `A821_*` 存档。夹笼和杂物用原关卡实例，涉及板的测试从已有许可的独立测试槽复制起始存档。使用视口键鼠输入和脚本转向。行走测试从出生点起步，交互分项会设置受控起点，泡泡和风力测试会暂停目标鼠自主择路以便瞄准。没有直接写入持有、包裹、武装、起飞或投掷结果。

| 场次 | 实际操作与采样 |
| --- | --- |
| Walk1、Players | 单人 W 走完 31 个检查点，经过客厅及原主次循环和支线。双人从原出生区先后按 W 经入口进入客厅，Host 到沙发后方，Client 到茶几右侧，同时核对服务器位置 |
| Paths | 暂停普通鼠自主决策计时器，用原 AMouseRatAIController 的 MoveToLocation 依次导航至 10 个目标。实际穿桌、绕到沙发背后、沿另一侧返回，进入电视柜后方 (320.13, −49.81, 39.11) 再走出。另有自然决策运行时的位置和状态采样 |
| Toss、Drop | 两人轮流对五件原物体按 E，各完成左键投掷和短 Q 释放一次。检查持有槽、两端附着、脱离和恢复物理。两场各 5/5，通过，鼠卡与鼠片均为 0 |
| Kits | Host 从原摆放点拿夹子，Client 拿笼子，分别在客厅约 (569, 368) 和 (592, 151) 部署，两端均进入已武装状态 |
| Pad1 | E 取补给板，瞄准地面部署到 (575.56, 355.76, 7)，等 Ready 后按 W 踩板。服务端发射速度约 (−22, 687, 712) cm/s，玩家起飞并在室内落地 |
| Carry | Host 枪弹包裹普通鼠，短 Q 放枪，W 触碰推动约 24.3 cm，调整拾取站位后 E 抱起原鼠。两端核对附着，持球 W 走 116.9 cm，再蓄 Q 约 1 秒投出。服务端和另一端 Y 速度分别为 −869.08、−869.00 cm/s |
| Blow | Client 使用鼓风机，水杯 XY 速度约 (−186, 411)，裸鼠 Y 速度 523。重新定位目标后由 Host 发射泡泡，Client 补风，装鼠泡泡速度约 (−34, 546, −244) cm/s，另一端采到 Y 速度 388 cm/s。采样非同帧 |
| Pictures、ScaleB、PlayerView | 实际运行中用视口截图请求取景，包含受控观察镜头和第一人称，未向正式关卡添加拍摄相机 |

## 评审边界与后续规范

- 本次完成了程序输入 PIE。未做两名真人手动试玩、跨机器弱网、打包版本或长时间卡位压力测试。通过记录仅覆盖表中路线和操作。未单独听测碰撞音。
- 电视旁两个深色方盒是原有捕鼠夹和笼子的占位外观，泡泡枪和角色也沿用项目现状。窗户是装饰面。落地灯和盆栽等无碰撞装饰可能与角色外观相交。门外其他区域沿用原光照和灰盒，画面亮度可能高于客厅。
- 如后续批准推广，建议保留暖木、橙红软包、青绿色辅色和浅色滚边，优先按真实角色胶囊和交互射线确定净空，再决定视觉厚度。新网格按本关摆放计 LOD0 合计 355,268 个三角形，单网格最多 13 个材质槽。整屋扩展前宜评估重复墙板、装饰细节和材质批次的开销，本轮未做性能基准。
- 这次只交付客厅样板。其余七区维持原状，待确认色彩、家具比例和材质后再决定下一步。
