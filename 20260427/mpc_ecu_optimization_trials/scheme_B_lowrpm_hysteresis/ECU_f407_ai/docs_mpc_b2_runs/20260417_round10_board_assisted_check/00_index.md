# 20260417 round10 board assisted check

## 本轮目标

- 只读确认当前控制链路口径
- 在不改主工程源码的前提下，整理板子配合测试的最小旁路验证方案
- 回答三件事：
  - 当前链路是否正常
  - MPC 是否真正介入控制
  - 当前控制周期下是否存在明显算崩风险

## 当前阶段

已完成：

- `run.c`
- `PID.c`
- `mpc_ctrl.h`
- `mpc_ctrl.c`
- `main.c`
- `timer.c`

的只读检查。

## 当前结论

- 当前 `Run_Mode=3` 已是三种固定策略互斥运行
- 当前 mode3 主线是“分段目标转速 + 固定 PI / AI_PI / MPC 三选一 + 统一输出 Pump_PWM”
- 当前 MPC 仍是手写 C 的 LPV-ARX 小搜索实现，不是 ONNX / Cube.AI 推理路径
- 上电默认值已改为 `Run_Mode = 255`，当前默认行为是安全待机
- 当前工程中未找到 `DEPLOYMENT_CONTEXT.md`，因此本轮结论完全以现有源码为准

## 改了哪些文件

本轮不改主工程源码，只新增文档：

- `ECU_f407_ai\docs_mpc_b2_runs\20260417_round10_board_assisted_check\00_index.md`
- `ECU_f407_ai\docs_mpc_b2_runs\20260417_round10_board_assisted_check\01_nonintrusive_test_plan.md`
- `ECU_f407_ai\docs_mpc_b2_runs\20260417_round10_board_assisted_check\02_link_check_points.md`
- `ECU_f407_ai\docs_mpc_b2_runs\20260417_round10_board_assisted_check\03_timing_risk_estimate.md`

## 下一步建议

- 先按不改源码方案做一次板上观测
- 只有当现有串口 / watch / GPIO 证据不足时，再讨论最小测试补丁
