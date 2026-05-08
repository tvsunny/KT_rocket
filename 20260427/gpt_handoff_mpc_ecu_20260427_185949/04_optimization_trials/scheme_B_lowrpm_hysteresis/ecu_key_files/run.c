#include "data.h"  // Parameter / SetParameter 结构体定义
#include "stm32f4xx_hal.h"  // STM32F4 HAL 接口
#include "Timer.h"
#include "usart.h"
#include "max6675.h"
#include "Run.h"
#include "pid.h"
//#include "pid_a.h"
#include <stdbool.h>
#include <stdint.h>
#include "stm32f4xx_hal_gpio.h"
#include "app_x-cube-ai.h"
#include "mpc_ctrl.h"
#include "mpc_ctrl_0423.h"
#define RPM_SCALE 40000.0f
#define ERR_SCALE 12000.0f
/* 这个文件负责 ECU 运行流程里的主要控制逻辑。
 * 与 MPC 直接相关的部分只放在 Run_Mode=3 的闭环控速阶段。 */
/* 本轮只修注释和做代码检查，不改变主循环、节拍和状态机结构。 */
//****************运行状态****************
extern Parameter  Status_PAR;
extern SetParameter Control_PAR;
uint8_t RunID = 0;
extern uint8_t Run_Mode;

extern volatile uint32_t Counter_S; // 秒计时
uint16_t Moter_RPM_max =20000; // 电机转速上限
PID pid;
extern volatile uint16_t ADC1_Values[128];  // IN0 采样缓冲
extern volatile uint16_t ADC2_Values[128];  // IN4 采样缓冲
//****************转速计算****************
uint8_t a = 0;                    // 已采集的转速样本数
uint8_t i,j;                    
uint32_t Speed[10];               // 保存 10 个转速样本
uint32_t Speed_Ready = 0;         // 平均后的转速
uint32_t Sum = 0;                 // 求和用的临时累计值
uint16_t LastSpeed = 0;           // 上一次平滑后的转速
uint16_t temp2 = 100;             // 临时变量
uint32_t temp1;                   // 排序交换时的临时变量

//****************卡尔曼滤波****************
float x_est =10000.0f ;  // 当前估计值
float P = 1.0f;      // 估计协方差
float Q = 10.0f;     // 过程噪声
float R = 50.0f;     // 测量噪声

bool kalman = false;   // 是否启用卡尔曼滤波
bool checked = true ;  // 某些阶段只执行一次的标记
float RESET_THRESHOLD = 1200.0f; // 超过这个偏差时重置滤波

//****************AI / MPC 相关状态****************
static float rl_state[2] = {0.0f};     // AI 输入状态: 当前转速和误差的归一化值
static float rl_action[2] = {0.0f};    // AI 输出动作: 用来映射 Kp / Ki

static float rl_e_int  = 0.0f;         // 旧的积分残留状态

static float rl_kp_base = 0.02f;       // 固定 PI 的基础 Kp
static float rl_ki_base = 0.0003f;     // 固定 PI 的基础 Ki

static float rl_kp_now = 0.02f;        // 当前实际使用的 Kp
static float rl_ki_now = 0.0003f;      // 当前实际使用的 Ki

static float rl_kp_min = 0.0f;         // 旧的 Kp 下限残留，当前未参与逻辑
static float rl_kp_max = 0.10f;        // 旧的 Kp 上限残留，当前未参与逻辑
static float rl_ki_min = 0.0f;         // 旧的 Ki 下限残留，当前未参与逻辑
static float rl_ki_max = 0.01f;        // 旧的 Ki 上限残留，当前未参与逻辑

/* Run_Mode=3 keeps fixed strategies mutually exclusive. */
#define MODE3_CTRL_FIXED_PI   0U
#define MODE3_CTRL_AI_PI      1U
#define MODE3_CTRL_MPC        2U
#define MODE3_CTRL_MPC_0423   3U
#define MODE3_CTRL_DEFAULT    MODE3_CTRL_FIXED_PI
#define MPC0423_DECIMATE_TICKS 5U
/* Keep the fallback path explicit. This round enables the new 0423 backend here. */
volatile uint8_t g_mode3_ctrl_strategy = MODE3_CTRL_MPC_0423;
volatile uint8_t g_mode3_ctrl_strategy_dbg = MODE3_CTRL_DEFAULT;
volatile uint8_t g_mpc_init_pulse_dbg = 0U;
volatile uint16_t g_mode3_pump_pwm_dbg = 0U;
volatile uint16_t g_mode3_ref_rpm_dbg = 0U;
volatile uint16_t g_mode3_meas_rpm_dbg = 0U;
volatile uint16_t g_mpc_last_pwm_dbg = 0U;
volatile uint16_t g_mpc_last_ref_dbg = 0U;
volatile uint16_t g_mpc_last_rpm_dbg = 0U;
volatile uint8_t g_mpc0423_deadzone_dbg = 0U;
volatile uint8_t g_mpc0423_candidate_dbg = 0U;
volatile uint16_t g_mpc0423_filtered_rpm_dbg = 0U;
volatile float g_mpc0423_best_du_dbg = 0.0f;
volatile float g_mpc0423_residual_dbg = 0.0f;
volatile uint8_t g_mpc0423_run_pulse_dbg = 0U;
volatile uint8_t g_mpc0423_decim_counter_dbg = 0U;
volatile uint16_t g_mpc0423_hold_pwm_dbg = 0U;
static uint8_t g_mode3_active_latched = 0U;
static uint8_t g_mode3_last_strategy = 0xFFU;
static uint8_t g_mpc0423_decim_counter = 0U;
static uint16_t g_mpc0423_hold_pwm_cmd = 0U;
static MPC_State g_mpc_state;
static MPC0423_State g_mpc0423_state;
static MPC0423_Debug g_mpc0423_debug;
/* Old backend retained for rollback. */
static const MPC_Config g_mpc_config = {
    {
        -1.7468673843986888f,
         0.7490208173438224f,
         0.03609352645147539f,
        -0.006047533052056071f,
        -0.02689669421877927f,
         0.026672716180241546f,
        -0.005550691597613575f,
        -0.0018308982900800718f
    },
    0U,
    6400U,
    -3,
    3,
    {-3, 0, 3},
    0.01f,
    0.00001f,
    50.0f,
    27840.83322789815f,
    6924.117735463211f
};
/* New 0423 backend identified from static-map + residual model. */
static const MPC0423_Config g_mpc0423_config = {
    0.02f,
    0.015f,
    0.000001f,
    8.0f,
    100.0f,
    400.0f,
    25000.0f,
    10000.0f,
    0.0f,
    6400.0f,
    -4.0f,
    4.0f,
    {-4.0f, 0.0f, 4.0f},
    {1.69553398f, -0.69909085f},
    {-0.58787208f},
    {853.05494505f, 1083.72857143f, 1433.82857143f, 1674.11428571f, 1964.56428571f, 2393.22142857f, 2717.70000000f, 3178.49318182f},
    {14869.08791209f, 17717.35000000f, 21966.67500000f, 24584.13214286f, 27468.80000000f, 31038.65000000f, 33293.86428571f, 36013.86818182f}
};

volatile uint32_t g_test_time_ms = 0;
volatile uint8_t  g_test_time_enable = 0;

static void Mode3_ResetEntryLatch(void)
{
    g_mode3_active_latched = 0U;
    g_mode3_last_strategy = 0xFFU;
    g_mpc0423_decim_counter = 0U;
}

void TestTime_Start(void)
{
    g_test_time_ms = 0;
    g_test_time_enable = 1;
}

void TestTime_Stop(void)
{
    g_test_time_enable = 0;
}

void TestTime_Reset(void)
{
    g_test_time_ms = 0;
}
//****************卡尔曼滤波****************
// 当前代码里保留了一个简单的一维卡尔曼滤波器，用于做测量平滑。
float Kalman_Filter(float z){
		
      // 预测步
        float x_pred = x_est;  // 预测状态
        float P_pred = P + Q;  // 预测协方差
			
        // 更新步
        float K = P_pred / (P_pred + R);  // 卡尔曼增益
		
        x_est = x_pred + K * (z - x_pred);  // 更新状态估计
        P = (1 - K ) * P_pred;  // 更新协方差
			
        return x_est;  // 返回滤波结果
}

//****************数据采集****************

// 对样本做升序排序，后面会用它去掉极端值。
void sort(uint32_t* arr, uint8_t size) {
    for (uint8_t j = 0; j < size - 1; j++) {
        for (uint8_t i = 0; i < size - j - 1; i++) {
            if (arr[i] > arr[i + 1]) {
                // 交换 arr[i] 和 arr[i + 1]
                temp1 = arr[i];
                arr[i] = arr[i + 1];
                arr[i + 1] = temp1;
            }
        }
    }
}

// 根据脉冲数计算转速，并做一个简单的去极值平均。
uint32_t calculate_rpm(uint32_t Numpulses) {
	
	if(a<10){
		Speed[a] = 60*1000*1000/Status_PAR.Numpulses;
		Speed[a] = Speed[a]*9;
		a++;
	}
	if(a==10){
        sort(Speed, a);   // 排序后去掉最大值，减少尖峰干扰
		for(i=0;i<7;i++)
		{
            Sum+=Speed[i]; // 只累计较小的 7 个值
		}
        Speed_Ready=Sum/7/7;  // 每圈按 7 个叶片换算转速
		
		if (Speed_Ready > 0xFFFF) {
			Speed_Ready = 0x0000FFFF;
        }
      Sum = 0;
		a = 0;
   }
    // 返回平均后的转速值
	return Speed_Ready;
      
}
static inline uint16_t avg_u16(volatile uint16_t* buf, uint32_t n){
    uint32_t sum = 0;
    for(uint32_t i=0;i<n;i++) sum += buf[i];
    return (uint16_t)(sum / n);
}
void STPC(void)
{

	Status_PAR.TIME_100ms++;
	uint16_t adc1_raw = avg_u16(ADC1_Values, 128);
	uint16_t adc2_raw = avg_u16(ADC2_Values, 128);
    Status_PAR.Trust = (uint16_t)(adc1_raw / 4095.0f * 3.3f * 1000);
    Status_PAR.FuelFlow = (uint16_t)(adc2_raw / 4095.0f * 3.3f * 1000);
	Status_PAR.Kp_AI = rl_kp_now;
    Status_PAR.Ki_AI = rl_ki_now;
	//Status_PAR.Test_Time_ms = g_test_time_ms;
    SendToPC(Status_PAR);  // 发送状态数据到上位机
}

void Eng_Status_1ms(void)
{
//  uint16_t new_rpm = calculate_rpm(Status_PAR.Numpulses);  // 计算转速
//	Status_PAR.RPM = new_rpm;
    Status_PAR.RPM = calculate_rpm(Status_PAR.Numpulses);  // 直接更新当前转速
//	int compare = LastSpeed -1200;
//	if(compare <0) compare =0;
    // 下面保留了一版旧的转速平滑逻辑，目前没有启用。
	
//			if ((new_rpm >= compare) && (new_rpm <= LastSpeed + 1200)) {
//				Status_PAR.RPM = new_rpm;
//                LastSpeed = new_rpm;
//			} else {
//				Status_PAR.RPM = LastSpeed;
//			}
//		
//				if ((Status_PAR.RPM < LastSpeed - 1200) || (Status_PAR.RPM > LastSpeed + 1200)) {
//				Status_PAR.RPM = LastSpeed;
//			} else {
//				LastSpeed = Status_PAR.RPM;
//			}

}

void Eng_Status_300ms(void)
{
    Status_PAR.T51 = MAX6675_ReadTemperature(1);  // 读取热电偶 1 温度
    Status_PAR.T52 = MAX6675_ReadTemperature(2);  // 读取热电偶 2 温度
}
//****************手动模式****************
void PCSet_mode1_Control(void)
{
    Mode3_ResetEntryLatch();
    // 做基础限幅，避免手动输入直接把执行器打到异常区间。
	if(Control_PAR.Moter_RPM>8000)
	 {
		 Control_PAR.Moter_RPM=8000;
	 }
	if( Control_PAR.Pump_PWM>4000)
	{
		 Control_PAR.Pump_PWM=0;
	}

	
    // 把当前命令统一下发到点火头、油泵、电机和阀门。
    __HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_1,(float)Control_PAR.Igniter_PWM);   // 点火头 PWM
    __HAL_TIM_SET_COMPARE(&htim4,TIM_CHANNEL_2,(float)Control_PAR.Pump_PWM);      // 油泵 PWM
    //__HAL_TIM_SET_COMPARE(&htim4,TIM_CHANNEL_1,(float)Control_PAR.Moter_PWM);     // 电机 PWM
    Send_Motor_Speed(Control_PAR.Moter_RPM); // 电机转速命令
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, Control_PAR.Valve1);  // 阀门 1
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, Control_PAR.Valve2);  // 阀门 2
}

//****************启动流程****************
void PCSet_mode2_Control(void)
{
    Mode3_ResetEntryLatch();
	switch(RunID)
			{
				case 0 : Stop();break;
		         //case 1: Control_Motor();break;
			    case 1 : Pre_Heat();break;
			    case 2 : Ignition();break;
		        case 3 : Start_On();break;

			}
			
	if(Control_PAR.Moter_RPM>12000)
	 {
		 Control_PAR.Moter_RPM=12000;
	 }
	if( Control_PAR.Pump_PWM>2000)
	{
		 Control_PAR.Pump_PWM=0;
	}
	if( Control_PAR.Pump_PWM>=1600 && Control_PAR.Pump_PWM<=2000)
	{
         Control_PAR.Pump_PWM=1600;// 油泵中间段强制压回 1600
	}
	
    Control_PAR.TIME_20ms++; // 启动流程内部也沿用 20 ms 计数
    	
    __HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_1,(float)Control_PAR.Igniter_PWM);   // 点火头 PWM
    __HAL_TIM_SET_COMPARE(&htim4,TIM_CHANNEL_2,(float)Control_PAR.Pump_PWM);      // 油泵 PWM
    //__HAL_TIM_SET_COMPARE(&htim4,TIM_CHANNEL_1,(float)Control_PAR.Moter_PWM);     // 电机 PWM
    Send_Motor_Speed(Control_PAR.Moter_RPM);  // 电机转速命令
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, Control_PAR.Valve1);  // 阀门 1
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, Control_PAR.Valve2);  // 阀门 2
} 

uint8_t PreT = 16;// 预热阶段时长

uint8_t IngT = 25;// 点火阶段时长

void Pre_Heat(void) 
{  
//	Control_PAR.Valve1 = GPIO_PIN_RESET;
//	Control_PAR.Valve2 = GPIO_PIN_RESET;
	
	
    if(Counter_S <= 1) Control_PAR.Igniter_PWM = 300;    // 预热初段较小功率
    if(Counter_S > 1)    Control_PAR.Igniter_PWM = 800;	

//    if(Counter_S >= 1 && Counter_S <3)  // 旧的预热转速方案，当前未启用
//	{
//	         Control_PAR.Moter_RPM =800;
//	}
//    if(Counter_S >= 3 && Counter_S <5)  // 旧的预热转速方案，当前未启用
//	{
//	         Control_PAR.Moter_RPM =800;
//	}
//    if(Counter_S >= 5 && Counter_S <7)  // 旧的预热转速方案，当前未启用
//	{
//	         Control_PAR.Moter_RPM =800;
//	}
//	if(Status_PAR.RPM >=1500){
//	  Control_PAR.Moter_RPM =1500;
//		  }
        if(Counter_S >= PreT) RunID = 2; // 预热结束后转入点火阶段
}

void Ignition(void) // 点火阶段
{  
  if(Counter_S < PreT + 3) Control_PAR.Moter_RPM = 1000;	
  if((Counter_S >= PreT + 3 )&&( Counter_S < PreT + 7)) Control_PAR.Moter_RPM = 1500;	
	
	if(Counter_S >= PreT + 7 && Counter_S < PreT + 27 ){
		//Control_PAR.Valve1 = GPIO_PIN_SET;
		//Pump_PWM = 350;
        if ((Control_PAR.TIME_20ms / 15) % 2 == 0) { // 每 0.3 s 开一次阀门
           Control_PAR.Valve1 = GPIO_PIN_SET; // 打开阀门 1
            Control_PAR.Valve2 = GPIO_PIN_RESET;
            Control_PAR.Pump_PWM = 280;
        } else {
            Control_PAR.Valve1 = GPIO_PIN_RESET;   // 关闭阀门 1
            Control_PAR.Valve2 = GPIO_PIN_RESET;
            //Control_PAR.Pump_PWM = 0;
        }
	}
//	if(Counter_S >= PreT + 17 && Counter_S < PreT + 27 ){
//		Control_PAR.Moter_PWM = 1900;	
//		//Control_PAR.Pump_PWM = 300;
//      if ((Control_PAR.TIME_20ms / 15) % 2 == 0) { // 每 0.3 s 开一次阀门
//           Control_PAR.Valve1 = GPIO_PIN_SET; // 打开阀门 1
//			Control_PAR.Valve2 = GPIO_PIN_RESET;
//			Control_PAR.Pump_PWM = 280;
//        } else {
//            Control_PAR.Valve1 = GPIO_PIN_RESET;   // 关闭阀门 1
//			Control_PAR.Valve2 = GPIO_PIN_RESET;
//			//Control_PAR.Pump_PWM = 0;
//        }
//	}

	if(Counter_S >= PreT + 27) {
		RunID = 3; 
        Control_PAR.Pump_PWM = 340; // 进入下一阶段前给一个起始油泵值
		Control_PAR.Moter_RPM = 1800;
		
	}

}

void Start_On(void) // 启动拉升阶段
{
	
	if(Counter_S >= PreT + 27 && Counter_S < PreT + 28 ){
    Control_PAR.Valve2 = GPIO_PIN_SET;
	}
  if(Counter_S >= PreT + 27 && Counter_S < PreT + 28 ){
    Control_PAR.Valve1 = GPIO_PIN_RESET;
    Control_PAR.Igniter_PWM = 0;
	}

  if((Control_PAR.TIME_20ms %20 == 0) && ((Control_PAR.Moter_RPM >= 1800)&&Control_PAR.Moter_RPM < 2400)){  
	  Control_PAR.Moter_RPM = Control_PAR.Moter_RPM + 40;
		Control_PAR.Pump_PWM = Control_PAR.Pump_PWM + 1;
	}

  if((Control_PAR.TIME_20ms %10 == 0) && ((Control_PAR.Moter_RPM >= 2400)&&Control_PAR.Moter_RPM < 3200)){  
	  Control_PAR.Moter_RPM= Control_PAR.Moter_RPM+ 20;
		Control_PAR.Pump_PWM = Control_PAR.Pump_PWM + 1;
	}
 
 if((Control_PAR.TIME_20ms %10 == 0) && ((Control_PAR.Moter_RPM >= 3200)&&Control_PAR.Moter_RPM < 5400)){  
	  Control_PAR.Moter_RPM = Control_PAR.Moter_RPM + 20;
		Control_PAR.Pump_PWM = Control_PAR.Pump_PWM + 2;
	}

 if((Control_PAR.TIME_20ms %10 == 0) && ((Control_PAR.Moter_RPM >= 5400)&&Control_PAR.Moter_RPM < 6800)){  
	  Control_PAR.Moter_RPM = Control_PAR.Moter_RPM + 20;
		Control_PAR.Pump_PWM = Control_PAR.Pump_PWM + 4;
	}
 if(Status_PAR.RPM>13500){  
	  Control_PAR.Moter_RPM = 0;
	 Counter_S = 0;
		Run_Mode = 3;
    PID_Init(&pid, 0.02, 0.0003, 0, 5000,950000000) ;
	 
     rl_e_int  = 0.0f;
     rl_action[0] = 0.0f;
     rl_action[1] = 0.0f;
     rl_kp_base = 0.02f;
     rl_ki_base = 0.0003f;
     rl_kp_now = rl_kp_base;
     rl_ki_now = rl_ki_base;
     pid.Kp = rl_kp_base;
     pid.Ki = rl_ki_base;
	}
	
}

/* Run_Mode=3 是闭环控速阶段。
 * 前面的 Pre_Heat / Ignition / Start_On 负责把发动机拉到可控区间，
 * 到这里开始按固定策略做稳态控速。 */
/* 这个函数每 20 ms 运行一次。
 * 它先给出当前目标转速，再按固定 PI / AI_PI / MPC 三选一算出新的 Pump_PWM。 */
void PCSet_mode3_Control(void)
{
    uint8_t mode3_strategy;
    uint8_t mode3_backend_changed = 0U;
    uint8_t run_mpc0423_this_tick = 0U;

//	Control_PAR.Expected_RPM = 15000;
    /* 这里按秒数给一条分段目标转速曲线。
     * 当前 mode3 就是跟着这条曲线跑，不在这里改 MPC 算法本体。 */
	if(Counter_S < 20 ){
    Control_PAR.Expected_RPM = 15000;
	}
	if(Counter_S >= 20 && Counter_S < 40 ){
    Control_PAR.Expected_RPM = 18000;
	}
	if(Counter_S >= 40 && Counter_S < 60 ){
    Control_PAR.Expected_RPM = 18000;
	}
	if(Counter_S >= 60 && Counter_S < 80 ){
    Control_PAR.Expected_RPM = 22000;
	}
	if(Counter_S >= 80 && Counter_S < 100 ){
    Control_PAR.Expected_RPM = 25000;
	}
	if(Counter_S >= 100 && Counter_S < 120 ){
    Control_PAR.Expected_RPM = 22000;
	}
	if(Counter_S >= 120 && Counter_S < 140 ){
    Control_PAR.Expected_RPM = 25000;
	}
	if(Counter_S >= 140 && Counter_S < 160 ){
    Control_PAR.Expected_RPM = 28000;
	}
	if(Counter_S >= 160 && Counter_S < 180 ){
    Control_PAR.Expected_RPM = 32000;
	}
	if(Counter_S >= 180 && Counter_S < 200 ){
    Control_PAR.Expected_RPM = 34000;
	}
 	if(Counter_S >= 200 && Counter_S < 220){
    Control_PAR.Expected_RPM = 36000;
	}
	if(Counter_S >= 220 && Counter_S < 240 ){
    Control_PAR.Expected_RPM = 30000;
	}
	if(Counter_S >= 240 && Counter_S < 260 ){
    Control_PAR.Expected_RPM = 25000;
	}
	if(Counter_S >= 260 && Counter_S < 280 ){
    Control_PAR.Expected_RPM = 15000;
	}
//	if(Counter_S >= 320 && Counter_S < 340 ){
//    Control_PAR.Expected_RPM = 20000;
//	}
//	if(Counter_S >= 340 && Counter_S < 360 ){
//    Control_PAR.Expected_RPM = 15000;
//	}
//	if(Counter_S >= 360 && Counter_S < 380 ){
//    Control_PAR.Expected_RPM = 5000;
//	}
//	if(Counter_S >= 380 && Counter_S < 400 ){
//    Control_PAR.Expected_RPM = 5000;
//	}

// -----------------------------------------------------------------------------
    float error;   // 当前转速误差 = 目标转速 - 实际转速

//    error = (float)Control_PAR.Expected_RPM - (float)Status_PAR.RPM;
//    rl_e_int += error;
      error = (float)Control_PAR.Expected_RPM - (float)Status_PAR.RPM;

/* 旧积分状态仍然保留一个限幅，避免数值无限增长。 */
if (rl_e_int > 1500000.0f)  rl_e_int = 1500000.0f;
if (rl_e_int < -1500000.0f) rl_e_int = -1500000.0f;

    mode3_strategy = g_mode3_ctrl_strategy;
    if (mode3_strategy > MODE3_CTRL_MPC_0423) {
        mode3_strategy = MODE3_CTRL_DEFAULT;
    }

    g_mode3_ctrl_strategy_dbg = mode3_strategy;
    g_mpc_init_pulse_dbg = 0U;
    g_mode3_ref_rpm_dbg = Control_PAR.Expected_RPM;
    g_mode3_meas_rpm_dbg = Status_PAR.RPM;
    g_mpc0423_run_pulse_dbg = 0U;

    /* Initialize the selected backend on mode3 entry or strategy change. */
    if ((g_mode3_active_latched == 0U) || (g_mode3_last_strategy != mode3_strategy)) {
        g_mode3_active_latched = 1U;
        g_mode3_last_strategy = mode3_strategy;
        mode3_backend_changed = 1U;
        if (mode3_strategy == MODE3_CTRL_MPC) {
            MPC_Init(&g_mpc_state, &g_mpc_config, Status_PAR.RPM, Control_PAR.Pump_PWM);
            g_mpc_init_pulse_dbg = 1U;
        } else if (mode3_strategy == MODE3_CTRL_MPC_0423) {
            MPC0423_Init(&g_mpc0423_state, &g_mpc0423_config, Status_PAR.RPM, Control_PAR.Pump_PWM);
            g_mpc0423_decim_counter = 0U;
            g_mpc0423_hold_pwm_cmd = Control_PAR.Pump_PWM;
            g_mpc_init_pulse_dbg = 1U;
        }
    }
    /* Keep backend selection explicit and local to mode3. */
    g_mpc0423_deadzone_dbg = 0U;
    g_mpc0423_candidate_dbg = 0U;
    g_mpc0423_filtered_rpm_dbg = 0U;
    g_mpc0423_best_du_dbg = 0.0f;
    g_mpc0423_residual_dbg = 0.0f;
    g_mpc0423_decim_counter_dbg = g_mpc0423_decim_counter;
    g_mpc0423_hold_pwm_dbg = g_mpc0423_hold_pwm_cmd;

    if (mode3_strategy == MODE3_CTRL_MPC) {
        rl_action[0] = 0.0f;
        rl_action[1] = 0.0f;
        rl_kp_now = rl_kp_base;
        rl_ki_now = rl_ki_base;

        Control_PAR.Pump_PWM = MPC_Step(&g_mpc_state, &g_mpc_config, Control_PAR.Expected_RPM, Status_PAR.RPM, Control_PAR.Pump_PWM);
        g_mpc_last_pwm_dbg = Control_PAR.Pump_PWM;
        g_mpc_last_ref_dbg = Control_PAR.Expected_RPM;
        g_mpc_last_rpm_dbg = Status_PAR.RPM;
    } else if (mode3_strategy == MODE3_CTRL_MPC_0423) {
        rl_action[0] = 0.0f;
        rl_action[1] = 0.0f;
        rl_kp_now = rl_kp_base;
        rl_ki_now = rl_ki_base;
        if (mode3_backend_changed != 0U) {
            run_mpc0423_this_tick = 1U;
        } else if (g_mpc0423_decim_counter >= (MPC0423_DECIMATE_TICKS - 1U)) {
            run_mpc0423_this_tick = 1U;
        }
        if (run_mpc0423_this_tick != 0U) {
            Control_PAR.Pump_PWM = MPC0423_Step(&g_mpc0423_state, &g_mpc0423_config, Control_PAR.Expected_RPM, Status_PAR.RPM, g_mpc0423_hold_pwm_cmd);
            g_mpc0423_hold_pwm_cmd = Control_PAR.Pump_PWM;
            g_mpc0423_decim_counter = 0U;
            g_mpc0423_run_pulse_dbg = 1U;
            MPC0423_GetDebug(&g_mpc0423_state, &g_mpc0423_debug);
            g_mpc_last_pwm_dbg = Control_PAR.Pump_PWM;
            g_mpc_last_ref_dbg = Control_PAR.Expected_RPM;
            g_mpc_last_rpm_dbg = Status_PAR.RPM;
            g_mpc0423_deadzone_dbg = g_mpc0423_debug.deadzone_active;
            g_mpc0423_candidate_dbg = g_mpc0423_debug.selected_candidate;
            g_mpc0423_filtered_rpm_dbg = (uint16_t)(g_mpc0423_debug.filtered_rpm + 0.5f);
            g_mpc0423_best_du_dbg = g_mpc0423_debug.best_du;
            g_mpc0423_residual_dbg = g_mpc0423_debug.residual_now;
        } else {
            Control_PAR.Pump_PWM = g_mpc0423_hold_pwm_cmd;
            if (g_mpc0423_decim_counter < (MPC0423_DECIMATE_TICKS - 1U)) {
                g_mpc0423_decim_counter++;
            }
        }
        g_mpc0423_decim_counter_dbg = g_mpc0423_decim_counter;
        g_mpc0423_hold_pwm_dbg = g_mpc0423_hold_pwm_cmd;
    } else {
        if (mode3_strategy == MODE3_CTRL_AI_PI) {
            /* AI_PI 路径固定启用 AI 调参，不再在内部退回固定 PI。 */
            rl_state[0] = (float)Status_PAR.RPM / RPM_SCALE;
            rl_state[1] = error / ERR_SCALE;

            if (rl_state[0] > 5.0f) rl_state[0] = 5.0f;
            if (rl_state[0] < -5.0f) rl_state[0] = -5.0f;
            if (rl_state[1] > 5.0f) rl_state[1] = 5.0f;
            if (rl_state[1] < -5.0f) rl_state[1] = -5.0f;

            STM32CubeAI_Studio_SetInput(rl_state);
            STM32CubeAI_Studio_AI_Process();
            STM32CubeAI_Studio_GetOutput(rl_action);

            if (!(rl_action[0] == rl_action[0])) rl_action[0] = 0.0f;
            if (!(rl_action[1] == rl_action[1])) rl_action[1] = 0.0f;

            if (rl_action[0] > 1.0f)  rl_action[0] = 1.0f;
            if (rl_action[0] < -1.0f) rl_action[0] = -1.0f;

            if (rl_action[1] > 1.0f)  rl_action[1] = 1.0f;
            if (rl_action[1] < -1.0f) rl_action[1] = -1.0f;

            rl_kp_now = 0.02f   + 0.02f   * rl_action[0];
            rl_ki_now = 0.0003f + 0.0010f * rl_action[1];

            if (rl_kp_now < 0.002f)   rl_kp_now = 0.002f;
            if (rl_kp_now > 0.10f)    rl_kp_now = 0.10f;
            if (rl_ki_now < 0.00001f) rl_ki_now = 0.00001f;
            if (rl_ki_now > 0.003f)   rl_ki_now = 0.003f;
        } else {
            rl_action[0] = 0.0f;
            rl_action[1] = 0.0f;
            rl_kp_now = rl_kp_base;
            rl_ki_now = rl_ki_base;
        }

        pid.Kp = rl_kp_now;
        pid.Ki = rl_ki_now;
        Control_PAR.Pump_PWM = PID_Incremental_Calc(&pid, Control_PAR.Expected_RPM, Status_PAR.RPM);  // 增量式 PI
        //Control_PAR.Pump_PWM = PID_A_Incremental_Calc(&engine_pid, Control_PAR.Expected_RPM, Status_PAR.RPM); // 旧 PID 路径
        g_mpc_last_pwm_dbg = 0U;
        g_mpc_last_ref_dbg = 0U;
        g_mpc_last_rpm_dbg = 0U;
    }
	
	if( Control_PAR.Pump_PWM > 3200) 
	{
         Control_PAR.Pump_PWM = 3200; // 最终输出统一再限一次上限
	}
    g_mode3_pump_pwm_dbg = Control_PAR.Pump_PWM;
//	if( Control_PAR.Pump_PWM >= 1500 && Control_PAR.Pump_PWM <= 1800)
//	{
//       Control_PAR.Pump_PWM = 1500; // 旧的油泵限幅方案，当前未启用
//	}
		
    __HAL_TIM_SET_COMPARE(&htim4,TIM_CHANNEL_2,(float)Control_PAR.Pump_PWM);      // 统一下发油泵 PWM

} 


//****************降速阶段****************
void Cool(void){	

	if(Status_PAR.RPM >=40000){
    Control_PAR.Expected_RPM = 39000;}
	if(Status_PAR.RPM >=35000&& Status_PAR.RPM <40000){
   Control_PAR.Expected_RPM = 34000;
	}
	if(Status_PAR.RPM >=30000&& Status_PAR.RPM <35000){
    Control_PAR.Expected_RPM = 29000;
	}
	if(Status_PAR.RPM >=25000&& Status_PAR.RPM <30000){
    Control_PAR.Expected_RPM = 24000;
	}
	if(Status_PAR.RPM >=20000&& Status_PAR.RPM <25000 ){
    Control_PAR.Pump_PWM = 19000;
	}
	if(Status_PAR.RPM <20000){
    Control_PAR.Pump_PWM = 15000;
	}
//	if(Counter_S >= 100 && Counter_S < 120 ){
//    Control_PAR.Expected_RPM = 5000;
//	}
//	if(Counter_S >= 120 && Counter_S < 140 ){
//    Control_PAR.Expected_RPM = 5000;
//	}
    Control_PAR.Pump_PWM = PID_Incremental_Calc(&pid, Control_PAR.Expected_RPM, Status_PAR.RPM);  // 增量式 PI
	__HAL_TIM_SET_COMPARE(&htim4,TIM_CHANNEL_2,(float)Control_PAR.Pump_PWM);      // 油泵 PWM
}

//****************按目标转速运行****************
void operate_expect(void ){
    if(Counter_S <=1){
		Control_PAR.Pump_PWM =Status_PAR.Pump_PWM;}
	else{
	    Control_PAR.Pump_PWM = PID_Incremental_Calc(&pid, Control_PAR.Expected_RPM, Status_PAR.RPM);
        //Control_PAR.Pump_PWM = PID_A_Incremental_Calc(&engine_pid, Control_PAR.Expected_RPM, Status_PAR.RPM); // 旧 PID 路径
	}
       __HAL_TIM_SET_COMPARE(&htim4,TIM_CHANNEL_2,(float)Control_PAR.Pump_PWM);      // 油泵 PWM
}
//****************按给定油泵输出****************
void operate_PumpPwm(void ){
       __HAL_TIM_SET_COMPARE(&htim4,TIM_CHANNEL_2,(float)Control_PAR.Pump_PWM);      // 油泵 PWM
}
//****************冷却阶段****************
void calm(){
     
    if(Counter_S <=80 ){
	   Control_PAR.Moter_PWM = 3000;
		
	}
    if(Counter_S >80 && Counter_S <=120){
	   Control_PAR.Moter_PWM = 0;
	}
	if(Counter_S > 120){
	   if(Status_PAR.T52 <= 120 &&Status_PAR.T51 <= 120){
	       Control_PAR.Moter_PWM = 0;
		   Run_Mode =255;
	   }
	   else{Counter_S=0;}
	}
	Send_Motor_Speed(Control_PAR.Moter_RPM); // 电机转速命令
	//__HAL_TIM_SET_COMPARE(&htim4,TIM_CHANNEL_1,(float)Control_PAR.Moter_PWM);     // 电机 PWM
}
//****************停机阶段****************
void Stop(void){	
	Control_PAR.Valve1 = GPIO_PIN_RESET;
	Control_PAR.Valve2 = GPIO_PIN_RESET;
	Control_PAR.Igniter_PWM = 0;
	Control_PAR.Pump_PWM = 0;
	Control_PAR.Moter_RPM = 0;
	Control_PAR.Expected_RPM = 0;
	Control_PAR.Moter_PWM = 0;
	__HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_1,(float)Control_PAR.Igniter_PWM);   // 点火头 PWM
	__HAL_TIM_SET_COMPARE(&htim4,TIM_CHANNEL_2,(float)Control_PAR.Pump_PWM);      // 油泵 PWM
	//__HAL_TIM_SET_COMPARE(&htim4,TIM_CHANNEL_1,(float)Control_PAR.Moter_PWM);     // 电机 PWM
	Send_Motor_Speed(Control_PAR.Moter_RPM);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, Control_PAR.Valve1);  // 阀门 1
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, Control_PAR.Valve2);  // 阀门 2
}


