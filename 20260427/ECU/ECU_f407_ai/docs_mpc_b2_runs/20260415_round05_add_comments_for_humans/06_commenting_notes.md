# Round 05 Commenting Notes

## 本轮目标

- 把当前 MPC 接入相关代码解释得更容易让新手顺着读懂

## 计划重点

- 解释 `Run_Mode=3` 为什么是 MPC 接入落点
- 解释 AI+PI backend 和 MPC backend 的区别
- 解释 `MPC_Config`、`MPC_State`、`MPC_Init()`、`MPC_Step()`
- 解释这版 MPC 为什么是“保守小搜索版”

## 建议阅读顺序占位

## 这次主要解释了哪些概念

- `Run_Mode=3` 在这套 ECU 里为什么是 MPC 接入落点
- AI+PI backend 与 MPC backend 的关系
- backend 默认为什么仍然保持 AI+PI
- 为什么切入 MPC 时要先 `MPC_Init()`
- `MPC_Config` 和 `MPC_State` 分别是什么
- 这版 MPC 为什么不是“大而全求解器”，而是“保守小搜索版”
- LPV-ARX 在这里怎么帮助预测下一拍转速

## 哪几段代码最值得先读

1. `run.c` 里 `PCSet_mode3_Control()` 的末段 backend 分支
2. `mpc_ctrl.h` 里的 `MPC_Config` / `MPC_State`
3. `mpc_ctrl.c` 里的 `MPC_Init()` 和 `MPC_Step()`
4. `mpc_ctrl.c` 里的 `MPC_PredictNext()`

## 如果完全不懂 MPC，建议按这个顺序看

1. 先看 `run.c`
   - 先理解这套 ECU 原本怎么控制转速
   - 再理解 mode3 为什么能接两种 backend
2. 再看 `mpc_ctrl.h`
   - 先把“固定配置”和“运行时状态”分开理解
3. 再看 `mpc_ctrl.c`
   - 先读文件头
   - 再读 `MPC_Init()`
   - 再读 `MPC_Step()`
   - 最后回头看 `MPC_PredictNext()`

## 给新手的阅读建议

- 不要一开始就盯着 `theta[8]` 这类参数细节
- 先抓住主线：
  - 当前目标转速是多少
  - backend 选了谁
  - 最后打出了多大的 `Pump_PWM`
- 能把这条主线看通，再去看模型和代价函数，就会轻松很多
