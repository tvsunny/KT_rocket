# 20260416 round07 check and rewrite comments

## 本轮目标

- 检查当前 MPC / mode3 相关代码是否存在明显问题
- 修复关键文件中的中文乱码注释
- 保持现有控制逻辑不变

## 当前阶段

已完成：

- `run.c`
- `mpc_ctrl.h`
- `mpc_ctrl.c`

的只读检查、关键乱码注释重写、中文显示自查和一次真实编译检查。

## 检查结论

- 当前 `Run_Mode=3` 已经是三种固定策略互斥运行，没有继续看到运行中动态 backend 切换逻辑。
- 主要问题不在控制行为，而在注释严重乱码，以及少量旧变量/旧表达仍会误导阅读。
- 当前最明显的残留是 `rl_kp_min / rl_kp_max / rl_ki_min / rl_ki_max` 这组旧变量仍在，但没有参与现有逻辑。
- `rl_e_int` 也只剩残留状态和限幅，没有继续参与当前 AI_PI / MPC 主线。

## 改了哪些文件

- `ECU_f407_ai\MDK-ARM\run.c`
- `ECU_f407_ai\Core\Inc\mpc_ctrl.h`
- `ECU_f407_ai\MDK-ARM\mpc_ctrl.c`
- `ECU_f407_ai\docs_mpc_b2_runs\20260416_round07_check_and_rewrite_comments\00_index.md`
- `ECU_f407_ai\docs_mpc_b2_runs\20260416_round07_check_and_rewrite_comments\03_patch_log.md`
- `ECU_f407_ai\docs_mpc_b2_runs\20260416_round07_check_and_rewrite_comments\04_compile_check.md`
- `ECU_f407_ai\docs_mpc_b2_runs\20260416_round07_check_and_rewrite_comments\06_comment_rewrite_notes.md`

## 下一步建议

- 先读 `run.c` 里 `PCSet_mode3_Control()` 的主线，再读 `mpc_ctrl.h` / `mpc_ctrl.c`。
- 下一轮如果继续做代码体检，优先处理 `run.c` 里旧残留变量和未启用分支的语义清理，但不要和本轮注释修复混在一起。
