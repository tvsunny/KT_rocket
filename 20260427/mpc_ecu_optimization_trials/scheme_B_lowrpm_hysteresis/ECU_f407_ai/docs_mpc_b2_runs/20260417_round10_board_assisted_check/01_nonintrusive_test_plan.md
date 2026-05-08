# nonintrusive test plan

## 原则

- 不修改主工程源码
- 先用现有串口状态量、调试器 watch、现成 LED / 定时节拍做观测
- 只有证据不够时，才建议最小测试补丁

## 最小观测方案

### 1. 上电准备态确认

目标：

- 确认烧录后不会直接进入 mode3 闭环控速

观察方式：

- 调试器 watch `Run_Mode`
- 或观察板子上电后是否停在 `Stop()` 对应输出状态

通过判据：

- 上电后 `Run_Mode == 255`

### 2. mode3 链路确认

目标：

- 确认进入 mode3 后目标转速、测量转速、油泵输出三条链路都在正常更新

观察方式：

- 串口看 `Expected_RPM / RPM / Pump_PWM / Kp_AI / Ki_AI`
- 调试器 watch：
  - `Control_PAR.Expected_RPM`
  - `Status_PAR.RPM`
  - `Control_PAR.Pump_PWM`
  - `g_mode3_ref_rpm_dbg`
  - `g_mode3_meas_rpm_dbg`
  - `g_mode3_pump_pwm_dbg`

通过判据：

- `Expected_RPM` 随 `Counter_S` 按分段曲线变化
- `RPM` 有真实反馈变化
- `Pump_PWM` 随策略变化而更新，不是一直固定不动

### 3. 三种策略辨识

目标：

- 确认当前 mode3 实际走的是哪一条控制路径

观察方式：

- watch `g_mode3_ctrl_strategy_dbg`
- watch `rl_kp_now / rl_ki_now`
- watch `g_mpc_last_pwm_dbg / g_mpc_last_ref_dbg / g_mpc_last_rpm_dbg`

判据：

- `FIXED_PI`：`rl_kp_now / rl_ki_now` 固定在基础值，`g_mpc_last_*` 为 0
- `AI_PI`：`rl_kp_now / rl_ki_now` 随 AI 输出变化，`g_mpc_last_*` 为 0
- `MPC`：`g_mpc_last_*` 跟随更新，`g_mpc_init_pulse_dbg` 在进入 mode3 时出现一次脉冲

## 哪些项目只能靠板上观测

- 真实转速输入链是否稳定
- `Pump_PWM` 是否真的被下发到执行器
- 当前板上控制负载下是否出现卡顿、丢节拍或复位

## 哪些项目可先靠静态代码判断

- mode3 三种固定策略是否互斥
- MPC 是否是手写 C 接入
- 默认上电行为是否安全
- MPC 每拍大致的运算规模是否明显超出 20 ms
