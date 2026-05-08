# link check points

## 当前三种模式如何切换

### Run_Mode

- 上电默认：`Run_Mode = 255`
- 主循环分发：
  - `1` 手动
  - `2` 启动流程
  - `3` mode3 闭环控速
  - `4` 降速
  - `5` 按目标转速运行
  - `6` 冷却
  - `255` 停止

### mode3 内部三种控制策略

- `MODE3_CTRL_FIXED_PI`
- `MODE3_CTRL_AI_PI`
- `MODE3_CTRL_MPC`

由 `g_mode3_ctrl_strategy` 决定，`g_mode3_ctrl_strategy_dbg` 可用于观察当前策略。

## 当前 mode3 控制链路

进入条件：

- `Start_On()` 中达到阈值后切到 `Run_Mode = 3`

每拍流程：

1. 按 `Counter_S` 生成分段 `Expected_RPM`
2. 读取当前固定策略
3. 若首次进入 mode3 且策略为 MPC，则做一次 `MPC_Init()`
4. 三选一：
   - 固定 PI：基础 `Kp / Ki` + `PID_Incremental_Calc()`
   - AI_PI：AI 推理得到 `Kp / Ki`，再走 `PID_Incremental_Calc()`
   - MPC：直接 `MPC_Step()`
5. 统一把结果写回 `Control_PAR.Pump_PWM`
6. 最后统一做输出上限保护并下发到定时器

## 要判断链路是否正常，优先看这些点

- `Run_Mode`
- `ControlFlag`
- `Control_PAR.Expected_RPM`
- `Status_PAR.RPM`
- `Control_PAR.Pump_PWM`
- `g_mode3_ref_rpm_dbg`
- `g_mode3_meas_rpm_dbg`
- `g_mode3_pump_pwm_dbg`

## 要判断 MPC 是否真正介入，优先看这些点

- `g_mode3_ctrl_strategy_dbg == MODE3_CTRL_MPC`
- `g_mpc_init_pulse_dbg` 在进入 mode3 时出现一次脉冲
- `g_mpc_last_pwm_dbg / g_mpc_last_ref_dbg / g_mpc_last_rpm_dbg` 持续更新
- `rl_kp_now / rl_ki_now` 不再作为实际输出路径决定因素

## 静态上最能说明 MPC 仍是手写 C 接入的证据

- `run.c` 直接 include `mpc_ctrl.h`
- `run.c` 直接调用 `MPC_Init()` / `MPC_Step()`
- `mpc_ctrl.c` 内部直接做 LPV-ARX 预测、候选 `du` 枚举和代价比较
- 没有通过 Cube.AI 调用 MPC 推理接口
