#include "timer.h"
#include "Data.h"
#include "math.h"
#include "run.h"

static uint16_t Counter = 0;    // 定义计数器
volatile uint32_t Counter_S = 0; // 时间轴         运行时间记录，以秒为单位
volatile uint8_t STPCFlag = 0;    // 发送标志
volatile uint8_t Flag_1ms = 0;    // 转速标志
volatile uint8_t Flag_300ms = 0;  // 温度采集标志
volatile uint8_t ControlFlag = 0; // 控制标志
// 转速计算全局变量
volatile uint32_t lastCapture = 0;    // 上一次捕获值
volatile uint32_t pulseDuration = 0;  // 时间差   即脉冲持续时间
volatile uint32_t currentCapture = 0; // 当前捕获
volatile uint8_t OverflowCount = 0;    // 定义溢出中断    溢出中断计数，用于捕获定时器溢

extern Parameter  Status_PAR;          //外部变量引用，在其他文件中定义
extern SetParameter Control_PAR;

//定时器捕获中断回调函数
/**
 * @brief  定时器输入捕获中断回调函数
 * @param  htim 指向定时器句柄的指针
 * @note   主要用于计算输入脉冲的时间间隔
 */
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim){
                                                                                                   //htim->Instance 存储的是当前定时器的基地址。
	if (htim->Instance == TIM3 && htim->Channel == HAL_TIM_ACTIVE_CHANNEL_1) {                     //htim 是 TIM_HandleTypeDef 结构体的指针，表示当前触发中断的定时器。
			// 读取当前捕获值                                                                       //htim->Channel 代表触发中断的通道
			currentCapture = HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_1);

			// 计算时间差，考虑计数器溢出的情况                                                               //定时器（Timer）在嵌入式系统中用于计时和测量时间间隔。
			if (currentCapture >= lastCapture) {                                                             //它是一个有限位数的计数器，比如 16 位定时器的最大值是 65535（0xFFFF），当计数达到这个值后，再加 1 就会溢出变成 0（归零）。
					pulseDuration = currentCapture - lastCapture ;               //正常情况                                                                                                           
				  pulseDuration = OverflowCount*0xFFFF + pulseDuration;           
			} else {
					pulseDuration = (OverflowCount * 0xFFFF - lastCapture + currentCapture + 1); // 溢出处理
			}
			OverflowCount = 0;             //清除溢出计数
		  lastCapture = currentCapture; // 更新上一次捕获值
			Flag_1ms = 1;                        //触发标志，表示有新数据
			Status_PAR.Numpulses = pulseDuration; //提取高电平
			pulseDuration = 0;  // 脉冲清0
	}
			//Num_pulses++;
}

// ===================== 定时器周期中断回调 =====================
/**
 * @brief  定时器周期溢出中断回调  当指定的定时器计数到预设的值时，就会调用此函数。
 * @param  htim 指向定时器句柄的指针
 * @note   负责周期性任务，如温度采集、数据更新、LED 翻转等
 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM1)     // 仅在 TIM1 触发时执行
	{
	    Counter++;  //计时器溢出时，counter加1，表示1ms过去了
//		if (g_test_time_enable)
//          {
//             g_test_time_ms++;
//           }
		if (Counter%300 == 0)  // 300 毫秒
        {
            Flag_300ms = 1;    // 设置max6675温度读取
        }
		
		if (Counter%100 == 0)  // 100 毫秒
		{
		    STPCFlag = 1;      // 设置数采标志  发送一组状态参数字节
			//更新阀门状态
                       	Status_PAR.Valve1 = Control_PAR.Valve1;
						Status_PAR.Valve2 = Control_PAR.Valve2;
			            //更新pwm参数
						Status_PAR.Igniter_PWM = Control_PAR.Igniter_PWM;
						Status_PAR.Pump_PWM = Control_PAR.Pump_PWM;
						Status_PAR.Moter_PWM = Control_PAR.Moter_RPM;
			            Status_PAR.Expected_RPM = Control_PAR.Expected_RPM;
			            
		}
						if (Counter%20 == 0)   // 20毫秒
        {		
						ControlFlag = 1;   // 设置控制周期
        }
		
		if (Counter%1000 == 0) // 每 1000 次计数（1000 毫秒）
        {
					  Counter_S++;  //计数，表示过去了1秒
					  HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13); // 翻转小灯亮灭
					  Counter = 0;      // 计数器清0
        }
	}
	if (htim->Instance == TIM3)  // 确保是定时器2的溢出中断  表示信号超过了一定时间（比如20个定时器周期）都没有检测到新的脉冲信号，认为信号已丢失。
    {
        // 处理定时器溢出事件
        // 比如切换一个 LED 或其他操作
       OverflowCount++;          
			 if(OverflowCount>20) {             // 如果超过一定次数（说明信号丢失），清零脉冲数
					Flag_1ms = 1;                         // 触发1ms标志，表示已超过计时范围
					Status_PAR.Numpulses = 0;          // 脉冲计数清0
			 }
		}
}
