# compile check

## 编译命令

```powershell
C:\Keil_v5\UV4\UV4.exe -b .\ECU_f407.uvprojx -j0
```

## 执行时间

- `2026-04-16 22:14:26 +08:00`

## 结果

- 编译通过
- `0 error`
- `4 warning`

## warning 判断

当前 warning 均来自 `run.c` 里原有未引用变量：

- `rl_kp_min`
- `rl_kp_max`
- `rl_ki_min`
- `rl_ki_max`

本轮整理过程中曾短暂引入 `derror` / `rl_e_prev` 的未使用 warning，已在提交前消除；最终保留的 4 个 warning 属于旧问题延续，不是本轮新增 warning。

## 备注

- 本轮编译命令返回码为 `0`
- 本轮未因策略固定化整理引入新的编译错误
