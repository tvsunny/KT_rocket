# 补丁记录

## `rl_ai_enable` 原来在哪里、有什么作用
- 位置：`MDK-ARM/run.c`
- 原作用：在 `MODE3_CTRL_AI_PI` 路径内部再套一层开关。
- 旧逻辑含义：
  - `rl_ai_enable = 1` 时，AI_PI 先跑 AI，再给 PI 提供 `Kp/Ki`。
  - `rl_ai_enable = 0` 时，虽然外部策略仍是 `MODE3_CTRL_AI_PI`，但内部会退回固定 PI。
- 这个设计会让 mode3 的策略入口出现“双层选择”，与当前三种固定策略结构冲突。

## 现在怎么移除
- 删除 `static uint8_t rl_ai_enable = 1;`
- 删除 `if (rl_ai_enable)` / `else` 分支。
- 保留原有 AI_PI 的核心处理流程：
  - 采集 `RPM` 与 `error`
  - 输入 AI
  - 读取 `rl_action`
  - 限幅后映射到 `rl_kp_now / rl_ki_now`
  - 再调用 `PID_Incremental_Calc()`
- FIXED_PI 路径仍保持直接使用 `rl_kp_base / rl_ki_base`
- MPC 路径仍保持直接调用 `MPC_Step()`

## 三种策略现在怎样一一对应
- `MODE3_CTRL_FIXED_PI`
  - 始终走固定 `Kp/Ki` 的 PI 路径
- `MODE3_CTRL_AI_PI`
  - 始终走 AI 调参 PI 路径
- `MODE3_CTRL_MPC`
  - 始终走 MPC 路径

## 注释修正
- 修正了本轮涉及位置的中文注释，使其与当前代码真实语义一致。
- 新增说明：AI_PI 路径不再在内部退回固定 PI。

## 编码与中文检查
- 本轮未变更 `MDK-ARM/run.c` 的文件编码。
- 修改时按原 `CP936/GBK` 编码定向写回，避免整文件重写。
- 已检查本轮修改位置中文显示正常。
- 已检查本轮修改后未在 `run.c` 中引入 `锟斤拷`、`���` 或成片问号。

## 是否有超出本轮目标的改动
- 没有。
- 未改主循环整体结构。
- 未改控制节拍。
- 未改启动状态机整体流程。
- 未重写 mode3 架构。
- 未改 MPC 算法本体。
