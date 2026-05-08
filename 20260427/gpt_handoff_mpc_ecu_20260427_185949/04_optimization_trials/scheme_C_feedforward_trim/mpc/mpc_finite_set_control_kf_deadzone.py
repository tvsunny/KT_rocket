import os
import json
from dataclasses import dataclass, asdict

import numpy as np
import pandas as pd
try:
    import matplotlib.pyplot as plt
except ModuleNotFoundError:
    class _NoPlot:
        def __getattr__(self, name):
            def _noop(*args, **kwargs):
                return None
            return _noop
    plt = _NoPlot()


# ==========================================================
# 1) 所有可调参数都集中放在这里
#    以后调参只改这一块
# ==========================================================
@dataclass
class MPCConfig:
    # ---------- 文件路径 ----------
    data_file: str = "engine_data.csv"
    model_file: str = os.path.join("outputs_identify", "identified_mpc_model.npz")
    output_dir: str = "outputs_mpc_kf_deadzone"

    # ---------- MPC 参数 ----------
    pred_horizon: int = 8
    ctrl_horizon: int = 1

    # ---------- 代价函数权重 ----------
    qy: float = 0.015
    ru: float = 1e-6
    rdu: float = 6

    # ---------- PWM 约束 ----------
    output_min: float = 0.0
    output_max: float = 6400.0

    # ---------- 单步控制增量约束 ----------
    du_min: float = -5.0
    du_max: float = 5.0
    du_candidates: tuple = (-5.0, 0.0, 5.0)

    # ---------- 初始 PWM ----------
    u_init: float = 900.0

    # ---------- 搜索参数 ----------
    beam_width: int = 3

    # ---------- 工程抗振参数 ----------
    # 误差死区。|参考-滤波后转速| 小于该值时，直接 du = 0。
    error_deadzone_rpm: float = 90.0

    # ECU runs this MPC once every 5 control ticks and holds PWM in between.
    decimate_ticks: int = 5

    # Feedforward anchor: convert target RPM to the steady PWM needed by the
    # identified map, then let MPC trim only around that anchor.
    use_reference_feedforward: bool = True
    trim_band_pwm: float = 120.0

    # ---------- 简单标量卡尔曼滤波参数 ----------
    # 状态方程：x(k) = x(k-1) + w
    # 测量方程：z(k) = x(k) + v
    # q_kf 越大，越相信测量的快速变化
    # r_kf 越大，越抑制测量尖峰
    use_kalman_filter: bool = True
    q_kf: float = 400.0
    r_kf: float = 25000.0
    p0_kf: float = 10000.0


CFG = MPCConfig()


# ==========================================================
# 2) 基础工具函数
# ==========================================================
def ensure_dir(path: str):
    os.makedirs(path, exist_ok=True)


def clip_value(x: float, lower: float, upper: float) -> float:
    if x < lower:
        return lower
    if x > upper:
        return upper
    return x


def interp_linear_with_extrapolation(xp, yp, x):
    """
    线性插值 + 两端线性外推。
    稳态映射超出样本区间时，仍保持末端斜率，不直接钳成常值。
    """
    xp = np.asarray(xp, dtype=float)
    yp = np.asarray(yp, dtype=float)
    x = np.asarray(x, dtype=float)

    y = np.interp(x, xp, yp)

    left_mask = x < xp[0]
    right_mask = x > xp[-1]

    if np.any(left_mask):
        k_left = (yp[1] - yp[0]) / (xp[1] - xp[0])
        y[left_mask] = yp[0] + k_left * (x[left_mask] - xp[0])

    if np.any(right_mask):
        k_right = (yp[-1] - yp[-2]) / (xp[-1] - xp[-2])
        y[right_mask] = yp[-1] + k_right * (x[right_mask] - xp[-1])

    return y


def scalar_interp(xp, yp, x: float) -> float:
    return float(interp_linear_with_extrapolation(xp, yp, np.array([x], dtype=float))[0])


def scalar_inverse_interp(xp, yp, y: float) -> float:
    return float(interp_linear_with_extrapolation(yp, xp, np.array([y], dtype=float))[0])


def get_npz_scalar(data, key: str, default=None, required: bool = False):
    """兼容不同版本 npz 文件中的标量读取。"""
    if key not in data.files:
        if required:
            raise KeyError(f"模型文件中缺少字段: {key}")
        return default

    value = np.asarray(data[key])
    if value.ndim == 0:
        return value.item()
    if value.size == 1:
        return value.reshape(-1)[0].item()
    return value


# ==========================================================
# 3) 简单标量卡尔曼滤波器
#    这里只是给 RPM 测量去尖峰，不引入复杂模型
# ==========================================================
def kf_init(x0: float, p0: float):
    return {"x": float(x0), "p": float(p0)}


def kf_step(kf_state: dict, z_meas: float, q: float, r: float):
    """
    一维常值模型卡尔曼滤波。

    预测：
        x^- = x
        P^- = P + Q

    更新：
        K = P^- / (P^- + R)
        x = x^- + K (z - x^-)
        P = (1-K) P^-
    """
    x_pred = float(kf_state["x"])
    p_pred = float(kf_state["p"] + q)

    k_gain = p_pred / (p_pred + r)
    x_new = x_pred + k_gain * (float(z_meas) - x_pred)
    p_new = (1.0 - k_gain) * p_pred

    return {"x": float(x_new), "p": float(p_new)}, float(x_new), float(k_gain)


# ==========================================================
# 4) 数据读取
# ==========================================================
def load_csv_and_resample(csv_path: str, target_dt: float):
    """
    只读取当前这份 csv 中固定的 4 列，并重采样到 target_dt。

    列定义：
    - time(s)      时间
    - Pump-PWM     PID 实测 PWM
    - RPM          PID 实测转速
    - Expectedrpm  参考转速
    """
    df = pd.read_csv(csv_path)
    df = df[["time(s)", "Pump-PWM", "RPM", "Expectedrpm"]].copy()
    df.columns = ["time", "u_pid", "y_pid", "r"]

    for col in ["time", "u_pid", "y_pid", "r"]:
        df[col] = pd.to_numeric(df[col], errors="coerce")

    df = df.dropna().sort_values("time").reset_index(drop=True)
    df = df[~df["time"].duplicated(keep="first")].reset_index(drop=True)

    t_raw = df["time"].to_numpy(dtype=float)
    u_pid_raw = df["u_pid"].to_numpy(dtype=float)
    y_pid_raw = df["y_pid"].to_numpy(dtype=float)
    r_raw = df["r"].to_numpy(dtype=float)

    t = np.arange(t_raw[0], t_raw[-1] + 0.5 * target_dt, target_dt)
    u_pid = np.interp(t, t_raw, u_pid_raw)
    y_pid = np.interp(t, t_raw, y_pid_raw)
    r = np.interp(t, t_raw, r_raw)

    return t, r, u_pid, y_pid


# ==========================================================
# 5) 读取辨识模型
# ==========================================================
def load_identified_model(npz_path: str):
    data = np.load(npz_path, allow_pickle=True)

    if "a" not in data.files or "b" not in data.files:
        raise KeyError("模型文件中缺少 a 或 b。")
    if "u_map" not in data.files or "y_map" not in data.files:
        raise KeyError("模型文件中缺少 u_map 或 y_map。")

    u_map = np.asarray(data["u_map"], dtype=float).reshape(-1)
    y_map = np.asarray(data["y_map"], dtype=float).reshape(-1)

    sort_idx = np.argsort(u_map)
    u_map = u_map[sort_idx]
    y_map = y_map[sort_idx]

    model = {
        "dt": float(get_npz_scalar(data, "dt", default=0.02, required=False)),
        "na": int(get_npz_scalar(data, "na", required=True)),
        "nb": int(get_npz_scalar(data, "nb", required=True)),
        "a": np.asarray(data["a"], dtype=float).reshape(-1),
        "b": np.asarray(data["b"], dtype=float).reshape(-1),
        "u_map": u_map,
        "y_map": y_map,
        "u_min_model": float(get_npz_scalar(data, "u_min", default=float(np.min(u_map)), required=False)),
        "u_max_model": float(get_npz_scalar(data, "u_max", default=float(np.max(u_map)), required=False)),
        "y_min_model": float(get_npz_scalar(data, "y_min", default=float(np.min(y_map)), required=False)),
        "y_max_model": float(get_npz_scalar(data, "y_max", default=float(np.max(y_map)), required=False)),
    }
    return model


# ==========================================================
# 6) 预测器状态初始化
#    模型形式：y = y_eq(u) + e
# ==========================================================
def init_predictor_state(y0: float, u0: float, model: dict):
    na = model["na"]
    nb = model["nb"]

    y_eq0 = scalar_interp(model["u_map"], model["y_map"], u0)
    e0 = y0 - y_eq0

    state = {
        "u_prev": float(u0),
        "e_hist": [float(e0)] * na,
        "du_hist": [0.0] * max(nb - 1, 0),
    }
    return state


# ==========================================================
# 7) 单步预测器
# ==========================================================
def predictor_step(state: dict, du_cmd: float, model: dict, cfg: MPCConfig):
    a = model["a"]
    b = model["b"]
    na = model["na"]
    nb = model["nb"]

    u_prev = state["u_prev"]
    e_hist = state["e_hist"]
    du_hist = state["du_hist"]

    # 先限制控制增量，再限制 PWM 幅值
    du_cmd = clip_value(float(du_cmd), cfg.du_min, cfg.du_max)
    u_new = clip_value(u_prev + du_cmd, cfg.output_min, cfg.output_max)
    du_eff = u_new - u_prev

    # 残差动态
    e_next = 0.0
    for i in range(na):
        e_next += a[i] * e_hist[i]

    e_next += b[0] * du_eff
    for j in range(1, nb):
        e_next += b[j] * du_hist[j - 1]

    # 稳态映射 + 残差
    y_eq_next = scalar_interp(model["u_map"], model["y_map"], u_new)
    y_next = y_eq_next + e_next

    # 更新历史
    e_hist_new = [e_next] + e_hist[:-1] if na > 1 else [e_next]

    if nb > 1:
        du_hist_new = [du_eff] + du_hist[:-1] if nb > 2 else [du_eff]
    else:
        du_hist_new = []

    next_state = {
        "u_prev": float(u_new),
        "e_hist": e_hist_new,
        "du_hist": du_hist_new,
    }
    return next_state, float(y_next), float(u_new), float(du_eff)


# ==========================================================
# 8) 代价函数
# ==========================================================
def stage_cost(y_pred: float, r_pred: float, u_pred: float, du_pred: float, cfg: MPCConfig):
    return (
        cfg.qy * (y_pred - r_pred) ** 2
        + cfg.ru * (u_pred ** 2)
        + cfg.rdu * (du_pred ** 2)
    )


# ==========================================================
# 9) 有限控制集 MPC
# ==========================================================
def select_du_by_fcs_mpc(state: dict, r_seq, model: dict, cfg: MPCConfig):
    """
    对未来 pred_horizon 拍做有限控制集搜索。
    每条路径都只记录一件最重要的事：第一拍该出什么 du。
    """
    candidate_set = [float(v) for v in cfg.du_candidates if cfg.du_min <= v <= cfg.du_max]
    if len(candidate_set) == 0:
        raise ValueError("du_candidates 在当前约束下为空。")

    beam = [{"cost": 0.0, "state": state, "first_du": None}]

    for h in range(len(r_seq)):
        beam_new = []

        for item in beam:
            for du in candidate_set:
                next_state, y_next, u_next, du_eff = predictor_step(item["state"], du, model, cfg)
                cost_new = item["cost"] + stage_cost(y_next, float(r_seq[h]), u_next, du_eff, cfg)
                first_du = du if item["first_du"] is None else item["first_du"]
                beam_new.append({"cost": cost_new, "state": next_state, "first_du": first_du})

        beam_new.sort(key=lambda x: x["cost"])
        beam = beam_new[: max(1, int(cfg.beam_width))]

    best_item = min(beam, key=lambda x: x["cost"])
    return float(best_item["first_du"]), float(best_item["cost"])


# ==========================================================
# 10) 闭环仿真
#     - 被控对象先保持原模型不变
#     - 控制器模型和被控对象也先保持同一个
#     - 只在测量端加简单卡尔曼滤波
#     - 再加 50 rpm 误差死区
# ==========================================================
def simulate_closed_loop_mpc(t, r, model: dict, cfg: MPCConfig, y0: float):
    n = len(t)

    # 真实对象输出
    y_true = np.zeros(n, dtype=float)
    # 给控制器用的滤波后转速
    y_kf = np.zeros(n, dtype=float)
    # 这里对象模型没变，所以原始测量就等于对象真实输出
    y_meas = np.zeros(n, dtype=float)

    u_mpc = np.zeros(n, dtype=float)
    du_mpc = np.zeros(n, dtype=float)
    J_mpc = np.zeros(n, dtype=float)
    k_gain_hist = np.zeros(n, dtype=float)

    # 初值
    y_true[0] = float(y0)
    y_meas[0] = float(y0)
    y_kf[0] = float(y0)
    u_mpc[0] = float(cfg.u_init)

    # 控制器与对象，先共用同一个模型
    controller_state = init_predictor_state(y0=y_kf[0], u0=u_mpc[0], model=model)
    plant_state = init_predictor_state(y0=y_true[0], u0=u_mpc[0], model=model)

    # 卡尔曼滤波器状态
    if cfg.use_kalman_filter:
        kf_state = kf_init(x0=y0, p0=cfg.p0_kf)
    else:
        kf_state = None

    for k in range(n - 1):
        # ---------- 当前控制误差，用滤波后转速来算 ----------
        err_now = float(r[k] - y_kf[k])

        run_mpc_this_tick = (k % max(1, int(cfg.decimate_ticks)) == 0)

        if not run_mpc_this_tick:
            du_cmd = 0.0
            best_cost = stage_cost(y_kf[k], float(r[k]), u_mpc[k], 0.0, cfg)
        # ---------- 误差落入死区时，直接保持 PWM 不变 ----------
        elif abs(err_now) <= cfg.error_deadzone_rpm:
            du_cmd = 0.0
            best_cost = stage_cost(y_kf[k], float(r[k]), u_mpc[k], 0.0, cfg)
        else:
            # 构造未来参考序列
            r_seq = []
            for h in range(cfg.pred_horizon):
                idx = min(k + 1 + h, n - 1)
                r_seq.append(float(r[idx]))

            du_cmd, best_cost = select_du_by_fcs_mpc(
                state=controller_state,
                r_seq=r_seq,
                model=model,
                cfg=cfg,
            )

            if cfg.use_reference_feedforward:
                u_ff = scalar_inverse_interp(model["u_map"], model["y_map"], float(r[k]))
                u_next_raw = u_mpc[k] + du_cmd
                u_next_limited = clip_value(u_next_raw, u_ff - cfg.trim_band_pwm, u_ff + cfg.trim_band_pwm)
                du_cmd = clip_value(u_next_limited - u_mpc[k], cfg.du_min, cfg.du_max)

        # ---------- 把控制量施加到被控对象 ----------
        plant_state, y_next_true, u_next, du_eff = predictor_step(
            state=plant_state,
            du_cmd=du_cmd,
            model=model,
            cfg=cfg,
        )

        y_true[k + 1] = y_next_true
        y_meas[k + 1] = y_next_true
        u_mpc[k + 1] = u_next
        du_mpc[k + 1] = du_eff
        J_mpc[k + 1] = best_cost

        # ---------- 对 RPM 测量做简单卡尔曼滤波 ----------
        if cfg.use_kalman_filter:
            kf_state, y_filt, k_gain = kf_step(
                kf_state=kf_state,
                z_meas=y_meas[k + 1],
                q=cfg.q_kf,
                r=cfg.r_kf,
            )
            y_kf[k + 1] = y_filt
            k_gain_hist[k + 1] = k_gain
        else:
            y_kf[k + 1] = y_meas[k + 1]
            k_gain_hist[k + 1] = 1.0

        # ---------- 用滤波后的当前输出，重置控制器内部状态 ----------
        # 这样控制器看到的是“经过卡尔曼滤波后的转速”
        controller_state = init_predictor_state(
            y0=y_kf[k + 1],
            u0=u_mpc[k + 1],
            model=model,
        )

    return y_true, y_meas, y_kf, u_mpc, du_mpc, J_mpc, k_gain_hist


# ==========================================================
# 11) 评价指标
# ==========================================================
def compute_metrics(y_true, y_pred):
    err = np.asarray(y_pred, dtype=float) - np.asarray(y_true, dtype=float)
    return {
        "rmse": float(np.sqrt(np.mean(err ** 2))),
        "mae": float(np.mean(np.abs(err))),
        "max_abs_err": float(np.max(np.abs(err))),
    }


# ==========================================================
# 12) 保存结果
# ==========================================================
def save_results(t, r, y_pid, u_pid, y_true, y_meas, y_kf, u_mpc, du_mpc, J_mpc, k_gain_hist, out_dir: str):
    ensure_dir(out_dir)

    df = pd.DataFrame(
        {
            "time_s": t,
            "rpm_ref": r,
            "rpm_pid_measured": y_pid,
            "pwm_pid_measured": u_pid,
            "rpm_mpc_true": y_true,
            "rpm_mpc_measured_raw": y_meas,
            "rpm_mpc_measured_kf": y_kf,
            "pwm_mpc": u_mpc,
            "du_mpc": du_mpc,
            "rolling_cost_mpc": J_mpc,
            "kf_gain": k_gain_hist,
        }
    )
    csv_path = os.path.join(out_dir, "mpc_closed_loop_results.csv")
    df.to_csv(csv_path, index=False, encoding="utf-8-sig")

    plt.figure(figsize=(12, 7))
    plt.plot(t, r, "--", linewidth=2, label="Reference RPM")
    plt.plot(t, y_pid, linewidth=1.2, label="PID Measured RPM")
    plt.plot(t, y_true, linewidth=1.5, label="MPC True RPM")
    plt.plot(t, y_kf, linewidth=1.5, label="MPC RPM after Kalman")
    plt.xlabel("Time (s)")
    plt.ylabel("RPM")
    plt.title("MPC Closed-loop Tracking with Kalman Filter and Deadzone")
    plt.grid(True, alpha=0.3)
    plt.legend()
    plt.tight_layout()
    plt.savefig(os.path.join(out_dir, "mpc_closed_loop_tracking.png"), dpi=200)
    plt.close()

    plt.figure(figsize=(12, 7))
    plt.plot(t, u_pid, linewidth=1.2, label="PID Measured PWM")
    plt.plot(t, u_mpc, linewidth=1.5, label="MPC PWM")
    plt.xlabel("Time (s)")
    plt.ylabel("Pump PWM")
    plt.title("PWM Comparison")
    plt.grid(True, alpha=0.3)
    plt.legend()
    plt.tight_layout()
    plt.savefig(os.path.join(out_dir, "mpc_pwm_comparison.png"), dpi=200)
    plt.close()

    plt.figure(figsize=(12, 6))
    plt.step(t, du_mpc, where="post", linewidth=1.5, label="MPC du")
    plt.xlabel("Time (s)")
    plt.ylabel("du")
    plt.title("MPC Increment Sequence")
    plt.grid(True, alpha=0.3)
    plt.legend()
    plt.tight_layout()
    plt.savefig(os.path.join(out_dir, "mpc_du_sequence.png"), dpi=200)
    plt.close()

    plt.figure(figsize=(12, 6))
    plt.plot(t, y_meas, linewidth=1.0, label="Raw RPM")
    plt.plot(t, y_kf, linewidth=1.5, label="Kalman Filtered RPM")
    plt.xlabel("Time (s)")
    plt.ylabel("RPM")
    plt.title("RPM Measurement Filtering")
    plt.grid(True, alpha=0.3)
    plt.legend()
    plt.tight_layout()
    plt.savefig(os.path.join(out_dir, "rpm_kalman_filter.png"), dpi=200)
    plt.close()

    plt.figure(figsize=(12, 5))
    plt.plot(t, k_gain_hist, linewidth=1.2, label="Kalman Gain")
    plt.xlabel("Time (s)")
    plt.ylabel("K")
    plt.title("Kalman Gain History")
    plt.grid(True, alpha=0.3)
    plt.legend()
    plt.tight_layout()
    plt.savefig(os.path.join(out_dir, "kalman_gain_history.png"), dpi=200)
    plt.close()

    return csv_path


# ==========================================================
# 13) 主程序
# ==========================================================
def main():
    base_dir = os.path.dirname(os.path.abspath(__file__))
    data_path = os.path.join(base_dir, CFG.data_file)
    model_path = os.path.join(base_dir, CFG.model_file)
    out_dir = os.path.join(base_dir, CFG.output_dir)
    ensure_dir(out_dir)

    model = load_identified_model(model_path)
    dt = float(model["dt"])
    t, r, u_pid, y_pid = load_csv_and_resample(data_path, target_dt=dt)

    y0 = float(y_pid[0])

    y_true, y_meas, y_kf, u_mpc, du_mpc, J_mpc, k_gain_hist = simulate_closed_loop_mpc(
        t=t,
        r=r,
        model=model,
        cfg=CFG,
        y0=y0,
    )

    summary = {
        "config": asdict(CFG),
        "model_info": {
            "dt": float(model["dt"]),
            "na": int(model["na"]),
            "nb": int(model["nb"]),
            "u_min_model": float(model["u_min_model"]),
            "u_max_model": float(model["u_max_model"]),
            "y_min_model": float(model["y_min_model"]),
            "y_max_model": float(model["y_max_model"]),
        },
        "metrics": {
            "mpc_true_vs_ref": compute_metrics(r, y_true),
            "mpc_kf_vs_ref": compute_metrics(r, y_kf),
            "pid_vs_ref": compute_metrics(r, y_pid),
        },
    }

    with open(os.path.join(out_dir, "mpc_summary.json"), "w", encoding="utf-8") as f:
        json.dump(summary, f, ensure_ascii=False, indent=2)

    save_results(
        t=t,
        r=r,
        y_pid=y_pid,
        u_pid=u_pid,
        y_true=y_true,
        y_meas=y_meas,
        y_kf=y_kf,
        u_mpc=u_mpc,
        du_mpc=du_mpc,
        J_mpc=J_mpc,
        k_gain_hist=k_gain_hist,
        out_dir=out_dir,
    )

    print("MPC 运行完成。")
    print(f"结果文件夹: {out_dir}")
    print(f"MPC 真值跟踪 RMSE: {summary['metrics']['mpc_true_vs_ref']['rmse']:.3f} RPM")
    print(f"MPC 滤波后跟踪 RMSE: {summary['metrics']['mpc_kf_vs_ref']['rmse']:.3f} RPM")
    print(f"PID 跟踪 RMSE: {summary['metrics']['pid_vs_ref']['rmse']:.3f} RPM")


if __name__ == "__main__":
    main()
