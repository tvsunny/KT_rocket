#ifndef MAX6675_H
#define MAX6675_H

#include "stm32f4xx_hal.h"  // 根据你的 MCU 修改头文件

// 函数声明
void MAX6675_Init(void);  // 初始化函数
float MAX6675_ReadTemperature(uint8_t sensor);  // 读取温度，传感器编号 1 或 2

#endif // MAX6675_H
