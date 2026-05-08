#ifndef __TIMER_H
#define __TIMER_H

#include "stm32f4xx_hal.h"  // Ê¹ÓÃ STM32F4 µÄ HAL ¿â

extern TIM_HandleTypeDef htim1;
extern TIM_HandleTypeDef htim2;
extern TIM_HandleTypeDef htim3;
extern TIM_HandleTypeDef htim4;
extern TIM_HandleTypeDef htim8;
void TIM1_Init(void);
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim);
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim);

#endif // __TIMER_H
