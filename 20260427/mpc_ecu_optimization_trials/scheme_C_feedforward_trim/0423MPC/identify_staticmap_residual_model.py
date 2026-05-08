import os
import json
from dataclasses import dataclass, asdict

import numpy as np
import pandas as pd
import matplotlib.pyplot as plt


# ==========================================================
# 可调参数
# 这一部分就是辨识时最需要改的参数，集中放在最前面
# ==========================================================
@dataclass
class IdentifyConfig:
    # 输入数据，当前只支持 csv
    data_file: str = "engine_data.csv"

    # 输出文件夹，所有结果都保存到这里
    output_dir: str = "outputs_identify"

    # 控制周期。原始数据是 0.1 s，这里插值到 0.02 s
    dt: float = 0.02

    # 训练集比例
    train_ratio: float = 0.30

    # 提取稳态点时，取每个稳态段最后多少比例做平均
    tail_ratio: float = 0.70

    # 残差模型候选阶次
    na_candidates: tuple = (1, 2, 3, 4, 5, 6)
    nb_candidates: tuple = (1, 2, 3)

    # 模型复杂度惩罚。越大越偏向低阶模型
    order_penalty: float = 0.05


CFG = IdentifyConfig()
BASE_DIR = os.path.dirname(os.path.abspath(__file__))
DATA_PATH = os.path.join(BASE_DIR, CFG.data_file)
OUT_DIR = os.path.join(BASE_DIR, CFG.output_dir)
os.makedirs(OUT_DIR, exist_ok=True)


# ==========================================================
# 数据读取与重采样
# 当前数据列名已经明确，因此不再保留通用匹配函数
# ==========================================================
def load_csv_data(csv_path: str):
    """
    读取原始 csv。
    当前默认列名为：
    time(s), Pump-PWM, RPM, Expectedrpm, EGT

    这里温度列 EGT 不参与建模，只保留时间、输入、输出、参考。
    """
    df = pd.read_csv(csv_path)
    df = df[["time(s)", "Pump-PWM", "RPM", "Expectedrpm"]].copy()
    df.columns = ["time", "u", "y", "r"]

    for col in ["time", "u", "y", "r"]:
        df[col] = pd.to_numeric(df[col], errors="coerce")

    df = df.dropna().sort_values("time").reset_index(drop=True)
    df = df[~df["time"].duplicated(keep="first")].reset_index(drop=True)

    return df


def resample_data(df: pd.DataFrame, dt: float):
    """
    把原始数据统一插值到控制周期 dt。
    这样后面辨识和 MPC 使用的是同一采样时间。
    """
    t_raw = df["time"].to_numpy(dtype=float)
    u_raw = df["u"].to_numpy(dtype=float)
    y_raw = df["y"].to_numpy(dtype=float)
    r_raw = df["r"].to_numpy(dtype=float)

    if len(t_raw) < 30:
        raise ValueError("数据点太少，至少需要 30 个以上样本。")

    t = np.arange(t_raw[0], t_raw[-1] + 0.5 * dt, dt)
    u = np.interp(t, t_raw, u_raw)
    y = np.interp(t, t_raw, y_raw)
    r = np.interp(t, t_raw, r_raw)
    return t, u, y, r


# ==========================================================
# 稳态映射
# 思路很简单：
# 1. 用参考转速变化点把原始数据切成若干稳态段
# 2. 每一段末尾取平均，得到稳态 PWM 和稳态 RPM
# 3. 用这些点构建静态映射 y_eq = f(u)
# ==========================================================

def build_steady_map(df_raw: pd.DataFrame, tail_ratio: float):
    t_raw = df_raw["time"].to_numpy(dtype=float)
    u_raw = df_raw["u"].to_numpy(dtype=float)
    y_raw = df_raw["y"].to_numpy(dtype=float)
    r_raw = df_raw["r"].to_numpy(dtype=float)

    split_idx = np.r_[0, np.where(np.diff(r_raw) != 0)[0] + 1, len(r_raw)]
    steady_records = []

    for i in range(len(split_idx) - 1):
        s = int(split_idx[i])
        e = int(split_idx[i + 1])
        seg_len = e - s
        if seg_len < 5:
            continue

        # 只取该稳态段末尾部分，避免把过渡过程混进去
        tail_start = s + int(seg_len * (1.0 - tail_ratio))
        tail_start = min(max(tail_start, s), e - 1)

        steady_records.append(
            {
                "ref_rpm": float(np.mean(r_raw[s:e])),
                "u_ss": float(np.mean(u_raw[tail_start:e])),
                "y_ss": float(np.mean(y_raw[tail_start:e])),
                "t_start": float(t_raw[s]),
                "t_end": float(t_raw[e - 1]),
            }
        )

    seg_df = pd.DataFrame(steady_records)

    # 同一参考转速如果出现多次，先做平均，再按 u_ss 排序
    map_df = (
        seg_df.groupby("ref_rpm", as_index=False)
        .agg({"u_ss": "mean", "y_ss": "mean"})
        .sort_values("u_ss")
        .reset_index(drop=True)
    )

    if len(map_df) < 2:
        raise ValueError("稳态映射点不足，至少需要 2 个稳态点。")

    return seg_df, map_df



def interp_linear_with_extrapolation(xp, yp, x):
    """
    分段线性插值。
    超出边界时，不是夹死，而是用首末两段做线性外推。
    这样在 MPC 里，边界附近更平滑。
    """
    xp = np.asarray(xp, dtype=float)
    yp = np.asarray(yp, dtype=float)
    x = np.asarray(x, dtype=float)

    y = np.interp(x, xp, yp)

    left = x < xp[0]
    right = x > xp[-1]

    if np.any(left):
        k_left = (yp[1] - yp[0]) / (xp[1] - xp[0])
        y[left] = yp[0] + k_left * (x[left] - xp[0])

    if np.any(right):
        k_right = (yp[-1] - yp[-2]) / (xp[-1] - xp[-2])
        y[right] = yp[-1] + k_right * (x[right] - xp[-1])

    return y


# ==========================================================
# 残差动态模型
# 先用静态映射给出 y_eq(k)
# 再建模动态残差 e(k) = y(k) - y_eq(k)
#
# e(k) = a1*e(k-1)+...+ana*e(k-na) + b1*du(k-1)+...+bnb*du(k-nb)
# 其中 du(k)=u(k)-u(k-1)
# ==========================================================

def identify_residual_model(u, y, y_eq, na, nb, train_ratio):
    e = y - y_eq
    du = np.diff(u, prepend=u[0])

    n_total = len(y)
    n_train = int(train_ratio * n_total)
    k0 = max(na, nb, 1)

    phi = []
    target = []

    for k in range(k0, n_train):
        row = []

        # 过去的残差
        for i in range(1, na + 1):
            row.append(e[k - i])

        # 过去的控制增量
        for j in range(1, nb + 1):
            row.append(du[k - j])

        phi.append(row)
        target.append(e[k])

    phi = np.asarray(phi, dtype=float)
    target = np.asarray(target, dtype=float)
    theta, _, _, _ = np.linalg.lstsq(phi, target, rcond=None)

    return {
        "a": theta[:na],
        "b": theta[na:],
        "na": na,
        "nb": nb,
        "n_train": n_train,
        "k0": k0,
    }



def predict_one_step(u, y, y_eq, model):
    """
    一步预测用真实历史值推进，所以通常会比较准。
    这个指标更适合看“模型拟合能力”。
    """
    a = model["a"]
    b = model["b"]
    na = model["na"]
    nb = model["nb"]

    e = y - y_eq
    du = np.diff(u, prepend=u[0])
    n_total = len(y)
    k0 = max(na, nb, 1)

    y_hat = np.full(n_total, np.nan, dtype=float)

    for k in range(k0, n_total):
        row = []
        for i in range(1, na + 1):
            row.append(e[k - i])
        for j in range(1, nb + 1):
            row.append(du[k - j])

        e_hat = float(np.dot(np.r_[a, b], np.asarray(row, dtype=float)))
        y_hat[k] = y_eq[k] + e_hat

    return y_hat



def simulate_free_run(u, y, y_eq, model, start_idx):
    """
    自由运行从 start_idx 开始只靠模型自己滚动。
    这个指标更接近 MPC 真正会遇到的情形，所以更重要。
    """
    a = model["a"]
    b = model["b"]
    na = model["na"]
    nb = model["nb"]

    du = np.diff(u, prepend=u[0])
    n_total = len(y)
    k0 = max(na, nb, 1)
    start_idx = max(start_idx, k0)

    y_sim = y.copy().astype(float)
    e_sim = y_sim - y_eq

    for k in range(start_idx, n_total):
        row = []
        for i in range(1, na + 1):
            row.append(e_sim[k - i])
        for j in range(1, nb + 1):
            row.append(du[k - j])

        e_sim[k] = float(np.dot(np.r_[a, b], np.asarray(row, dtype=float)))
        y_sim[k] = y_eq[k] + e_sim[k]

    return y_sim


# ==========================================================
# 评价指标
# ==========================================================

def rmse(y_true, y_pred):
    mask = np.isfinite(y_pred)
    return float(np.sqrt(np.mean((y_true[mask] - y_pred[mask]) ** 2)))


def mae(y_true, y_pred):
    mask = np.isfinite(y_pred)
    return float(np.mean(np.abs(y_true[mask] - y_pred[mask])))


def mape_percent(y_true, y_pred):
    mask = np.isfinite(y_pred)
    denom = np.maximum(np.abs(y_true[mask]), 1.0)
    return float(np.mean(np.abs((y_true[mask] - y_pred[mask]) / denom)) * 100.0)


# ==========================================================
# 主流程
# ==========================================================

def main():
    print("开始读取数据...")
    df_raw = load_csv_data(DATA_PATH)
    t, u, y, r = resample_data(df_raw, CFG.dt)
    print(f"重采样完成: dt = {CFG.dt:.3f} s, N = {len(t)}")

    print("开始提取稳态映射...")
    seg_df, map_df = build_steady_map(df_raw, CFG.tail_ratio)
    u_map = map_df["u_ss"].to_numpy(dtype=float)
    y_map = map_df["y_ss"].to_numpy(dtype=float)
    y_eq = interp_linear_with_extrapolation(u_map, y_map, u)

    print("稳态映射点:")
    for _, row in map_df.iterrows():
        print(f"  ref={row['ref_rpm']:.0f} rpm, u_ss={row['u_ss']:.2f}, y_ss={row['y_ss']:.2f}")

    print("开始搜索残差模型阶次...")
    search_records = []
    best_pack = None

    for na in CFG.na_candidates:
        for nb in CFG.nb_candidates:
            model = identify_residual_model(u, y, y_eq, na=na, nb=nb, train_ratio=CFG.train_ratio)
            y_hat = predict_one_step(u, y, y_eq, model)
            y_sim = simulate_free_run(u, y, y_eq, model, start_idx=model["n_train"])

            test_idx = np.arange(max(model["k0"], model["n_train"]), len(y))
            metrics = {
                "na": na,
                "nb": nb,
                "rmse_1step_test": rmse(y[test_idx], y_hat[test_idx]),
                "mae_1step_test": mae(y[test_idx], y_hat[test_idx]),
                "mape_1step_test": mape_percent(y[test_idx], y_hat[test_idx]),
                "rmse_free_test": rmse(y[test_idx], y_sim[test_idx]),
                "mae_free_test": mae(y[test_idx], y_sim[test_idx]),
                "mape_free_test": mape_percent(y[test_idx], y_sim[test_idx]),
            }
            search_records.append(metrics)

            # 以自由运行误差为主，再轻微惩罚高阶模型
            score = metrics["rmse_free_test"] + CFG.order_penalty * (na + nb)
            if best_pack is None or score < best_pack["score"]:
                best_pack = {
                    "score": score,
                    "model": model,
                    "y_hat": y_hat,
                    "y_sim": y_sim,
                    "metrics": metrics,
                }

    model = best_pack["model"]
    y_hat = best_pack["y_hat"]
    y_sim = best_pack["y_sim"]
    metrics = best_pack["metrics"]

    print("\n===== 选中的模型 =====")
    print(f"na = {model['na']}, nb = {model['nb']}")
    print("a =", model["a"])
    print("b =", model["b"])

    print("\n===== 测试集误差 =====")
    print(f"一步预测 RMSE = {metrics['rmse_1step_test']:.4f} rpm")
    print(f"一步预测 MAE  = {metrics['mae_1step_test']:.4f} rpm")
    print(f"一步预测 MAPE = {metrics['mape_1step_test']:.6f} %")
    print(f"自由运行 RMSE = {metrics['rmse_free_test']:.4f} rpm")
    print(f"自由运行 MAE  = {metrics['mae_free_test']:.4f} rpm")
    print(f"自由运行 MAPE = {metrics['mape_free_test']:.6f} %")

    # 保存模型。第二个文件只需要这些核心量
    np.savez(
        os.path.join(OUT_DIR, "identified_mpc_model.npz"),
        dt=np.array([CFG.dt], dtype=float),
        na=np.array([model["na"]], dtype=int),
        nb=np.array([model["nb"]], dtype=int),
        a=np.asarray(model["a"], dtype=float),
        b=np.asarray(model["b"], dtype=float),
        u_map=np.asarray(u_map, dtype=float),
        y_map=np.asarray(y_map, dtype=float),
        u_min=np.array([float(np.min(u))], dtype=float),
        u_max=np.array([float(np.max(u))], dtype=float),
    )

    pd.DataFrame(search_records).to_csv(os.path.join(OUT_DIR, "model_order_search_results.csv"), index=False)
    seg_df.to_csv(os.path.join(OUT_DIR, "steady_segments.csv"), index=False)
    map_df.to_csv(os.path.join(OUT_DIR, "steady_map_points.csv"), index=False)

    pd.DataFrame(
        {
            "time_s": t,
            "ref_rpm": r,
            "pump_pwm": u,
            "rpm_measured": y,
            "rpm_static_map": y_eq,
            "rpm_one_step": y_hat,
            "rpm_free_run": y_sim,
        }
    ).to_csv(os.path.join(OUT_DIR, "model_validation_results.csv"), index=False)

    info = {
        "config": asdict(CFG),
        "selected_model": {"na": int(model["na"]), "nb": int(model["nb"])},
        "test_metrics": metrics,
    }
    with open(os.path.join(OUT_DIR, "identified_model_info.json"), "w", encoding="utf-8") as f:
        json.dump(info, f, ensure_ascii=False, indent=2)

    # 图1：稳态映射
    plt.figure(figsize=(8, 5))
    plt.plot(u_map, y_map, "o-", label="Steady map")
    plt.xlabel("Pump-PWM")
    plt.ylabel("Steady RPM")
    plt.title("Steady-state Map")
    plt.grid(True, alpha=0.3)
    plt.legend()
    plt.tight_layout()
    plt.savefig(os.path.join(OUT_DIR, "steady_map.png"), dpi=150)
    plt.close()

    # 图2：模型验证
    n_train = model["n_train"]
    plt.figure(figsize=(12, 10))

    plt.subplot(4, 1, 1)
    plt.plot(t, u, label="Measured PWM")
    plt.axvline(t[n_train], linestyle="--", linewidth=1, label="Train/Test split")
    plt.ylabel("PWM")
    plt.grid(True, alpha=0.3)
    plt.legend()

    plt.subplot(4, 1, 2)
    plt.plot(t, y, label="Measured RPM")
    plt.plot(t, y_eq, "--", label="Static map output")
    plt.axvline(t[n_train], linestyle="--", linewidth=1)
    plt.ylabel("RPM")
    plt.grid(True, alpha=0.3)
    plt.legend()

    plt.subplot(4, 1, 3)
    plt.plot(t, y, label="Measured RPM")
    plt.plot(t, y_hat, "--", label="One-step prediction")
    plt.axvline(t[n_train], linestyle="--", linewidth=1)
    plt.ylabel("RPM")
    plt.grid(True, alpha=0.3)
    plt.legend()

    plt.subplot(4, 1, 4)
    plt.plot(t, y, label="Measured RPM")
    plt.plot(t, y_sim, "--", label="Free-run simulation")
    plt.axvline(t[n_train], linestyle="--", linewidth=1)
    plt.xlabel("Time (s)")
    plt.ylabel("RPM")
    plt.grid(True, alpha=0.3)
    plt.legend()

    plt.tight_layout()
    plt.savefig(os.path.join(OUT_DIR, "model_validation.png"), dpi=150)
    plt.close()

    print("\n文件已保存到:")
    print(f"  {OUT_DIR}")


if __name__ == "__main__":
    main()
