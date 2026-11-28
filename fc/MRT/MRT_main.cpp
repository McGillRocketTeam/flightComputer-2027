#include "MRT_main.h"

#include "cmsis_os.h"

// Called on Telemetry thread
void MRT_main() {
    

    HAL_Delay(2000);

    gps.init();


    while(1){
        if (!gps.isInitialized()) {
            gps.init();
            continue;
        }
        gps.poll();

        bool gps_hasfix = gps.hasFix();
        GPSPosition pos = gps.getPosition();
        if (gps_hasfix) {
            printf("GPS has fix, lat: %f, long: %f\n", pos.latitude, pos.longitude);
        } else {
            printf("GPS does not have fix\n");
        }

        HAL_Delay(100);
    }
};

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
  if (huart->Instance == USART6) {
    gps.parseDMABuf();
  }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart){
    if(huart->Instance == USART6){
        gps.parseDMABuf();
    }
}