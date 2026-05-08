#include "usart.h"
#include "stm32f4xx_hal.h"  // 根据你的 STM32 系列选择正确的头文件
#include "timer.h" 
#include <string.h> // 确保包含了这个头文件
#include <stdarg.h>
#include <stdio.h>
#include <pid.h>
#include <run.h>
//主要实现了基于 STM32 的 USART（串口通信）功能，涉及 Modbus 通信协议，用于控制和监测电机等外部设备的运行状态。

//串口相关
extern UART_HandleTypeDef huart1;  // 确保此句与主程序中的 UART 初始化一致
extern UART_HandleTypeDef huart2;  // 确保此句与主程序中的 UART 初始化一致
extern UART_HandleTypeDef huart3;  // 确保此句与主程序中的 UART 初始化一致
extern Parameter  Status_PAR;      //设备状态参数
extern SetParameter Control_PAR;    //设备控制参数
extern uint8_t Run_Mode;            //运行模式
extern uint8_t RunID;                 //运行状态标志
extern volatile uint32_t Counter_S; // 时间轴
extern PID pid;
uint8_t TX_DATA[30];          // 定义发送全局 TX_DATA 数组    发送数据缓存区
uint8_t RX_DATA[4];          // 定义接收全局 RX_DATA 数组     接收数据缓存区

uint8_t Modbus_Recive[8];  // 定义 USART2 的接收数据缓冲区     USART2 Modbus 接收数据缓冲区
uint8_t Modbus_Send[8];    // 包含 8 字节                       USART2 Modbus 发送数据缓冲区
    
static uint8_t rx_idx ;
//static uint8_t  rx_buffer[32];
//static uint8_t  rx_flag = 0;
static uint8_t rx_byte;
static uint8_t byte_cnt;        // 收到的字节计数：0 或 1
static uint8_t buf[2];          // 临时存放两字节



void SendToPC(Parameter SendDate) {
    //将SendDate中的参数按照固定格式发送给计算机 
	
	uint16_t kp_tx = (uint16_t)(SendDate.Kp_AI * 10000.0f); 
    uint16_t ki_tx = (uint16_t)(SendDate.Ki_AI * 1000000.0f);
	
		// 构建发送数据
    TX_DATA[0] = 0x02;                               // 开始字节
	  TX_DATA[1] = (SendDate.TIME_100ms >> 8) & 0xFF;  // TIME 的高字节    将 SendDate.TIME_100ms 变量拆分
    TX_DATA[2] = SendDate.TIME_100ms & 0xFF;         // TIME 的低字节      为两个字节（高字节和低字节），然后存入 TX_DATA 数组。
    
//	TX_DATA[3] = (SendDate.Test_Time_ms >> 24) & 0xFF;
//    TX_DATA[4] = (SendDate.Test_Time_ms >> 16) & 0xFF;
//    TX_DATA[5] = (SendDate.Test_Time_ms >> 8)  & 0xFF;
//    TX_DATA[6] =  SendDate.Test_Time_ms        & 0xFF;

	
	TX_DATA[3] = (SendDate.RPM >> 8) & 0xFF;   // RPM 的高字节             &0xFF用于保留低8位，先移8位可保留高字节
    TX_DATA[4] = SendDate.RPM & 0xFF;          // RPM 的低字节
    TX_DATA[5] = SendDate.T51 >> 8;            // T51 温度高字节
    TX_DATA[6] = SendDate.T51 & 0xFF;          // T51 温度低字节
    TX_DATA[7] = SendDate.T52 >> 8;            // T52 温度高字节
    TX_DATA[8] = SendDate.T52 & 0xFF;          // T52 温度低字节
		TX_DATA[9] = SendDate.Moter_speed >> 8;    // 发送电机转速高字节
    TX_DATA[10] = SendDate.Moter_speed & 0xFF; // 发送电机转速低字节
		TX_DATA[11] = SendDate.Trust >> 8;         // 发送推力高字节
    TX_DATA[12] = SendDate.Trust & 0xFF;       // 发送推力低字节
    TX_DATA[13] = SendDate.FuelFlow >> 8;      // 发送流量高字节
    TX_DATA[14] = SendDate.FuelFlow & 0xFF;    // 发送流量低字节
	  TX_DATA[15] = SendDate.Moter_PWM >> 8;     // 发送电机PWM高字节
    TX_DATA[16] = SendDate.Moter_PWM & 0xFF;   // 发送电机PWM低字节
	  TX_DATA[17] = SendDate.Pump_PWM >> 8;      // 发送油泵PWM高字节
    TX_DATA[18] = SendDate.Pump_PWM & 0xFF;    // 发送油泵PWM低字节
		TX_DATA[19] = SendDate.Igniter_PWM >> 8;   // 发送点火头PWM高字节
    TX_DATA[20] = SendDate.Igniter_PWM & 0xFF; // 发送点火头PWM低字节
		TX_DATA[21] = SendDate.Valve1;             // 发送阀1状态 1为开 0为关
    TX_DATA[22] = SendDate.Valve2;             // 发送阀2状态 1为开 0为关
	    TX_DATA[23] = SendDate.Expected_RPM >> 8;             
    TX_DATA[24] = SendDate.Expected_RPM & 0xFF;
	
	TX_DATA[25] = kp_tx >> 8;
    TX_DATA[26] = kp_tx & 0xFF;
    TX_DATA[27] = ki_tx >> 8;
    TX_DATA[28] = ki_tx & 0xFF;

		TX_DATA[29] = 0xEE;                        // 结束字节

    // 使用 DMA 发送数据
    if (huart1.gState == HAL_UART_STATE_READY)
       {
    HAL_UART_Transmit_DMA(&huart1, TX_DATA, sizeof(TX_DATA));
         }    //DMA不会阻塞 CPU，适合大数据量传输。

}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart){   //串口接收回调RxCpltCallback

          if (huart->Instance == USART1) 
		{
			if (RX_DATA[0] == 0x64) // 模式转换
			{
			    switch (RX_DATA[1])
					{
						case 0x01 : Run_Mode = 1;TestTime_Start();break; //手动模式
				    case 0x02 : Run_Mode = 2;RunID = 1; Control_PAR.TIME_20ms = 0; Counter_S = 0;break;  //复位计时
				    case 0x03 : Run_Mode = 3;break;
						case 0x04 : {Run_Mode = 4;
							Counter_S = 0;
							break;
						}
						case 0xEE : Run_Mode = 255;break;
					}	
			}
             if(RX_DATA[0] == 0x67){
			
				switch(RX_DATA[1])
				{
				    case 0x01:{
						//用于调整expect_rpm
					    Run_Mode =5;
				        Counter_S = 0;
				        Control_PAR.Expected_RPM = (RX_DATA[2] << 8) | RX_DATA[3];
						break ;
					}
					case 0x02:{
						//冷却
						Counter_S = 0;
			            Run_Mode = 6;
						break ;
					}
					case 0x03:{
					     //控制油泵
						Control_PAR.Pump_PWM = (RX_DATA[2] << 8) | RX_DATA[3];
								           // 提取高字节和低字节
						Run_Mode = 7;
						break;
					}
				}
			}
			if(RX_DATA[0] == 0x64 && RX_DATA[1] == 0xEE){
			//急停用
				Run_Mode = 255;
			}
				
			if (RX_DATA[0] == 0x65 && Run_Mode == 1) // 手动模式指令
			{
					switch (RX_DATA[1])
					{
							case 0x01: {
								               //将两个 8 位数据合并成一个 16 位整数，先左移8位，按位或“|”运算。  
													Control_PAR.Igniter_PWM = (RX_DATA[2] << 8) | RX_DATA[3]; 
								          break;  // 提取高字节和低字节
												}//点火头

							case 0x02: {
													Control_PAR.Pump_PWM = (RX_DATA[2] << 8) | RX_DATA[3];
								          break; // 提取高字节和低字节
											  	}//油泵

							case 0x03: {
													if (RX_DATA[2] == 0x00){
													Control_PAR.Valve1 = GPIO_PIN_RESET; // 输出低电平
													   
													}
													else{
													Control_PAR.Valve1 = GPIO_PIN_SET; // 输出高电平
//													    Counter_S = 0;
//														Run_Mode = 6;
													}
													break;
												}//电磁阀1

							case 0x04: {
													if (RX_DATA[2] == 0x00){
													Control_PAR.Valve2 = GPIO_PIN_RESET; // 输出低电平
													}
													else{
													Control_PAR.Valve2 = GPIO_PIN_SET; // 输出高电平
													}
													break;
												}//电磁阀2   

							case 0x05: {
													Control_PAR.Moter_RPM = (RX_DATA[2] << 8) | RX_DATA[3];// 提取高字节和低字节
								          break;
												 }//启动电机

							default: break;
					}
			}
			if (RX_DATA[0] == 0x66 && Run_Mode == 2) // 启动模式功能指令
			{
				 switch (RX_DATA[1])
				  {
							case 0x00:if (RunID < 3) RunID = RunID + 1 ;break;
							case 0x01: RunID = 1;break; // 预热
					    case 0x02: RunID = 2; break;// 点火
					    case 0x03: RunID = 3; break;// 爬升
				  }
			}
//						if (RX_DATA[0] == 0x66 && Run_Mode == 2) // 启动模式功能指令
//			{
//				 switch (RX_DATA[1])
//				  {
//					    case 0x01: RunID = 1; Control_PAR.TIME_20ms = 0; Counter_S = 0;//点火头预热
//					    case 0x02: RunID = 3; //点火头预热
//				  }
//				
//			}
			// 重新启动DMA接收                             
			HAL_UART_Receive_DMA(&huart1, RX_DATA, sizeof(RX_DATA));            //在 STM32 的 DMA模式下，串口接收数据不会自动循环，当 DMA 缓冲区收到指定长度的数据后，DMA 传输就会停止。如果你不手动重新启动接收，UART 将不会继续接收新数据。                                           
	  }
//       if (huart->Instance == USART3) {
//        buf[byte_cnt++]   = rx_byte;
//        SendToPC(Status_PAR);
//        if (byte_cnt >= 2) {
//            // 两字节齐了，组装频率并设置方波
//            uint16_t freq = ((uint16_t)buf[0] << 8) | buf[1];
//            char dbg[32];
//            int len = sprintf(dbg, "DBG_FREQ=%u\r\n", freq);
//            HAL_UART_Transmit(&huart3, (uint8_t*)dbg, len, HAL_MAX_DELAY);
//			set_square_wave(freq);
//            
//            // 可选：回回头给上位机回个 ACK
//            uint8_t ack[1] = { 0xAA };
//            HAL_UART_Transmit(&huart3, ack, 1, HAL_MAX_DELAY);

//            byte_cnt = 0;
//        }
//        // 继续接收下一个字节
//        HAL_UART_Receive_IT(&huart3, &rx_byte, 1);
//    }

}

// 计算 Modbus CRC16 的函数
uint16_t Modbus_CRC16(uint8_t *buf, uint16_t len)
{
    //计算 Modbus 协议的 CRC16 校验码，用于数据完整性验证。
	
	uint16_t crc = 0xFFFF;     //初始值
    for (uint16_t pos = 0; pos < len; pos++) {     //遍历数据数组
		
        crc ^= (uint16_t)buf[pos];    // 先与当前的字节进行异或运算
        for (int i = 8; i != 0; i--) { // 处理8位数据
            if ((crc & 0x0001) != 0) { // 检查最低位   &按位与运算，1&1=1 其他为0
                crc >>= 1;             // 右移一位
                crc ^= 0xA001;         // 低位是 1，需要异或多项式 0xA001
            } else {
                crc >>= 1;             // 低位是 0，直接右移
            }
        }
    }
    return crc;   // 返回 16 位 CRC 校验值
}

void Send_Motor_Speed(uint16_t speed)   //向 Modbus 设备（电机控制器） 发送目标转速值。
{
    // 1. 设置 Modbus 帧内容
    Modbus_Send[0] = 0x01;             // 从站地址
    Modbus_Send[1] = 0x06;             // 功能码：写单个寄存器
    Modbus_Send[2] = 0x60;             // 寄存器地址高字节
    Modbus_Send[3] = 0x00;             // 寄存器地址低字节
    Modbus_Send[4] = (speed >> 8) & 0xFF;  // 转速值高字节
    Modbus_Send[5] = speed & 0xFF;     // 转速值低字节

    // 2. 计算 Modbus CRC16 校验码
    uint16_t crc = Modbus_CRC16(Modbus_Send, 6);  // 计算前 6 字节的 CRC

    // 3. 将 CRC 结果填入数据帧
    Modbus_Send[6] = crc & 0xFF;        // CRC 低字节
    Modbus_Send[7] = (crc >> 8) & 0xFF; // CRC 高字节

    // 4. 进入发送模式（设置 GPIO 为高电平）     
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_1, GPIO_PIN_SET);  // 进入发送模式    需要手动切换收发模式，因为不能同时进行

    // 5. 发送 Modbus 帧，通过 UART2 发送
    HAL_UART_Transmit(&huart2, Modbus_Send, sizeof(Modbus_Send),HAL_MAX_DELAY);

    // 6. 进入接收模式（设置 GPIO 为低电平）
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_1, GPIO_PIN_RESET);  // 进入接收模式
}


void reset_rx_index(void) {
    rx_idx = 0;
}
void set_square_wave(uint32_t freq_hz)
{
    uint32_t timer_clk = HAL_RCC_GetPCLK1Freq();
    if ((RCC->CFGR & RCC_CFGR_PPRE1) != 0) timer_clk *= 2;

    uint32_t prescaler = (timer_clk / 1000000) - 1;
    uint32_t cnt_clk = timer_clk / (prescaler + 1);
    uint32_t arr = (cnt_clk / (2 * freq_hz)) - 1; 
    __HAL_TIM_SET_PRESCALER(&htim8, prescaler);
    __HAL_TIM_SET_AUTORELOAD(&htim8, arr);
    __HAL_TIM_SET_COMPARE(&htim8, TIM_CHANNEL_1, arr);
    HAL_TIM_GenerateEvent(&htim8, TIM_EVENTSOURCE_UPDATE);
    HAL_TIM_OC_Start(&htim8, TIM_CHANNEL_1);
}
void trim_cmd(char *cmd)
{
    int len = strlen(cmd);
    while (len > 0) {
        char c = cmd[len - 1];
        if (c == '\r' || c == '\n' || c == ' ' || c == '\t') {
            cmd[len - 1] = '\0';
            len--;
        } else {
            break;
        }
    }
}
void process_command(char *cmd)
{
    unsigned long freq = 0;
	trim_cmd(cmd);
    if (sscanf(cmd, "FREQ %lu", &freq) == 1 && freq > 0 && freq <= 500000) {
        char msg[64];
        sprintf(msg, "Setting frequency to %lu Hz\r\n", freq);
        HAL_UART_Transmit(&huart1, (uint8_t*)msg, strlen(msg), HAL_MAX_DELAY);
        set_square_wave(freq);
    }
    else { 
        char *msg = "Invalid command. Use: FREQ <1..500000>\r\n";
        HAL_UART_Transmit(&huart1, (uint8_t*)msg, strlen(msg), HAL_MAX_DELAY);
    }
}
