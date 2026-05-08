# Round 04 Compile Check

## 本轮目标

- 在仅增加 backend 本地切换位和最小观测点后，重新执行最小编译检查

## 计划命令

- `C:\Keil_v5\UV4\UV4.exe -b .\ECU_f407.uvprojx -j0`

## 当前状态

- 已执行

## 2026-04-15 21:14 编译执行记录

- 执行时间：2026-04-15 21:14（Asia/Shanghai）
- 工作目录：`ECU_f407_ai/MDK-ARM`
- 实际命令：`C:\Keil_v5\UV4\UV4.exe -b .\ECU_f407.uvprojx -j0`
- 构建日志：`MDK-ARM/ECU_f407/ECU_f407.build_log.htm`

## 实际结果

- 结果：编译通过
- 汇总：`0 Error(s), 5 Warning(s)`

## Warning 清单

1. `run.c(507)`：`derror` was set but never used
2. `run.c(61)`：`rl_kp_min` was declared but never referenced
3. `run.c(62)`：`rl_kp_max` was declared but never referenced
4. `run.c(63)`：`rl_ki_min` was declared but never referenced
5. `run.c(64)`：`rl_ki_max` was declared but never referenced

## 结论

- 本轮新增的本地 backend 切换位和观测点未引入新的编译错误
- 工程可成功生成：
  - `ECU_f407.axf`
  - `ECU_f407.hex`
- 但当前状态未达到本轮期望的 `0 Warning(s)`
- 按本轮约束，先如实记录，不扩大改动范围去清 warning
