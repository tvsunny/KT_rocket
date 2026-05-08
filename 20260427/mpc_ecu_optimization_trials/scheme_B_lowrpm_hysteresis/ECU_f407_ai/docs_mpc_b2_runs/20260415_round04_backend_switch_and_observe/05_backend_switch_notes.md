# Round 04 Backend Switch Notes

## 设计目标

- 不改串口
- 不改上位机
- 默认行为不变
- 仅提供本地、最小、可控的 backend 切换方式

## 计划中的切换方式

- 在 `run.c` 内部放一个本地 `volatile` backend 选择位
- 默认值保持 `0`
- 后续人工验证时可在源码中直接改该值，或在调试器 watch 中修改

## 计划中的观测点

- 当前 backend
- backend 切换边沿脉冲
- MPC 初始化脉冲
- 当前控制周期最终 `Pump_PWM`
- 当前 `Expected_RPM`
- 当前 `Status_PAR.RPM`
- 当 backend=MPC 时的最近一次 `PWM / ref / rpm`

## 结果占位

## 当前 backend 默认值

- `0 = AI_PI`
- `1 = MPC`
- 默认值保持为 `0`

## 本地切换方式

- 使用 `run.c` 内的本地 `volatile` 变量：
  - `g_mode3_backend_local_select`
- 后续人工若要试 MPC：
  - 可直接把该变量改为 `1`
  - 或在调试器 watch 窗口中把该变量改为 `1`

## 当前观测点

- `g_mode3_backend_dbg`
- `g_mode3_backend_edge_dbg`
- `g_mpc_init_pulse_dbg`
- `g_mode3_pump_pwm_dbg`
- `g_mode3_ref_rpm_dbg`
- `g_mode3_meas_rpm_dbg`
- `g_mpc_last_pwm_dbg`
- `g_mpc_last_ref_dbg`
- `g_mpc_last_rpm_dbg`

## 当前行为说明

- 当 backend 从 `AI_PI` 切到 `MPC` 时，会重新触发一次 `MPC_Init(current_rpm, current_pwm)`
- 当 backend 保持不变时，不会每拍重复初始化
- 默认情况下不修改 `g_mode3_backend_local_select`，工程仍走原 AI+PI 路径
