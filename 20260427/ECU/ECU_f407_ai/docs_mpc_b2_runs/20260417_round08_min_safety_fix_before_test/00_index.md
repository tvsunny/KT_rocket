# 20260417 round08 min safety fix before test

## 本轮目标

- 修正上电默认模式，避免烧录后直接进入 `Run_Mode=3`
- 给 `PID_Incremental_Calc()` 补积分下限和输出下限保护
- 做一次最小编译复核

## 当前阶段

已完成最小安全修正、中文显示自查和真实编译检查。

## 改了哪些文件

- `ECU_f407_ai\Core\Src\main.c`
- `ECU_f407_ai\MDK-ARM\PID.c`
- `ECU_f407_ai\docs_mpc_b2_runs\20260417_round08_min_safety_fix_before_test\00_index.md`
- `ECU_f407_ai\docs_mpc_b2_runs\20260417_round08_min_safety_fix_before_test\03_patch_log.md`
- `ECU_f407_ai\docs_mpc_b2_runs\20260417_round08_min_safety_fix_before_test\04_compile_check.md`
- `ECU_f407_ai\docs_mpc_b2_runs\20260417_round08_min_safety_fix_before_test\07_pretest_safety_notes.md`

## 当前结论

- 上电默认模式已从 `Run_Mode = 3` 改为 `Run_Mode = 255`
- `PID_Incremental_Calc()` 已补：
  - `Error_int` 下限
  - `output` 下限 0
- 本轮没有超出目标去动 mode3 策略、MPC、主循环或启动状态机
- 编译通过，未引入新的 error / warning

## 下一步建议

- 上机顺序继续按：
  1. 固定 PI
  2. PPO 调参 PI
  3. MPC
- 本轮之后先验证上电待机是否符合预期，再进自动启动流程
