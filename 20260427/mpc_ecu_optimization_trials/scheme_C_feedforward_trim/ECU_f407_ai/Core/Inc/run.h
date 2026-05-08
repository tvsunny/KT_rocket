#ifndef RUN_H
#define RUN_H

#include "stm32f4xx_hal.h" // STM32 HAL 库

// 运行逻辑相关接口

/**
 * @brief 模式 1 的手动控制逻辑
 *
 * 负责把上位机下发的点火头、油泵、电机和阀门指令写到执行器。
 */

void STPC(void); // 打包并发送状态到 PC
void Eng_Status_1ms(void); // 1 ms 节拍下的转速处理
void Eng_Status_300ms(void); // 300 ms 节拍下的温度采集
void PCSet_mode1_Control(void); // 手动执行器控制
void PCSet_mode2_Control(void); // 启动流程控制
void PCSet_mode3_Control(void); // 转速闭环控制（AI+PI / MPC）

uint32_t calculate_rpm(uint32_t Numpulses); // 由脉冲周期计算转速

extern volatile uint32_t g_test_time_ms;
extern volatile uint8_t  g_test_time_enable;

void TestTime_Start(void);
void TestTime_Stop(void);
void TestTime_Reset(void);

void Pre_Heat(void);     // 点火头预热阶段
void Ignition(void);     // 点火阶段
void Start_On(void);     // 启动加速阶段
void Start_Run(void);    // 启动后的运行阶段
void Cool(void);         // 冷却 / 降速控制
void Stop(void);         // 停机并关闭执行器
void operate_expect(void); // 按目标转速做闭环调节
void calm(void);         // 冷却流程
#endif // RUN_H
