#include "MRT_main.h"

#include "cmsis_os.h"

// Called on Telemetry thread
void MRT_main() {
    setup_IMU();

    HAL_Delay(2000);

    while(1){
        int16_t current_mA = 0;
        uint16_t bus_voltage = 0;

        currentSensor.read_current(current_mA);
        currentSensor.read_bus_voltage(bus_voltage);


        printf("INA Status: %d | ", currentSensor.status());
        printf("Readings: %d mA, %d mV \n", current_mA, bus_voltage);
    }
};