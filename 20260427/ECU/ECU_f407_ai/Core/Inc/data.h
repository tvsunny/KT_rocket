#ifndef DATA_H
#define DATA_H

#include <stdint.h>
#include "stm32f4xx_hal.h"  // 使用 STM32F4 的 HAL 库

// 运行状态参数
typedef struct {
    uint16_t TIME_100ms;         // 状态发送计数
    uint32_t Test_Time_ms;       // 试验时间，单位 ms
    uint16_t RPM;                // 转速，单位 RPM
    uint32_t Numpulses;          // 转速脉冲周期计数
    uint16_t Expected_RPM;       // 目标转速，单位 RPM
    uint16_t T51;                // T51 温度
    uint16_t T52;                // T52 温度
    uint16_t Moter_speed;        // 电机转速反馈
    uint16_t Trust;              // 推力测量值
    uint16_t FuelFlow;           // 燃油流量测量值
    uint16_t Pump_PWM;           // 油泵 PWM
    uint16_t Igniter_PWM;        // 点火头 PWM
    uint16_t Moter_PWM;          // 电机 PWM
    uint8_t  Valve1;             // 电磁阀 1 状态
    uint8_t  Valve2;             // 电磁阀 2 状态
    float Kp_AI;                 // 当前实际使用的 Kp
    float Ki_AI;                 // 当前实际使用的 Ki
} Parameter;

// 控制指令参数
typedef struct {
    uint32_t TIME_20ms;          // 控制周期计数
    uint16_t Expected_RPM;       // 目标转速，单位 RPM
    uint16_t Pump_PWM;           // 油泵 PWM
    uint16_t Igniter_PWM;        // 点火头 PWM
    uint16_t Moter_RPM;          // 电机目标转速
    GPIO_PinState Valve1;        // 电磁阀 1 指令
    GPIO_PinState Valve2;        // 电磁阀 2 指令
    uint16_t Moter_PWM;          // 电机 PWM
} SetParameter;

#endif // DATA_H
