# 代码修改留痕

## 2026-04-15 准备修改

- 阶段：补齐文档留痕后复核当前最小补丁
- 目标：
  - 保留原 AI+PI 路径
  - 新增 MPC 路径
  - 不改主循环、不改启动状态机、不改串口链路
- 计划改动文件范围：
  - 新增 `Core/Inc/mpc_ctrl.h`
  - 新增 `MDK-ARM/mpc_ctrl.c`
  - 小改 `MDK-ARM/run.c`
  - 小改 `MDK-ARM/ECU_f407.uvprojx`

## 2026-04-15 实际工作区补丁状态记录

说明：以下条目为对当前工作区已存在补丁的追记，目的是补齐留痕。该条目不代表本轮刚刚新落业务补丁，而是把当前已存在状态写入文档。

### 修改文件

- `Core/Inc/mpc_ctrl.h`
- `MDK-ARM/mpc_ctrl.c`
- `MDK-ARM/run.c`
- `MDK-ARM/ECU_f407.uvprojx`

### 每个文件改了什么

#### `Core/Inc/mpc_ctrl.h`

- 定义 `MPC_Config`
- 定义 `MPC_State`
- 声明 `MPC_Init()`
- 声明 `MPC_Step()`
- 明确 `na/nb/nk`、预测域和控制域宏

#### `MDK-ARM/mpc_ctrl.c`

- 实现 LPV-ARX 一步预测函数
- 实现 `du` 和 `output` 限幅
- 实现 `MPC_Init()`，用当前 `RPM/PWM` 重灌历史缓存
- 实现 `MPC_Step()`，按 `du={-3,0,3}` 做保守小搜索

#### `MDK-ARM/run.c`

- 新增 `#include "mpc_ctrl.h"`
- 新增 `mode3_backend`、`mode3_backend_prev`
- 新增 `MPC_State` 实例和 `MPC_Config` 常量
- 在原 `PID_Incremental_Calc(...)` 那一小段附近插入 backend 分支
- 保留原 `Expected_RPM` 分段逻辑不动
- 保留原限幅与 PWM 输出链路不动

#### `MDK-ARM/ECU_f407.uvprojx`

- 将 `mpc_ctrl.c` 加入 Keil 工程文件列表

### 改动原因

- 以最小改动方式，把 MPC 作为 `Run_Mode=3` 下的另一种控制后端接入
- 不破坏现有 ECU 已验证默认行为
- 为后续人工审阅和最小编译检查建立结构基础

### 是否改变原默认行为

- 否
- 当前默认 backend 仍为 `AI_PI`

### 是否影响 AI+PI 旧路径

- 原则上不影响
- 旧路径仍保留在 `PCSet_mode3_Control()` 中
- 当前新增的是 mode3 内部的并列分支，不是替换 AI 文件和老链路

### patch / diff 摘要

- 新增 `mpc_ctrl.h/.c`
- 在 `run.c` 中局部插入 mode3 backend 分支
- 在 `uvprojx` 中挂接新源文件
