# Round 05 Add Comments For Humans Index

## 本轮目标

- 只给当前已经接入 MPC 的相关代码补充面向初学者的中文注释
- 不改控制逻辑、不改算法参数、不改协议

## 当前阶段

- 当前阶段：准备给 `run.c`、`mpc_ctrl.h`、`mpc_ctrl.c` 补注释
- 当前限制：
  - 不改业务逻辑
  - 不改 MPC 参数
  - 不扩 backend 功能
  - 不改串口和上位机

## 本轮结论占位

## 本轮结论

- 已为 `run.c`、`mpc_ctrl.h`、`mpc_ctrl.c` 补充一批面向初学者的中文注释
- 注释重点放在：
  - mode3 为什么是 MPC 落点
  - backend 切换逻辑
  - `MPC_Config` / `MPC_State`
  - `MPC_Init()` / `MPC_Step()`
  - 小搜索版 MPC 的基本流程
- 本轮未改控制逻辑、未改参数、未改协议
- 重新编译结果：
  - `0 Error(s)`
  - `5 Warning(s)`
- 当前 warning 与上一轮一致，属于旧 warning

## 计划改动文件

- `MDK-ARM/run.c`
- `Core/Inc/mpc_ctrl.h`
- `MDK-ARM/mpc_ctrl.c`

## 下一步建议占位

## 下一步建议

1. 如果你要开始读代码，建议先从 `run.c -> mpc_ctrl.h -> mpc_ctrl.c` 这个顺序看
2. 如果后续还想继续做“给人看得更顺”的整理，优先考虑补一份 mode3 控制流程图，而不是继续改代码
