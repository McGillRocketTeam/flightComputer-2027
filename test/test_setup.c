#include "test_setup.h"
#include "stm32f4xx_hal.h"

extern UART_HandleTypeDef huart4;
void SystemClock_Config(void);
void MX_UART4_Init(void);

void test_fc_init(void) {
    HAL_Init();
    SystemClock_Config();
    MX_UART4_Init();
    HAL_Delay(2000);        // let the host attach to the serial port
}