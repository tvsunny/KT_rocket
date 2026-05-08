#include "pid.h"
#include "Data.h"
extern Parameter  Status_PAR;

// 初始化 PID 控制器
void PID_Init(PID *pid, float Kp, float Ki, float Kd, float output_max,float Error_int_max) {
    pid->Kp = Kp;                  // 设置比例系数
    pid->Ki = Ki;                  // 设置积分系数
    pid->Kd = Kd;                  // 设置微分系数

    pid->PrevError = 0.0f;         // 初始化上上次误差值为0
    pid->LastError = 0.0f;         // 初始化上次误差值为0
    pid->Error = 0.0f;             // 初始化当前误差值为0
    pid->output = 0.0f;            // 初始化输出值为0
		pid->Error_int=800.0f/Ki;
    pid->output_max = output_max;  // 设置输出值的最大限幅
		pid->Error_int_max=Error_int_max;
}

// 使用位置式 PI 计算当前控制输出
uint16_t PID_Incremental_Calc(PID *pid, float Target_val, float Actual_val) {
    // 计算当前误差
    pid->Error = Target_val - Actual_val;
		pid->Error_int+=pid->Error;

		if (pid->Error_int > pid->Error_int_max) {        
        pid->Error_int = pid->Error_int_max;  // 超出最大值时，限制为最大值
    }
    if (pid->Error_int < -pid->Error_int_max) {
        pid->Error_int = -pid->Error_int_max;
    }
    // 按位置式 PI 公式计算输出
    pid->output = pid->Kp * pid->Error +pid->Ki * pid->Error_int;

    if (pid->output < 0.0f) {
        pid->output = 0.0f;
    }
                   
    // 步长限幅
    if (pid->output > Status_PAR.Pump_PWM + 5) {        
        pid->output = Status_PAR.Pump_PWM + 5;  // 超出最大值时，步长限制为5,控制周期0.02s
    }
//    // 更新误差值，用于下一次迭代
//    pid->PrevError = pid->LastError;  // 保存上次误差值到上上次误差
//    pid->LastError = pid->Error;     // 保存当前误差值到上次误差

    // 限制输出值在最大范围内，防止输出过大或过小
    if (pid->output > pid->output_max) {        
        pid->output = pid->output_max;  // 超出最大值时，限制为最大值
    }
    if (pid->output < 0.0f) {
        pid->output = 0.0f;
    }
    // 按位置式 PI 公式计算输出
    return pid->output;
}
