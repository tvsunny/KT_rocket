#ifndef USART_H
#define USART_H

#include "Data.h"  // 确保包含 Parameter 结构体定义
#include "stm32f4xx_hal.h"  // 使用 STM32F4 的 HAL 库

void SendToPC(Parameter Testpage);
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart);
// 通过 Modbus 帧发送目标电机转速
void Send_Motor_Speed(uint16_t speed);
void set_square_wave(uint32_t freq_hz);
#endif // USART_H
