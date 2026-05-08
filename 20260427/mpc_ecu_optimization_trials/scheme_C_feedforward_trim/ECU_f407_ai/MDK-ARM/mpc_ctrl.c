#include "mpc_ctrl.h"

/*
 * 这个文件实现的是当前工程里“够用就好”的 MPC 版本。
 * 它不是通用大而全求解器，而是基于 LPV-ARX 模型的保守小搜索版：
 * 每拍只在少量候选控制增量里做比较，挑代价最小的那个。
 */

/* 用离线辨识得到的 LPV-ARX 模型做一步预测。
 * 这里的 y 可以理解为转速 RPM，u 可以理解为油泵 PWM。
 * 作用很直接：假设当前历史量已知，先估算下一拍转速会到哪里。 */
static float MPC_PredictNext(const MPC_Config *config, const float *y_hist, const uint16_t *u_hist)
{
    float rho;
    float y_next = 0.0f;
    const float *a0 = &config->theta[0];
    const float *b0 = &config->theta[MPC_NA];
    const float *a1 = &config->theta[MPC_NA + MPC_NB];
    const float *b1 = &config->theta[(2U * MPC_NA) + MPC_NB];
    uint32_t i;

    /* 这版模型不是固定系数模型，而是会随工况变化的 LPV-ARX。
     * 这里用当前 RPM 算一个归一化调度量 rho，再让 a/b 系数跟着 rho 微调。 */
    rho = (y_hist[0] - config->rho_mu) / config->rho_sigma;

    for (i = 0U; i < MPC_NA; ++i) {
        y_next += -(a0[i] + a1[i] * rho) * y_hist[i];
    }

    for (i = 0U; i < MPC_NB; ++i) {
        y_next += (b0[i] + b1[i] * rho) * (float)u_hist[i];
    }

    return y_next;
}

static uint16_t MPC_ClipOutput(const MPC_Config *config, int32_t u)
{
    /* 板端输出不能无限大，所以这里先把 PWM 限在允许范围内。
     * 这样做既是执行器保护，也是为了让预测和真实约束一致。 */
    if (u < (int32_t)config->output_min) {
        return config->output_min;
    }
    if (u > (int32_t)config->output_max) {
        return config->output_max;
    }
    return (uint16_t)u;
}

static int16_t MPC_ClipDu(const MPC_Config *config, int16_t du)
{
    /* du 表示这一拍准备让 PWM 变化多少。
     * 这里限制变化幅度，是为了让动作更保守，避免一拍改得太猛。 */
    if (du < config->du_min) {
        return config->du_min;
    }
    if (du > config->du_max) {
        return config->du_max;
    }
    return du;
}

/* 用当前真实测量值把 MPC 的历史缓存装好。
 * 这不是上电初始化，而是切到 MPC 时的对齐动作：
 * 让控制器从当前真实工况起步，而不是从空状态起步。 */
void MPC_Init(MPC_State *state, const MPC_Config *config, uint16_t rpm_now, uint16_t pwm_now)
{
    uint32_t i;

    (void)config;

    if (state == 0) {
        return;
    }

    for (i = 0U; i < MPC_NA; ++i) {
        state->y_hist[i] = (float)rpm_now;
    }

    for (i = 0U; i < MPC_U_HIST_LEN; ++i) {
        state->u_hist[i] = pwm_now;
    }

    state->last_u = pwm_now;
    state->initialized = 1U;
}

/* 做一次完整的 MPC 决策。
 * 基本流程是：
 * 1. 先把当前测量值写进历史量
 * 2. 枚举几个候选 du，这版只试 -3 / 0 / 3
 * 3. 用模型向前预测未来 8 拍
 * 4. 计算每个候选动作的代价
 * 5. 选代价最小的那个，输出新的 PWM */
uint16_t MPC_Step(MPC_State *state, const MPC_Config *config, uint16_t ref_rpm, uint16_t rpm_now, uint16_t pwm_now)
{
    float best_cost = 0.0f;
    uint16_t best_u = pwm_now;
    uint8_t candidate_idx;
    uint8_t first_candidate = 1U;

    if ((state == 0) || (config == 0)) {
        return pwm_now;
    }

    /* 正常情况下 run.c 会在进入 MPC 策略时先调一次 MPC_Init。
     * 这里保留一次兜底，防止调用方漏初始化。 */
    if (state->initialized == 0U) {
        MPC_Init(state, config, rpm_now, pwm_now);
    }

    /* 先把当前这一拍刚测到的值写进历史缓存。
     * 后面做预测时，就会以这份最新工况作为起点。 */
    state->y_hist[1] = state->y_hist[0];
    state->y_hist[0] = (float)rpm_now;
    state->u_hist[2] = state->u_hist[1];
    state->u_hist[1] = state->u_hist[0];
    state->u_hist[0] = pwm_now;
    state->last_u = pwm_now;

    /* 这版不是求连续最优解，而是在几个离散候选动作里挑一个。
     * 好处是实现简单、板端风险低，适合先把流程跑通。 */
    for (candidate_idx = 0U; candidate_idx < 3U; ++candidate_idx) {
        float cost = 0.0f;
        float local_y_hist[MPC_NA];
        uint16_t local_u_hist[MPC_U_HIST_LEN];
        uint16_t u_now = pwm_now;
        uint8_t k;

        local_y_hist[0] = state->y_hist[0];
        local_y_hist[1] = state->y_hist[1];
        local_u_hist[0] = state->u_hist[0];
        local_u_hist[1] = state->u_hist[1];
        local_u_hist[2] = state->u_hist[2];

        /* 预测域是 8，意思是每个候选动作都往前看 8 拍再决定值不值得选。
         * 控制域是 1，意思是本拍真正可变的动作只改第一步，后面默认保持。 */
        for (k = 0U; k < MPC_PRED_HORIZON; ++k) {
            int16_t du = 0;
            float y_next;
            float err;

            /* 控制域只有 1，所以只有第 1 步真正使用候选 du。
             * 后面的步长默认按“动作保持”继续往前推。 */
            if (k < MPC_CTRL_HORIZON) {
                du = config->du_candidates[candidate_idx];
            }

            du = MPC_ClipDu(config, du);
            u_now = MPC_ClipOutput(config, (int32_t)u_now + (int32_t)du);

            local_u_hist[2] = local_u_hist[1];
            local_u_hist[1] = local_u_hist[0];
            local_u_hist[0] = u_now;

            /* 用模型估算在这个候选动作下，下一拍 RPM 会落到哪里。 */
            y_next = MPC_PredictNext(config, local_y_hist, local_u_hist);
            err = (float)ref_rpm - y_next;

            /* 代价函数不追求复杂，重点看三件事：
             * 1. 转速离目标有多远
             * 2. PWM 本身是不是太大
             * 3. 这次动作改得是不是太猛 */
            cost += config->qy * err * err;
            cost += config->ru * (float)u_now * (float)u_now;
            cost += config->rdu * (float)du * (float)du;

            /* 如果预测结果高于目标值，再多罚一点。
             * 这是为了让这版控制器在板端更保守，少一点明显超调。 */
            if (y_next > (float)ref_rpm) {
                float overshoot = y_next - (float)ref_rpm;
                cost += 2.0f * config->qy * overshoot * overshoot;
            }

            local_y_hist[1] = local_y_hist[0];
            local_y_hist[0] = y_next;
        }

        if ((first_candidate != 0U) || (cost < best_cost)) {
            best_cost = cost;
            best_u = u_now;
            first_candidate = 0U;
        }
    }

    /* 把最终选中的 PWM 写回状态，供下一拍继续递推。 */
    state->u_hist[2] = state->u_hist[1];
    state->u_hist[1] = state->u_hist[0];
    state->u_hist[0] = best_u;
    state->last_u = best_u;

    return best_u;
}
