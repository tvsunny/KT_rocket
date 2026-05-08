#include "mpc_ctrl_0423.h"

typedef struct {
    float u_prev;
    float e_hist0;
    float e_hist1;
} MPC0423_PredictState;

static float mpc0423_absf(float x)
{
    return (x >= 0.0f) ? x : -x;
}

static float mpc0423_clipf(float x, float lower, float upper)
{
    if (x < lower) {
        return lower;
    }
    if (x > upper) {
        return upper;
    }
    return x;
}

static float mpc0423_interp_linear_extrap(const float *xp, const float *yp, uint32_t n, float x)
{
    uint32_t i;

    if (n < 2U) {
        return yp[0];
    }

    if (x <= xp[0]) {
        return yp[0] + (x - xp[0]) * (yp[1] - yp[0]) / (xp[1] - xp[0]);
    }

    if (x >= xp[n - 1U]) {
        return yp[n - 1U] + (x - xp[n - 1U]) * (yp[n - 1U] - yp[n - 2U]) / (xp[n - 1U] - xp[n - 2U]);
    }

    for (i = 0U; i < (n - 1U); ++i) {
        if ((x >= xp[i]) && (x <= xp[i + 1U])) {
            return yp[i] + (x - xp[i]) * (yp[i + 1U] - yp[i]) / (xp[i + 1U] - xp[i]);
        }
    }

    return yp[n - 1U];
}

static float mpc0423_inverse_steady_pwm(const MPC0423_Config *config, float ref_rpm)
{
    return mpc0423_interp_linear_extrap(config->y_map, config->u_map, MPC0423_STEADY_MAP_LEN, ref_rpm);
}

static float mpc0423_stage_cost(float y_pred, float r_pred, float u_pred, float du_pred, const MPC0423_Config *config)
{
    return (config->qy * (y_pred - r_pred) * (y_pred - r_pred))
         + (config->ru * u_pred * u_pred)
         + (config->rdu * du_pred * du_pred);
}

static void mpc0423_kf_reset(MPC0423_State *state, const MPC0423_Config *config, float rpm_now)
{
    state->kf_x = rpm_now;
    state->kf_p = config->p0_kf;
    state->filtered_rpm = rpm_now;
}

static float mpc0423_kf_step(MPC0423_State *state, const MPC0423_Config *config, float rpm_meas)
{
    float p_pred = state->kf_p + config->q_kf;
    float k_gain = p_pred / (p_pred + config->r_kf);
    float x_new = state->kf_x + k_gain * (rpm_meas - state->kf_x);
    float p_new = (1.0f - k_gain) * p_pred;

    state->kf_x = x_new;
    state->kf_p = p_new;
    state->filtered_rpm = x_new;
    return x_new;
}

static MPC0423_PredictState mpc0423_make_predict_state(const MPC0423_Config *config, float y_now, float pwm_now)
{
    MPC0423_PredictState state;
    float y_eq = mpc0423_interp_linear_extrap(config->u_map, config->y_map, MPC0423_STEADY_MAP_LEN, pwm_now);
    float e0 = y_now - y_eq;

    state.u_prev = pwm_now;
    state.e_hist0 = e0;
    state.e_hist1 = e0;
    return state;
}

static void mpc0423_predict_step(const MPC0423_Config *config,
                                 const MPC0423_PredictState *state_in,
                                 float du_cmd,
                                 MPC0423_PredictState *state_out,
                                 float *y_next,
                                 float *u_next,
                                 float *du_eff)
{
    float u_new;
    float du_limited = mpc0423_clipf(du_cmd, config->du_min, config->du_max);
    float e_next;
    float y_eq_next;

    u_new = mpc0423_clipf(state_in->u_prev + du_limited, config->output_min, config->output_max);
    *du_eff = u_new - state_in->u_prev;

    e_next = (config->a[0] * state_in->e_hist0)
           + (config->a[1] * state_in->e_hist1)
           + (config->b[0] * (*du_eff));

    y_eq_next = mpc0423_interp_linear_extrap(config->u_map, config->y_map, MPC0423_STEADY_MAP_LEN, u_new);
    *y_next = y_eq_next + e_next;
    *u_next = u_new;

    state_out->u_prev = u_new;
    state_out->e_hist0 = e_next;
    state_out->e_hist1 = state_in->e_hist0;
}

typedef struct {
    MPC0423_PredictState state;
    float cost;
    float first_du;
    uint8_t first_candidate;
} MPC0423_BeamNode;

static void mpc0423_select_du(const MPC0423_Config *config,
                              const MPC0423_PredictState *start_state,
                              uint16_t ref_rpm,
                              float *best_du,
                              float *best_u,
                              float *best_cost,
                              uint8_t *best_candidate)
{
    MPC0423_BeamNode beam[MPC0423_BEAM_WIDTH * 3U];
    MPC0423_BeamNode next_beam[MPC0423_BEAM_WIDTH * 3U];
    uint32_t beam_count = 1U;
    uint32_t h;
    uint32_t i;
    uint32_t j;

    beam[0].state = *start_state;
    beam[0].cost = 0.0f;
    beam[0].first_du = 0.0f;
    beam[0].first_candidate = 0xFFU;

    for (h = 0U; h < MPC0423_PRED_HORIZON; ++h) {
        uint32_t next_count = 0U;

        for (i = 0U; i < beam_count; ++i) {
            for (j = 0U; j < 3U; ++j) {
                MPC0423_BeamNode node;
                float y_next;
                float u_next;
                float du_eff;

                mpc0423_predict_step(config, &beam[i].state, config->du_candidates[j], &node.state, &y_next, &u_next, &du_eff);
                node.cost = beam[i].cost + mpc0423_stage_cost(y_next, (float)ref_rpm, u_next, du_eff, config);
                node.first_du = (beam[i].first_candidate == 0xFFU) ? config->du_candidates[j] : beam[i].first_du;
                node.first_candidate = (beam[i].first_candidate == 0xFFU) ? (uint8_t)j : beam[i].first_candidate;
                next_beam[next_count++] = node;
            }
        }

        for (i = 0U; i < next_count; ++i) {
            for (j = i + 1U; j < next_count; ++j) {
                if (next_beam[j].cost < next_beam[i].cost) {
                    MPC0423_BeamNode tmp = next_beam[i];
                    next_beam[i] = next_beam[j];
                    next_beam[j] = tmp;
                }
            }
        }

        beam_count = (next_count < MPC0423_BEAM_WIDTH) ? next_count : MPC0423_BEAM_WIDTH;
        for (i = 0U; i < beam_count; ++i) {
            beam[i] = next_beam[i];
        }
    }

    *best_du = beam[0].first_du;
    *best_candidate = beam[0].first_candidate;
    *best_cost = beam[0].cost;
    *best_u = mpc0423_clipf(start_state->u_prev + (*best_du), config->output_min, config->output_max);
}

void MPC0423_Init(MPC0423_State *state, const MPC0423_Config *config, uint16_t rpm_now, uint16_t pwm_now)
{
    if ((state == 0) || (config == 0)) {
        return;
    }

    mpc0423_kf_reset(state, config, (float)rpm_now);
    state->residual_now = (float)rpm_now
        - mpc0423_interp_linear_extrap(config->u_map, config->y_map, MPC0423_STEADY_MAP_LEN, (float)pwm_now);
    state->last_pwm = (float)pwm_now;
    state->last_du = 0.0f;
    state->last_cost = 0.0f;
    state->last_candidate = 1U;
    state->deadzone_active = 0U;
    state->initialized = 1U;
}

uint16_t MPC0423_Step(MPC0423_State *state, const MPC0423_Config *config, uint16_t ref_rpm, uint16_t rpm_meas, uint16_t pwm_now)
{
    MPC0423_PredictState predict_state;
    float filtered_rpm;
    float error_rpm;
    float best_du = 0.0f;
    float best_u = (float)pwm_now;
    float best_cost = 0.0f;
    uint8_t best_candidate = 1U;

    if ((state == 0) || (config == 0)) {
        return pwm_now;
    }

    if (state->initialized == 0U) {
        MPC0423_Init(state, config, rpm_meas, pwm_now);
    }

    filtered_rpm = mpc0423_kf_step(state, config, (float)rpm_meas);
    predict_state = mpc0423_make_predict_state(config, filtered_rpm, (float)pwm_now);
    state->residual_now = predict_state.e_hist0;

    error_rpm = (float)ref_rpm - filtered_rpm;
    if (mpc0423_absf(error_rpm) <= config->error_deadzone_rpm) {
        state->deadzone_active = 1U;
        best_du = 0.0f;
        best_u = (float)pwm_now;
        best_cost = mpc0423_stage_cost(filtered_rpm, (float)ref_rpm, (float)pwm_now, 0.0f, config);
        best_candidate = 1U;
    } else {
        float u_ff;
        float u_trimmed;
        state->deadzone_active = 0U;
        mpc0423_select_du(config, &predict_state, ref_rpm, &best_du, &best_u, &best_cost, &best_candidate);
        u_ff = mpc0423_inverse_steady_pwm(config, (float)ref_rpm);
        u_trimmed = mpc0423_clipf(best_u, u_ff - 120.0f, u_ff + 120.0f);
        best_du = mpc0423_clipf(u_trimmed - (float)pwm_now, config->du_min, config->du_max);
        best_u = (float)pwm_now + best_du;
    }

    state->last_du = best_du;
    state->last_pwm = best_u;
    state->last_cost = best_cost;
    state->last_candidate = best_candidate;
    return (uint16_t)(best_u + 0.5f);
}

void MPC0423_GetDebug(const MPC0423_State *state, MPC0423_Debug *debug_out)
{
    if ((state == 0) || (debug_out == 0)) {
        return;
    }

    debug_out->deadzone_active = state->deadzone_active;
    debug_out->selected_candidate = state->last_candidate;
    debug_out->filtered_rpm = state->filtered_rpm;
    debug_out->residual_now = state->residual_now;
    debug_out->best_du = state->last_du;
    debug_out->best_u = state->last_pwm;
    debug_out->best_cost = state->last_cost;
}
