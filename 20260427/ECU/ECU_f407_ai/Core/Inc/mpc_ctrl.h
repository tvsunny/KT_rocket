#ifndef MPC_CTRL_H
#define MPC_CTRL_H

#include <stdint.h>

/*
 * 这个头文件只负责说明当前工程里用到的 MPC 接口和数据结构。
 * 这里不放算法细节，主要告诉调用方：
 * 1. 这版 MPC 需要哪些固定参数
 * 2. 运行时要保存哪些历史量
 * 3. run.c 应该如何初始化和调用它
 */

#ifdef __cplusplus
extern "C" {
#endif

#define MPC_NA                2U
#define MPC_NB                2U
#define MPC_NK                1U
#define MPC_U_HIST_LEN        (MPC_NK + MPC_NB)
#define MPC_PRED_HORIZON      8U
#define MPC_CTRL_HORIZON      1U

/* 这组参数对应离线辨识得到的模型和代价函数权重。
 * 可以把它理解成“这版 MPC 的配置表”：
 * 它告诉控制器模型怎么预测、输出允许到哪里、候选动作有哪些。 */
typedef struct {
    float theta[8];             /* LPV-ARX 模型参数: [a0(2), b0(2), a1(2), b1(2)] */
    uint16_t output_min;        /* 控制输出下限，对应油泵 PWM 最小允许值 */
    uint16_t output_max;        /* 控制输出上限，对应油泵 PWM 最大允许值 */
    int16_t du_min;             /* 单拍控制增量 du 的最小值 */
    int16_t du_max;             /* 单拍控制增量 du 的最大值 */
    int16_t du_candidates[3];   /* 候选控制增量集合，这版 MPC 只在这几个值里搜索 */
    float qy;                   /* 跟踪误差权重，越大越强调转速跟踪 */
    float ru;                   /* 控制量权重，越大越抑制过大的 PWM */
    float rdu;                  /* 控制增量权重，越大越抑制 PWM 快速变化 */
    float rho_mu;               /* 调度量 rho 的均值，用于当前转速归一化 */
    float rho_sigma;            /* 调度量 rho 的标准差，用于当前转速归一化 */
} MPC_Config;

/* 这里保存的是运行时状态，不是固定参数。
 * MPC 每一拍都要用前几拍的输入和输出做预测，
 * 所以这些历史量必须记下来。 */
typedef struct {
    float y_hist[MPC_NA];           /* 输出历史缓存，这里保存最近几拍的转速 */
    uint16_t u_hist[MPC_U_HIST_LEN];/* 输入历史缓存，这里保存最近几拍的油泵 PWM */
    uint16_t last_u;                /* 上一拍实际输出的 PWM */
    uint8_t initialized;            /* 是否已初始化，1 表示历史缓存已有效 */
} MPC_State;

/* 用当前真实转速和当前 PWM 装载历史缓存。
 * 这个函数主要在切入 MPC 的那一拍调用，
 * 目的是让控制器从当前真实工况起步。 */
void MPC_Init(MPC_State *state, const MPC_Config *config, uint16_t rpm_now, uint16_t pwm_now);

/* 做一次 MPC 决策，返回本拍建议输出的油泵 PWM。
 * 调用方只需要给目标转速、当前转速和当前 PWM，
 * 历史量都封装在 MPC_State 里。 */
uint16_t MPC_Step(MPC_State *state, const MPC_Config *config, uint16_t ref_rpm, uint16_t rpm_now, uint16_t pwm_now);

#ifdef __cplusplus
}
#endif

#endif
