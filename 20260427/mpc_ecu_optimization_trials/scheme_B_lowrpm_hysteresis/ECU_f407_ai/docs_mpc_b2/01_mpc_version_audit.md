# 当前 MPC 版本口径确认

## 读取文件清单

- `MPC0414/MPC0414/main_mpc.py`
- `MPC0414/MPC0414/mpc_control.py`
- `MPC0414/MPC0414/lpv_ident.py`
- `MPC0414/MPC0414/artifacts_mpc/lpv_model.json`
- `MPC0414/MPC0414/artifacts_mpc/mpc_params.json`

## 当前模型类型

当前不是状态空间 QP 求解器版本，而是基于 `LPV-ARX` 模型的离散 MPC 版本。

- `lpv_ident.py`：负责辨识 LPV-ARX 模型
- `mpc_control.py`：负责一步预测、代价评估和候选控制序列枚举
- `main_mpc.py`：负责离线仿真和参数装载

## y / u 含义

- `y`：RPM
- `u`：`Pump_PWM`
- `r`：参考转速 `ref_rpm`

因此板端移植的核心口径应围绕：

- `Control_PAR.Expected_RPM`
- `Status_PAR.RPM`
- `Control_PAR.Pump_PWM`

## 模型阶次

来自 `artifacts_mpc/lpv_model.json`：

- `na = 2`
- `nb = 2`
- `nk = 1`

模型参数 `theta` 共 8 个，组织方式与 `mpc_control.py` 一致：

- `a0(2)`
- `b0(2)`
- `a1(2)`
- `b1(2)`

当前调度变量为基于 RPM 的归一化量：

- `rho_mu = 27840.83322789815`
- `rho_sigma = 6924.117735463211`

## MPC 参数

来自 `artifacts_mpc/mpc_params.json`：

- `pred_horizon = 8`
- `ctrl_horizon = 1`
- `qy = 0.01`
- `ru = 1e-5`
- `rdu = 0.1`
- `output_min = 0`
- `output_max = 6400`
- `du_min = -3`
- `du_max = 3`
- `du_candidates = {-3, 0, 3}`
- `u_init = 800`

## 一步决策最少需要哪些输入

根据 `solve_mpc_step()` 与 `evaluate_mpc_sequence()`，单次 MPC 决策至少需要：

- 当前参考窗口 `ref_seq`
- 输出历史 `y_hist`
- 输入历史 `u_hist`
- 当前控制量 `current_u`
- 模型参数 `model`
- MPC 参数 `mpc_params`

移植到板端后，可收敛成最小接口：

- `ref_rpm`
- `rpm_now`
- `pwm_now`

其余历史量和模型参数放入 `MPC_State / MPC_Config` 内部维护。

## 板端第一版必须保留的内容

- LPV-ARX 一步预测公式
- 预测域 `8`
- 控制域 `1`
- 候选 `du={-3,0,3}` 的小搜索
- `output` 限幅
- `du` 限幅
- 以当前 `Expected_RPM / RPM / Pump_PWM` 为板端接口口径
- 仅在切入 MPC 时装载当前 `RPM/PWM` 到历史缓存

## 板端第一版可以先简化的内容

- 不移植离线仿真、CSV 输出和绘图逻辑
- 不移植整段参考轨迹处理，先使用“未来 8 步恒等于当前 `Expected_RPM`”的参考窗口
- 不做在线重辨识
- 不引入更复杂求解器

## 风险点

1. 切入 MPC 时历史缓存若未按当前 `RPM/PWM` 重灌，第一拍容易跳变
2. 板端若直接把单个 `Expected_RPM` 作为参考窗口，需要明确这是有意简化
3. 该版本本质上是“保守小搜索 MPC”，不是完整优化器，效果仍需后续上机验证

## 约束说明

后续 `mpc_ctrl.c/.h` 的结构和参数应以本次实际读取结果为准，不允许依据历史对话记忆另起口径。
