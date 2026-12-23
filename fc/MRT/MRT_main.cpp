#include "MRT_main.h"
#include "cmsis_os.h"

// Called on Telemetry thread
void MRT_main() {
    osDelay(2000);

    gps.init();
    setup_IMU();

    while (1) {
        int16_t current_mA = 0;
        uint16_t bus_voltage = 0;

        currentSensor.read_current(current_mA);
        currentSensor.read_bus_voltage(bus_voltage);

        printf("INA Status: %d | ", currentSensor.status());
        printf("Readings: %d mA, %d mV \n", current_mA, bus_voltage);

        if (!gps.isInitialized()) {
            gps.init();
            osDelay(500);
            continue;
        }

        gps.poll();

        if (!gps.isConnected()) {
            printf("[GPS] Disconnected or unresponsive\r\n");
        } else if (gps.hasFix()) {
            GPSPosition pos = gps.getPosition();
            printf("[GPS] Fix 3D -> Lat: %f, Lon: %f, Alt: %.1fm\r\n",
                   pos.latitude, pos.longitude, pos.altitude);
        } else {
            printf("[GPS] Connected, no lock.\r\n");
        }

        osDelay(100);
    }
};

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART6) { gps.parseDMABuf(); }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART6) { gps.uartErrorReset(); }
}
