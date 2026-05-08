# 编译检查

## 编译命令
```powershell
C:\Keil_v5\UV4\UV4.exe -b C:\Users\95626\Desktop\小发试验\小发智能控制器0331\0414\ECU_f407_ai\MDK-ARM\ECU_f407.uvprojx -j0
```

## 时间
- 2026-04-17 17:37:50 +08:00

## 是否通过
- 通过

## error / warning 数量
- errors: 0
- warnings: 4

## warning 摘要
- `run.c(62)` `rl_kp_min` 未引用
- `run.c(63)` `rl_kp_max` 未引用
- `run.c(64)` `rl_ki_min` 未引用
- `run.c(65)` `rl_ki_max` 未引用

## 是否新增 warning/error
- 未新增 error
- 未观察到因本轮移除 `rl_ai_enable` 而新增的 warning
- 当前 4 个 warning 来自 `run.c` 中既有的旧限幅残留变量
