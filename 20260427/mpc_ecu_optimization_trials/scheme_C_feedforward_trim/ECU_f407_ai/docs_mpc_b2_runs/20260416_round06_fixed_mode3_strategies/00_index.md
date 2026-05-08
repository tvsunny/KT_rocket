# 20260416 round06 fixed mode3 strategies

## 本轮目标

将 `Run_Mode=3` 从“AI+PI / MPC backend 可切换”整理为三种固定互斥策略：

- `MODE3_CTRL_FIXED_PI`
- `MODE3_CTRL_AI_PI`
- `MODE3_CTRL_MPC`

并将 MPC 初始化触发条件改为“进入 `Run_Mode=3` 且固定策略为 MPC 时只初始化一次”。

## 当前阶段

已完成代码修改、留痕整理和一次真实 Keil 编译检查。

## 改了哪些文件

- `ECU_f407_ai\MDK-ARM\run.c`
- `ECU_f407_ai\docs_mpc_b2_runs\20260416_round06_fixed_mode3_strategies\00_index.md`
- `ECU_f407_ai\docs_mpc_b2_runs\20260416_round06_fixed_mode3_strategies\03_patch_log.md`
- `ECU_f407_ai\docs_mpc_b2_runs\20260416_round06_fixed_mode3_strategies\04_compile_check.md`
- `ECU_f407_ai\docs_mpc_b2_runs\20260416_round06_fixed_mode3_strategies\05_mode3_strategy_notes.md`

## 当前结论

- `Run_Mode=3` 已不再依赖 backend 边沿切换。
- 三种控制策略在代码路径上已经互斥。
- 默认策略当前固定为 `MODE3_CTRL_FIXED_PI`。
- MPC 只会在首次进入 `Run_Mode=3` 且策略为 `MODE3_CTRL_MPC` 时触发一次 `MPC_Init(...)`。
- 本轮未改主循环、20 ms 节拍、100 ms 遥测、串口协议和启动状态机骨架。

## 下一步建议

- 若后续要做 A/B/C 三组实验，只需改 `run.c` 中的 `g_mode3_ctrl_strategy` 或 `MODE3_CTRL_DEFAULT`。
- 实机联调时优先观察 `g_mode3_ctrl_strategy_dbg`、`g_mpc_init_pulse_dbg`、`g_mode3_pump_pwm_dbg`。
