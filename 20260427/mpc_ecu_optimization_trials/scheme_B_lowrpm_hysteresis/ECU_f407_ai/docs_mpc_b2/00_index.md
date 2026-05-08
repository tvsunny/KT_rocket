# MPC B2 接入留痕索引

## 当前阶段

- 当前阶段：阶段 1 结束，正在补齐阶段 0/1 文档留痕，尚未开始本轮新的业务补丁扩展
- 当前代码状态：工作区内已经存在一版最小 MPC 接入补丁，已新增 `mpc_ctrl.h/.c`，并在 `run.c` 中插入 backend 分支
- 当前验证状态：尚未执行本轮最小编译检查

## 已完成步骤

1. 阅读 `MPC0414/MPC0414` 下 5 个关键文件，确认当前 MPC 版本口径
2. 阅读 ECU 工程关键文件，确认 `Run_Mode=3` 入口、`Pump_PWM` 生成位置和最小落点
3. 在工作区中已经形成一版最小补丁：
   - 新增 `Core/Inc/mpc_ctrl.h`
   - 新增 `MDK-ARM/mpc_ctrl.c`
   - 小改 `MDK-ARM/run.c`
   - 小改 `MDK-ARM/ECU_f407.uvprojx`
4. 建立 `docs_mpc_b2` 留痕目录并初始化文档

## 待完成步骤

1. 复核当前补丁是否完全符合新增文档规则和范围约束
2. 执行一次最小编译检查
3. 若编译失败，做最小修复并记录
4. 根据人工审阅意见决定是否继续接 backend 切换入口

## 本次改动涉及文件清单

### 已读取的 MPC 文件

- `MPC0414/MPC0414/main_mpc.py`
- `MPC0414/MPC0414/mpc_control.py`
- `MPC0414/MPC0414/lpv_ident.py`
- `MPC0414/MPC0414/artifacts_mpc/lpv_model.json`
- `MPC0414/MPC0414/artifacts_mpc/mpc_params.json`

### 已读取的 ECU 文件

- `Core/Src/main.c`
- `MDK-ARM/timer.c`
- `MDK-ARM/run.c`
- `Core/Inc/run.h`
- `MDK-ARM/ECU_f407.uvprojx`
- `AI/App/app_x-cube-ai.c`
- `generated/network.h`

### 当前工作区中已改动的文件

- `Core/Inc/mpc_ctrl.h`
- `MDK-ARM/mpc_ctrl.c`
- `MDK-ARM/run.c`
- `MDK-ARM/ECU_f407.uvprojx`

## 当前结论摘要

- 当前 ECU 不是 MPC 版本，而是“启动状态机 + 闭环 PI + 板端 AI 调 Kp/Ki”
- 主循环、1 ms/20 ms/100 ms/300 ms 节拍、启动状态机、串口链路都不应改动
- 最小落点只能放在 `Run_Mode=3 -> PCSet_mode3_Control()`
- 当前 MPC 真实口径是 `LPV-ARX + 小搜索枚举 MPC`
- 控制对象是 RPM，控制量是 `Pump_PWM`
- 预测域为 8，控制域为 1，候选 `du={-3,0,3}`
- 当前工作区中已接入一版最小 backend 分支，默认行为仍保持 AI+PI

## 下一步计划

1. 补齐 `03_patch_log.md`、`04_compile_check.md` 的阶段留痕
2. 执行最小编译检查
3. 若编译通过，确认当前阻塞点只剩 backend 入口接法
4. 若编译失败，先做最小修复，不扩范围
