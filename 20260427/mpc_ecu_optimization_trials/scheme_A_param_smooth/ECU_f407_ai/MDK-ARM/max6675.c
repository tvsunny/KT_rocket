#include "max6675.h"
#include <string.h>
#include <stdio.h>

#define MAX6675_CS1_GPIO GPIOB
#define MAX6675_CS1_PIN  GPIO_PIN_0
#define MAX6675_CS2_GPIO GPIOB
#define MAX6675_CS2_PIN  GPIO_PIN_1

#define MAX6675_CS1_LOW()   HAL_GPIO_WritePin(MAX6675_CS1_GPIO, MAX6675_CS1_PIN, GPIO_PIN_RESET)
#define MAX6675_CS1_HIGH()  HAL_GPIO_WritePin(MAX6675_CS1_GPIO, MAX6675_CS1_PIN, GPIO_PIN_SET)
#define MAX6675_CS2_LOW()   HAL_GPIO_WritePin(MAX6675_CS2_GPIO, MAX6675_CS2_PIN, GPIO_PIN_RESET)
#define MAX6675_CS2_HIGH()  HAL_GPIO_WritePin(MAX6675_CS2_GPIO, MAX6675_CS2_PIN, GPIO_PIN_SET)


extern SPI_HandleTypeDef hspi1;  // 声明外部 SPI 句柄
extern UART_HandleTypeDef huart1; // 声明外部 UART 句柄


// 读取一个字节的 SPI 数据
static uint8_t MAX6675_ReadByte(void)
{
    uint8_t data = 0xFF;
    uint8_t receivedData = 0;
    HAL_SPI_TransmitReceive(&hspi1, &data, &receivedData, 1, HAL_MAX_DELAY);
    return receivedData;
}


// 读取 MAX6675 温度
float MAX6675_ReadTemperature(uint8_t sensor)
{
    if (sensor == 1)
    {
        MAX6675_CS1_LOW();  // 拉低 CS1 片选
    }
    else if (sensor == 2)
    {
        MAX6675_CS2_LOW();  // 拉低 CS2 片选
    }

    uint8_t byte1 = MAX6675_ReadByte();  // 读取第一个字节
    uint8_t byte2 = MAX6675_ReadByte();  // 读取第二个字节

    if (sensor == 1)
    {
        MAX6675_CS1_HIGH();  // 拉高 CS1 片选
    }
    else if (sensor == 2)
    {
        MAX6675_CS2_HIGH();  // 拉高 CS2 片选
    }

    uint16_t rawData = (byte1 << 8) | byte2;  // 组合两个字节为原始数据
    //uint8_t flag = rawData & 0x04;  // 提取第 3 位，保存热电偶的连接状态
    uint16_t t = rawData >> 3;  // 右移 3 位，获取温度数据
    //float temperature = t * 0.25;  // 将温度值转换为实际温度（每个单位对应 0.25°C）

    //return temperature;  // 返回读取的温度值
    return t;  // 返回读取的温度值
}

// 初始化函数
void MAX6675_Init(void)
{
    // 初始化两个传感器（如果需要）
}
