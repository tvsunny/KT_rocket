# Round 04 Backend Switch And Observe Index

## 本轮目标

- 给 `Run_Mode=3` 增加一个本地、最小、可控的 backend 切换方式
- 增加最小运行观测点，便于后续板上验证 MPC 切入时是否有异常跳变

## 当前阶段

- 当前阶段：本轮完成
- 当前限制：
  - 不改串口
  - 不改上位机
  - 不扩展 backend 外部入口
  - 不改 `mpc_ctrl.c/.h` 核心算法
- 当前默认行为要求：默认 backend 必须仍为 `AI_PI`

## 计划中的最小改动

- 仅改 `MDK-ARM/run.c`
- 采用本地 `volatile` 选择位作为 backend 切换方式
- 增加一组 `volatile` 调试观测变量

## 结论占位

## 本轮结论

- 本轮仅修改了 `MDK-ARM/run.c`
- 已增加一个本地、最小、可控的 backend 切换位
- 已增加一组最小运行观测点，便于后续 watch / 调试器观察
- 默认行为保持不变：默认 backend 仍为 `AI_PI`
- 重新编译结果为：
  - `0 Error(s)`
  - `5 Warning(s)`
- 当前工程可编译通过，但未达到本轮期望的 `0 Warning(s)` 目标
