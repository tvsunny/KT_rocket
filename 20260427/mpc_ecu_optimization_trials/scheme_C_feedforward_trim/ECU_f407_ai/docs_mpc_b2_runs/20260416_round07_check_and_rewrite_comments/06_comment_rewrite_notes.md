# comment rewrite notes

## 本轮主要重写了哪些注释

本轮重点把三类注释重写成了正常中文：

1. `run.c` 里 mode3 主线和启动流程相关注释
2. `mpc_ctrl.h` 里 MPC 配置、状态和接口说明
3. `mpc_ctrl.c` 里 MPC 预测、限幅、小搜索和决策流程说明

## 现在最值得先读的几段代码

建议按这个顺序读：

1. `run.c` 里的 `PCSet_mode3_Control()`
2. `mpc_ctrl.h` 里的 `MPC_Config` / `MPC_State`
3. `mpc_ctrl.c` 里的 `MPC_Step()`
4. `run.c` 里的 `Start_On()` 到 `Run_Mode=3` 切入位置

## 哪些旧注释原来最误导

最误导的是下面几类：

- 把 mode3 说成运行中还能切 backend
- 把 AI 路径说成更复杂的历史输入维度
- 把这版 MPC 说成通用大求解器
- 把一些旧残留变量说得像仍然参与当前控制

## 现在代码主线应该怎么理解

可以把当前主线理解成这样：

- 启动阶段先经过 `Pre_Heat()`、`Ignition()`、`Start_On()`
- 转速到阈值后切入 `Run_Mode=3`
- 在 mode3 中，先按时间段给目标转速
- 然后按固定策略三选一：
  - 固定 PI
  - AI 调 PI
  - MPC
- 三条路径最后都落到 `Control_PAR.Pump_PWM`
- 最后统一做一次输出限幅并下发到油泵

## 哪些地方仍值得带着风险意识去看

- `run.c` 中 `rl_kp_min / rl_kp_max / rl_ki_min / rl_ki_max`
- `run.c` 中 `rl_e_int`
- `run.c` 中几段保留下来的旧注释代码块

这些位置现在不会直接改坏控制，但会继续影响阅读判断。
