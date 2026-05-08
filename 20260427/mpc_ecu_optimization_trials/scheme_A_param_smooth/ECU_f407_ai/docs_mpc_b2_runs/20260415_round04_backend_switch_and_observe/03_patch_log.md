# Round 04 Patch Log

## 本轮目标

- 只在 `run.c` 中加入 backend 本地切换位和最小运行观测点

## 修改前策略

- backend 默认值保持 `0 = AI_PI`
- backend 切换不接串口、不接上位机
- 观测量只作为代码内调试变量，不接入遥测帧

## 计划修改内容

- 增加一个本地 `volatile` backend 选择位
- 增加一组 `volatile` 调试观测变量
- 在 `PCSet_mode3_Control()` 的现有 backend 分支前后打观测镜像
- 保持原 `Expected_RPM` 分段逻辑与 `Pump_PWM` 输出链路不变

## 结果占位

## 实际修改内容

### backend 本地切换方式

- 采用方案 A：`run.c` 顶部本地 `volatile` 选择位
- 新增：
  - `g_mode3_backend_local_select`
- 默认值：
  - `MODE3_BACKEND_DEFAULT = 0`
  - 即默认仍为 `AI_PI`

### 新增观测量

- `g_mode3_backend_dbg`
- `g_mode3_backend_edge_dbg`
- `g_mpc_init_pulse_dbg`
- `g_mode3_pump_pwm_dbg`
- `g_mode3_ref_rpm_dbg`
- `g_mode3_meas_rpm_dbg`
- `g_mpc_last_pwm_dbg`
- `g_mpc_last_ref_dbg`
- `g_mpc_last_rpm_dbg`

### backend 分支内的最小插入逻辑

- 每个 `mode3` 控制周期先根据 `g_mode3_backend_local_select` 计算当前 backend
- 若 backend 发生边沿变化：
  - 拉高 `g_mode3_backend_edge_dbg`
  - 若切入 MPC，则触发一次 `MPC_Init(current_rpm, current_pwm)`
  - 同时拉高 `g_mpc_init_pulse_dbg`
- 若 backend=MPC：
  - 记录 `g_mpc_last_pwm_dbg / g_mpc_last_ref_dbg / g_mpc_last_rpm_dbg`
- 每周期更新：
  - `g_mode3_ref_rpm_dbg`
  - `g_mode3_meas_rpm_dbg`
  - `g_mode3_pump_pwm_dbg`

## 默认行为是否改变

- 否
- 默认 backend 仍为 `0 = AI_PI`
- 不手动改本地选择位时，原默认运行路径保持不变
