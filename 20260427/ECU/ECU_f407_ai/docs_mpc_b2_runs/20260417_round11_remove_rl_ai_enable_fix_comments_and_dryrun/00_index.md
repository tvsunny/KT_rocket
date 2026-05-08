# 20260417 round11 索引

## 本轮目标
- 先做备份，再做最小收口修改。
- 移除 `rl_ai_enable` 这套旧开关，让 `g_mode3_ctrl_strategy` 成为 mode3 唯一策略入口。
- 修正本轮涉及位置的中文注释，保证注释忠实于当前代码行为。
- 完成最小编译检查，并准备无发动机条件下的半上板子 dry-run。

## 当前阶段
- 已完成 `MDK-ARM/run.c` 备份。
- 已完成 `run.c` 最小修改与注释修正。
- 已完成 Keil 最小编译检查。
- 已完成板级条件探测，但未完成真实下载与上电观察。

## 当前结论
- mode3 的三种固定策略在源码中已明确成立：`FIXED_PI / AI_PI / MPC`。
- `rl_ai_enable` 已从 `run.c` 中移除，不再保留 AI_PI 内部退回固定 PI 的后门。
- 本轮修改未引入新的编译错误；当前仍保留原有 4 个未使用变量 warning。
- 本机检测到 `STM32 STLink` 在线，但本轮未实际执行下载和上电观察，因此不能宣称板上验证通过。

## 改了哪些文件
- `MDK-ARM/run.c`
- `docs_mpc_b2_runs/20260417_round11_remove_rl_ai_enable_fix_comments_and_dryrun/00_index.md`
- `docs_mpc_b2_runs/20260417_round11_remove_rl_ai_enable_fix_comments_and_dryrun/02_backup_notes.md`
- `docs_mpc_b2_runs/20260417_round11_remove_rl_ai_enable_fix_comments_and_dryrun/03_patch_log.md`
- `docs_mpc_b2_runs/20260417_round11_remove_rl_ai_enable_fix_comments_and_dryrun/04_compile_check.md`
- `docs_mpc_b2_runs/20260417_round11_remove_rl_ai_enable_fix_comments_and_dryrun/05_comment_fix_notes.md`
- `docs_mpc_b2_runs/20260417_round11_remove_rl_ai_enable_fix_comments_and_dryrun/08_board_dry_run_notes.md`

## 下一步建议
- 先做无发动机下载与上电观察，确认默认 `Run_Mode = 255`、程序无异常复位或卡死。
- 在调试器 watch 中重点看 `g_mode3_ctrl_strategy`、`g_mode3_ctrl_strategy_dbg`、`Control_PAR.Expected_RPM`、`Control_PAR.Pump_PWM`。
- 分别切到 `FIXED_PI / AI_PI / MPC`，确认三条路径入口清晰、调试量变化符合预期，再进入后续板上验证。
