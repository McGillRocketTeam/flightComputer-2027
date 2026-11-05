#include "unity_config.h"
#include "stm32f4xx_hal.h"

extern UART_HandleTypeDef huart4;
void MX_UART4_Init(void);

void unityOutputStart()
{
    MX_UART4_Init();
}

void unityOutputChar(char c)
{
  HAL_UART_Transmit(&huart4, (uint8_t *)(&c), 1, 1000);
}

void unityOutputFlush() {
    while (__HAL_UART_GET_FLAG(&huart4, UART_FLAG_TC) == RESET) {}
}

void unityOutputComplete()
{
    unityOutputFlush();
}