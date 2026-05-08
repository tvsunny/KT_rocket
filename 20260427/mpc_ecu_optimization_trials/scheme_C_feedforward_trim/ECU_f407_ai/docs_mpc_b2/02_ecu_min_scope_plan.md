# ECU 最小改动范围确认

## 关键事实

- 当前 ECU 不是 MPC 版本，而是“启动状态机 + 闭环 PI + 板端 AI 调 Kp/Ki”
- 主循环和基础节拍已跑通并已验证
- 启动状态机和串口链路均不应在本次改动中触碰
- 最合理切入点只有 `Run_Mode=3 -> PCSet_mode3_Control()`

## Run_Mode=3 真实入口

真实调用链路如下：

`TIM1 1ms中断 -> timer.c 中每 20 ms 置 ControlFlag -> main.c 主循环 switch(Run_Mode) -> case 3 -> PCSet_mode3_Control()`

因此：

- 控制周期保持 20 ms
- `Run_Mode=3` 的真实闭环入口就是 `PCSet_mode3_Control()`

## 当前 Pump_PWM 最终生成位置

在当前 `run.c` 的 `PCSet_mode3_Control()` 中，原闭环核心为：

`Control_PAR.Pump_PWM = PID_Incremental_Calc(&pid, Control_PAR.Expected_RPM, Status_PAR.RPM);`

之后仍会经过：

- `Pump_PWM` 限幅
- `__HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_2, (float)Control_PAR.Pump_PWM)`

所以本次改动只能替换“生成 `Control_PAR.Pump_PWM` 的后端”，不能改后面的输出链路。

## backend 最小落点

backend 切换最小落点应放在：

- `run.c`
- `PCSet_mode3_Control()`
- 原 `PID_Incremental_Calc(...)` 那一小段附近

原因：

- 目标转速生成逻辑已在此函数中
- 当前 AI+PI 路径也在此函数中
- 最终硬件输出链路也在此函数中

## 必须新增文件

- `Core/Inc/mpc_ctrl.h`
- `MDK-ARM/mpc_ctrl.c`

## 必须小改文件

- `MDK-ARM/run.c`
- `MDK-ARM/ECU_f407.uvprojx`

## 坚决不能动的文件

- `Core/Src/main.c`
- `MDK-ARM/timer.c`
- `MDK-ARM/usart.c`
- 启动状态机相关逻辑 `Pre_Heat / Ignition / Start_On`
- `AI/App/app_x-cube-ai.c`
- `generated/network*`
- 串口协议和遥测格式相关链路

## run.h 是否必须改

当前最小范围下，`run.h` 原则上可以不改。

原因：

- `mpc_ctrl.h` 可仅在 `run.c` 内部包含
- 当前 `MPC_Init/MPC_Step` 不需要暴露给其他编译单元

只有当后续确认别的编译单元需要调用 MPC 接口时，才考虑最小补声明。

## MPC_Init 最合理调用时机

`MPC_Init()` 不应在上电时调用，而应只在以下两种情况触发：

1. 首次切入 `Run_Mode=3` 且当前 backend=MPC
2. backend 从 AI_PI 切换到 MPC

初始化时必须以当前真实值装载历史缓存：

- `Status_PAR.RPM`
- `Control_PAR.Pump_PWM`

目的是避免切换第一拍发生跳变。

## 文字版调用图

`TIM1 1ms中断`
-> `timer.c` 累加计数
-> 每 20 ms 置 `ControlFlag`
-> `main.c` 主循环检测 `ControlFlag`
-> `switch(Run_Mode)`
-> `case 3`
-> `PCSet_mode3_Control()`
-> 保留原 `Expected_RPM` 分段时序
-> 选择 backend

backend 0：

- 构造 AI 输入
- `STM32CubeAI_Studio_AI_Process()`
- `rl_action -> Kp/Ki`
- `PID_Incremental_Calc()`
- 生成 `Control_PAR.Pump_PWM`

backend 1：

- 若首次切入或发生 backend 边沿切换，先 `MPC_Init(current_rpm, current_pwm)`
- `MPC_Step(Expected_RPM, RPM, Pump_PWM)`
- 内部 LPV-ARX 预测 + 小搜索
- 生成 `Control_PAR.Pump_PWM`

两条路径汇合后：

- 写回 `Control_PAR.Pump_PWM`
- 继续沿用原有限幅
- 继续沿用原 `TIM4 CH2` 输出链路

## 风险点

1. backend 切入瞬间若历史缓存未正确装载，会导致输出不连续
2. `uvprojx` 为显式文件列表，漏挂 `mpc_ctrl.c` 会导致工程内无法编译
3. 当前 AI 路径已存在，改动必须只在 mode3 控速核心附近插入，不能扩散
