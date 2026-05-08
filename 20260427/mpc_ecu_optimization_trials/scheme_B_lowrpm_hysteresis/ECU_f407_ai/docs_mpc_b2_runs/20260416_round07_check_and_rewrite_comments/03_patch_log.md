# patch log

## 本轮修了哪些乱码注释

已修复的重点文件：

- `MDK-ARM/run.c`
- `Core/Inc/mpc_ctrl.h`
- `MDK-ARM/mpc_ctrl.c`

## 重写了哪些位置的中文注释

### `run.c`

主要重写了这些位置附近的中文注释：

- 文件头部说明
- 运行状态 / 转速计算 / 卡尔曼滤波 / AI-MPC 状态区
- `calculate_rpm()`
- `STPC()`
- `Eng_Status_1ms()`
- `PCSet_mode1_Control()`
- `PCSet_mode2_Control()`
- `Pre_Heat() / Ignition() / Start_On()`
- `PCSet_mode3_Control()`
- `Cool() / operate_expect() / operate_PumpPwm() / calm() / Stop()`

### `mpc_ctrl.h`

主要重写了：

- 文件头说明
- `MPC_Config`
- `MPC_State`
- `MPC_Init()`
- `MPC_Step()`

### `mpc_ctrl.c`

主要重写了：

- 文件头说明
- `MPC_PredictNext()`
- `MPC_ClipOutput()`
- `MPC_ClipDu()`
- `MPC_Init()`
- `MPC_Step()` 中的流程说明

## 是否有极小代码修正

没有。

本轮没有改控制逻辑、没有改主循环、没有改节拍、没有改串口协议，只做检查和注释修复。

## 是否发现误导性旧注释

发现了，主要有三类：

1. 旧注释仍把 mode3 描述成可运行中切 backend
2. 旧 AI 注释口径与当前实际 2 维输入不一致
3. 旧 MPC 注释里混有历史实现语义，容易让人误以为当前是大而全求解器

这些都已按当前真实代码行为重写。

## 中文显示检查

已检查。

检查方式：

- 修改前先确认文件是本地无 BOM 编码
- 修改时临时转为 UTF-8 以便安全打补丁
- 修改后再转回本地默认编码
- 用 936 解码方式读取自查
- 检查是否出现 `锟斤拷` / `���` / `???`

结果：

- 三个目标文件中文显示正常
- 本轮结束时源码文件已恢复为本地默认编码

## 是否发生编码变更

发生过一次临时编码变更：

- 中间编辑阶段：临时转为 UTF-8
- 最终保存阶段：转回本地默认编码

最终源码文件未保留为 UTF-8。
