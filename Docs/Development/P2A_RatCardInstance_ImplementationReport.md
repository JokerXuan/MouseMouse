# P2-A 鼠卡个体化数据结构实施报告

实施与验证日期为 2026-11-30。阶段摘要见 [项目记忆](ProjectMemory.md)。

## 新增文件

- 定义来源枚举 `ERatCardSourceType` 和个体值类型 `FRatCardInstance`。[RatCardInstance.h](../../Source/MouseMouse/Items/RatCard/RatCardInstance.h)
- 注册 `MouseMouse.P2A.RatCardInstance` 下的三项自动化测试。[RatCardInstanceTests.cpp](../../Source/MouseMouse/Tests/RatCardInstanceTests.cpp)
- 记录当前开发基线与各阶段报告入口。[ProjectMemory.md](ProjectMemory.md)

## 字段与默认值

- `InstanceId`（`FGuid`）标识一张独立鼠卡。默认 GUID 为空，个体创建时由调用方写入。
- `RatId`（`FName`）沿用 `URatDefinition::RatId` 的类型与种类键含义，默认 `NAME_None`。同种的多张卡可以共用这个键。
- `VariationSeed`（`int32`）预留用于确定性个体差异，默认为 0。
- `SourceType`（`ERatCardSourceType`）区分野生捕获 `WildCapture` 和育种 `Breeding`，默认为 `WildCapture`。
- `ParentAId`、`ParentBId`（`FGuid`）分别记录双亲的鼠卡个体 ID，默认为空。
- `Generation`（`int32`）记录个体代数。野生个体从第 0 代起算。

结构和枚举均可用于 Blueprint。七个字段均有 `BlueprintReadOnly` 和 `SaveGame` 标记，字段类型均为可按值存放的数据。现有鼠卡 Actor 和图鉴仍走 P1 的捕获登记路径。种类键的声明见 [RatDefinition.h](../../Source/MouseMouse/Rat/RatDefinition.h)。

## 关键代码

```cpp
bool HasValidIdentity() const
{
    return InstanceId.IsValid() && !RatId.IsNone();
}
```

该检查要求非零个体 GUID 和非空种类键。种类键解析、跨卡 GUID 唯一性以及亲本关系校验由未来的写入流程负责。数据结构只存种类键和 GUID，因此可以独立于场景 Actor 和鼠种 Data Asset 保存。当前交付为数据模型和测试，现有捕获、拾取、图鉴、GameState 和 GameMode 的入口沿用原实现。

## 验证

- UE5.6.1（CL 44394996）`MouseMouseEditor Win64 Development` 构建成功，退出码 0。UHT 产物中七个字段均带有 `CPF_BlueprintReadOnly` 和 `CPF_SaveGame`。
- **P2-A 三项均通过。** `ValidIdentity` 检查有效身份、野生来源默认值、空亲本和第 0 代。`InvalidIdentity` 覆盖默认值和两个身份字段各自缺失的情形。`BreedingParentData` 检查结构复制后仍保有子代 ID、独立的双亲 ID、来源、代数和种子。
- **原有 `MouseMouse.P1` 三项均通过。** `CaptureValidationAndRoundGates` 的非法鼠种配置负例产生一条预期的捕获拒绝警告。

使用 `UnrealEditor-Cmd.exe` 执行 `Automation RunTests MouseMouse.P2A.RatCardInstance+MouseMouse.P1`，退出码 0。结构化报告位于 `Saved/Automation/P2A_RatCardInstance/index.json`，运行日志位于 `Saved/Logs/P2A_RatCardInstance_Automation.log`。

## 后续接入建议

1. 由服务端在首次创建一张鼠卡个体记录时分配 GUID，并从已校验的 `URatDefinition::RatId` 复制种类键。同一张卡的拾取和交接复用该 GUID。
2. 接入库存与持久化时，按 `InstanceId` 标识卡片，按 `RatId` 查找鼠种静态数据。届时再确认鼠种键唯一性、存档容器和迁移规则。
3. 育种阶段由服务端校验两张亲本卡，生成新的子代 GUID，并写入亲本 GUID、代数和种子。代数推导和种子使用规则随育种逻辑实现。
