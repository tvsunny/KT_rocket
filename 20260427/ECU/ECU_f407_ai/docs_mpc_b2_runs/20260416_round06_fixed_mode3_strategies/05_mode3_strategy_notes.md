# mode3 strategy notes

## 三种固定策略分别是什么

### `MODE3_CTRL_FIXED_PI`

- 不组 AI 输入
- 不跑 AI 推理
- 不更新 `rl_action`
- 不更新 AI 输出映射得到的 `Kp / Ki`
- 不调用 `MPC_Init()`
- 不调用 `MPC_Step()`
- 直接使用当前固定 `pid.Kp / pid.Ki` 调 `PID_Incremental_Calc()`

### `MODE3_CTRL_AI_PI`

- 组 AI 输入
- 跑 AI 推理
- 将 AI 输出映射到 `rl_kp_now / rl_ki_now`
- 更新 `pid.Kp / pid.Ki`
- 调 `PID_Incremental_Calc()`
- 不调用 `MPC_Step()`

### `MODE3_CTRL_MPC`

- 不组 AI 输入
- 不跑 AI 推理
- 不更新 PI 路径的 `pid.Kp / pid.Ki`
- 不调用 `PID_Incremental_Calc()`
- 直接调用 `MPC_Step(...)`
- 返回值直接写回 `Control_PAR.Pump_PWM`

## 当前默认选的是哪一种

当前默认值为：

- `MODE3_CTRL_FIXED_PI`

对应位置在 `MDK-ARM/run.c` 中：

- `#define MODE3_CTRL_DEFAULT MODE3_CTRL_FIXED_PI`
- `volatile uint8_t g_mode3_ctrl_strategy = MODE3_CTRL_DEFAULT;`

## 后续如果要切到另一个策略，要改哪里

优先改 `MDK-ARM/run.c` 的下面任一处：

1. 改默认宏 `MODE3_CTRL_DEFAULT`
2. 或直接把 `g_mode3_ctrl_strategy` 的初值改为：
   - `MODE3_CTRL_FIXED_PI`
   - `MODE3_CTRL_AI_PI`
   - `MODE3_CTRL_MPC`

本轮不建议恢复为运行中动态切换。

## MPC 初始化触发条件改成了什么

已改为：

- 只有在“首次进入 `Run_Mode=3`”时才检查初始化
- 且只有当前固定策略为 `MODE3_CTRL_MPC` 时才调用 `MPC_Init(...)`
- mode3 期间不会重复初始化
- 离开 mode3 后，通过 `Mode3_ResetEntryLatch()` 清除入口锁存，供下一次重新进入时使用

## 哪些调试变量仍保留

保留：

- `g_mode3_ctrl_strategy_dbg`
- `g_mpc_init_pulse_dbg`
- `g_mode3_pump_pwm_dbg`
- `g_mode3_ref_rpm_dbg`
- `g_mode3_meas_rpm_dbg`
- `g_mpc_last_pwm_dbg`
- `g_mpc_last_ref_dbg`
- `g_mpc_last_rpm_dbg`

其中：

- `g_mpc_init_pulse_dbg` 已不再表示 backend 切换脉冲
- 其当前语义是“进入 mode3 且固定策略为 MPC 时的一次初始化脉冲”
