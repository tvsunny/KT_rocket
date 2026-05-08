# patch log

## 原先动态 backend 逻辑

原先 `Run_Mode=3` 先保留 AI 调 PI 的状态组装和参数更新，然后再依据 `g_mode3_backend_local_select` 将 backend 选为：

- `MODE3_BACKEND_AI_PI`
- `MODE3_BACKEND_MPC`

代码通过比较 `mode3_backend` 与 `mode3_backend_prev` 来判断 backend 是否发生切换；若切到 MPC，则触发一次 `MPC_Init(...)`。这意味着实验期间仍保留了“运行中从 AI_PI 切到 MPC”的逻辑入口。

## 现在固定三策略逻辑

现在 `Run_Mode=3` 统一改为固定三策略：

- `MODE3_CTRL_FIXED_PI`：只跑固定 PI
- `MODE3_CTRL_AI_PI`：只跑 AI 调 PI
- `MODE3_CTRL_MPC`：只跑 MPC

运行时通过 `g_mode3_ctrl_strategy` 读取当前固定策略；策略值超界时回退到 `MODE3_CTRL_DEFAULT`。不再存在 `backend` 在 mode3 期间切换的路径。

## 每个文件改了什么

### `MDK-ARM/run.c`

- 新增固定策略定义：
  - `MODE3_CTRL_FIXED_PI`
  - `MODE3_CTRL_AI_PI`
  - `MODE3_CTRL_MPC`
- 新增本地固定策略变量 `g_mode3_ctrl_strategy`
- 新增调试量 `g_mode3_ctrl_strategy_dbg`
- 删除旧的 backend 选择/边沿依赖变量和逻辑
- 新增 `g_mode3_active_latched` 与 `Mode3_ResetEntryLatch()`
- 在 `PCSet_mode1_Control()` / `PCSet_mode2_Control()` 中清除 mode3 进入锁存
- 在 `PCSet_mode3_Control()` 中将三条策略改为互斥分支
- 将 `MPC_Init(...)` 改为仅在“首次进入 mode3 且策略为 MPC”时触发
- 将 `g_mpc_init_pulse_dbg` 语义改为“mode3 入口 MPC 初始化脉冲”

### 其余文件

本轮未修改：

- `Core/Inc/mpc_ctrl.h`
- `MDK-ARM/mpc_ctrl.c`
- `MDK-ARM/ECU_f407.uvprojx`

## 是否改变默认行为

改变了 `Run_Mode=3` 的默认策略选择：

- 旧逻辑默认偏向 `AI+PI backend`
- 新逻辑默认固定为 `MODE3_CTRL_FIXED_PI`

这样更符合“真实实验一次只保留一种策略”的要求。

## 是否移除了 backend edge 依赖

已移除。

当前 `Run_Mode=3` 不再使用：

- `mode3_backend`
- `mode3_backend_prev`
- `g_mode3_backend_local_select`
- `g_mode3_backend_edge_dbg`

MPC 初始化也不再依赖 backend 切换边沿，而只依赖“首次进入 `Run_Mode=3`”。
