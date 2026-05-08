# 半上板子 dry-run 记录

## 本轮是否真的执行了“半上板子 dry-run”
- 部分执行。
- 已完成编译。
- 已确认本机存在在线调试器：`STM32 STLink`。
- 未完成真实下载、上电观察和运行时变量观察。

## 如果执行了，做到哪一步
- 做到板级条件探测：
  - 检测到 `STM32 STLink`
  - 工程编译产物已生成

## 如果没执行，卡在什么条件
- 本轮未找到已确认可直接用于命令行下载的 `STM32_Programmer_CLI` 或 `ST-LINK_CLI`。
- 因此未实际下发固件到板子。
- 也就无法如实确认：
  - 板子上电后是否停在 `Run_Mode = 255`
  - 是否有异常复位
  - 是否有卡死

## 当前最值得看的 watch 变量
- `Run_Mode`
- `g_mode3_ctrl_strategy`
- `g_mode3_ctrl_strategy_dbg`
- `Control_PAR.Expected_RPM`
- `Control_PAR.Pump_PWM`
- `g_mpc_init_pulse_dbg`
- `g_mpc_last_pwm_dbg`
- `g_mpc_last_ref_dbg`
- `g_mpc_last_rpm_dbg`

## 建议的无发动机观察顺序
1. 下载程序，但不接发动机实验条件。
2. 上电后先确认 `Run_Mode == 255`。
3. 切换到 `MODE3_CTRL_FIXED_PI`，观察 `g_mode3_ctrl_strategy_dbg` 与 `Control_PAR.Pump_PWM`。
4. 切换到 `MODE3_CTRL_AI_PI`，观察 `rl_kp_now / rl_ki_now` 是否进入 AI_PI 调参结果。
5. 切换到 `MODE3_CTRL_MPC`，观察 `g_mpc_init_pulse_dbg`、`g_mpc_last_pwm_dbg`、`g_mpc_last_ref_dbg`、`g_mpc_last_rpm_dbg`。

## 当前结论
- 本轮不能宣称“已上板验证通过”。
- 可以如实宣称：
  - 已完成备份
  - 已完成代码修改
  - 已完成编译
  - 已确认有 STLink 在线
  - 仍需用户在接板条件下执行真实下载与 watch 观察
