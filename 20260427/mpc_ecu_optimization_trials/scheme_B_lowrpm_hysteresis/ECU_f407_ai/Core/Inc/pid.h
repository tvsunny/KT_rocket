#ifndef __PID_H
#define __PID_H
#include "stm32f4xx_hal.h"  // 使用 STM32F4 的 HAL 库

// 定义 PID 结构体
typedef struct {
    float Kp;         // 比例系数
    float Ki;         // 积分系数
    float Kd;         // 微分系数

    float PrevError;  // 上上次误差值（Error[-2]）
    float LastError;  // 上次误差值（Error[-1]）
    float Error;      // 当前误差值（Error[0]）
    uint16_t output;  // 控制输出值
    float Error_int;  // 误差积分
    float output_max; // 输出值最大限幅
    float Error_int_max; // 误差积分最大限幅
} PID;

/**
 * @brief 初始化 PID 控制器
 *
 * @param pid 指向 PID 结构体的指针
 * @param Kp 比例系数
 * @param Ki 积分系数
 * @param Kd 微分系数
 * @param output_max 输出值最大限制
 * @param Error_int_max 积分项最大限制
 */
void PID_Init(PID *pid, float Kp, float Ki, float Kd, float output_max,float Error_int_max);

/**
 * @brief 使用位置式 PI 计算输出
 *
 * @param pid 指向 PID 结构体的指针
 * @param Target_val 目标值（设定值）
 * @param Actual_val 实际值（反馈值）
 * @return uint16_t 限幅后的控制输出
 */
uint16_t PID_Incremental_Calc(PID *pid, float Target_val, float Actual_val);

#endif // __PID_H
