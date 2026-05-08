# compile check

## 编译命令

```powershell
C:\Keil_v5\UV4\UV4.exe -b .\ECU_f407.uvprojx -j0
```

## 执行时间

- `2026-04-16 22:43:54 +08:00`

## 结果

- 编译通过
- `0 error`
- `4 warning`

## warning 判断

当前 warning 为：

- `rl_kp_min`
- `rl_kp_max`
- `rl_ki_min`
- `rl_ki_max`

这 4 个 warning 都来自 `run.c` 中旧变量未引用，属于旧 warning 延续，不是本轮注释修复新引入的问题。

## 备注

- 本轮没有因为注释修复把工程改坏
- 本轮没有额外为了清 warning 去扩大修改范围
