# Compile Check Log

## 2026-04-15 编译检查准备

- 目标：仅验证当前已落最小补丁是否能在 Keil 工程中通过编译
- 工程：`MDK-ARM/ECU_f407.uvprojx`
- 计划命令：`C:\Keil_v5\UV4\UV4.exe -b ECU_f407.uvprojx -j0`
- 当前状态：已执行

## 2026-04-15 17:41 编译执行记录

- 执行时间：2026-04-15 17:41（Asia/Shanghai）
- 工作目录：`ECU_f407_ai/MDK-ARM`
- 实际命令：`C:\Keil_v5\UV4\UV4.exe -b .\ECU_f407.uvprojx -j0`
- 构建日志：`MDK-ARM/ECU_f407/ECU_f407.build_log.htm`

## 实际结果

- 结果：未编译通过
- 汇总：`2 Error(s), 5 Warning(s)`

## 错误清单

### Error 1

- 文件：`..\..\..\ECU各个版本（早期）\ECU_temp_1120（25）\ECU_temp_1122\MDK-ARM\PID.c`
- 错误：Keil 无法打开源文件
- 日志原意：`cannot open source input file ... PID.c: No such file or directory`

### Error 2

- 文件：`..\..\..\ECU各个版本（早期）\ECU_temp_1120（25）\ECU_temp_1122\MDK-ARM\max6675.c`
- 错误：Keil 无法打开源文件
- 日志原意：`cannot open source input file ... max6675.c: No such file or directory`

## 与本轮 MPC 补丁相关的观察

- `mpc_ctrl.c` 已进入编译阶段，没有单独报错
- `run.c` 已进入编译阶段，没有新增 error
- `run.c` 仅出现 5 个 warning，均为已有或局部变量未使用类问题：
  - `derror` set but never used
  - `rl_kp_min` declared but never referenced
  - `rl_kp_max` declared but never referenced
  - `rl_ki_min` declared but never referenced
  - `rl_ki_max` declared but never referenced

## 产物状态

- `mpc_ctrl.o` 已生成，时间戳为 2026-04-15 17:41:08
- `run.o` 已重新生成，时间戳为 2026-04-15 17:41:10
- `ECU_f407.axf` 本次未成功生成最新可执行产物，最终日志为 `Target not created`

## 结论

- 当前阻塞点不是本轮新增的 `mpc_ctrl.h/.c` 或 `run.c` backend 分支
- 当前阻塞点是工程本身仍引用了两个工程外历史路径源文件，而当前环境下这两个路径不可用
- 在不扩大本轮任务范围的前提下，本次先如实记录为“编译失败，阻塞点在外部历史源文件路径”

## 修复动作

- 本轮未执行修复
- 原因：当前任务明确收紧为“只做最小编译检查”，不继续扩功能、不额外改工程结构
