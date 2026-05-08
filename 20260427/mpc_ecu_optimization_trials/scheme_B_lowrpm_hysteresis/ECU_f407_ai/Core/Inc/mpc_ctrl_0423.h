#ifndef MPC_CTRL_0423_H
#define MPC_CTRL_0423_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MPC0423_STEADY_MAP_LEN 8U
#define MPC0423_PRED_HORIZON   8U
#define MPC0423_BEAM_WIDTH     3U

typedef struct {
    float dt_s;
    float qy;
    float ru;
    float rdu;
    float error_deadzone_rpm;
    float q_kf;
    float r_kf;
    float p0_kf;
    float output_min;
    float output_max;
    float du_min;
    float du_max;
    float du_candidates[3];
    float a[2];
    float b[1];
    float u_map[MPC0423_STEADY_MAP_LEN];
    float y_map[MPC0423_STEADY_MAP_LEN];
} MPC0423_Config;

typedef struct {
    float kf_x;
    float kf_p;
    float filtered_rpm;
    float residual_now;
    float last_pwm;
    float last_du;
    float last_nonzero_du;
    float last_cost;
    uint8_t last_candidate;
    uint8_t initialized;
    uint8_t deadzone_active;
} MPC0423_State;

typedef struct {
    uint8_t deadzone_active;
    uint8_t selected_candidate;
    float filtered_rpm;
    float residual_now;
    float best_du;
    float best_u;
    float best_cost;
} MPC0423_Debug;

void MPC0423_Init(MPC0423_State *state, const MPC0423_Config *config, uint16_t rpm_now, uint16_t pwm_now);
uint16_t MPC0423_Step(MPC0423_State *state, const MPC0423_Config *config, uint16_t ref_rpm, uint16_t rpm_meas, uint16_t pwm_now);
void MPC0423_GetDebug(const MPC0423_State *state, MPC0423_Debug *debug_out);

#ifdef __cplusplus
}
#endif

#endif
