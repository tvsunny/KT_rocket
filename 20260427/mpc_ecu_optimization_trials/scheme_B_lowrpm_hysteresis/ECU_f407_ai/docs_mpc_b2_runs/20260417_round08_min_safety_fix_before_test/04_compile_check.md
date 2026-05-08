# compile check

## 编译命令

```powershell
C:\Keil_v5\UV4\UV4.exe -b .\ECU_f407.uvprojx -j0
```

## 执行时间

- `2026-04-17 13:44:33 +08:00`

## 结果

- 编译通过
- `0 error`
- `4 warning`

## warning 判断

当前 warning 仍然是旧 warning：

- `run.c` 中 `rl_kp_min`
- `run.c` 中 `rl_kp_max`
- `run.c` 中 `rl_ki_min`
- `run.c` 中 `rl_ki_max`

本轮没有新增 warning，也没有新增 error。
