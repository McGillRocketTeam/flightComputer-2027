/* 
 * CurrentSensor.cpp
 * 
 * Created on: Dec 06, 2026
 *     Author: Michael Zhou
 *     Refactoring from MRT_INA219.c code in FC 2026
 */

#include "sensors/Sensor.h"
#include "sensors/CurrentSensor.h"
#include "util/helpers.h"

CurrentSensor::CurrentSensor(I2C_HandleTypeDef* ina219_i2c, uint8_t Address
                            ) : ina219_i2c(ina219_i2c),
                                calibration_value(0),
                                current_divider_mA(0),
                                power_multiplier_mW(0),
                                Address(Address),
                                is_initialized(false)
    {} // initialization is done in init()

void CurrentSensor::init() {
    if (is_initialized) {
        printf("Initializing current sensor: FAILED. SENSOR ALREADY INITIALIZED.");
    }

    uint8_t is_ready = HAL_I2C_IsDeviceReady(ina219_i2c, (Address << 1), 3, 2);
    if (is_ready == HAL_OK) {
        reset();
        set_calibration_16V_400mA(); // initialize to this config
    } else {
        printf("Initializing current sensor: FAILED. SENSOR IS NOT READY.");
// some kind of error code????????????????
    }
}

ErrorCode CurrentSensor::status() {
// what to implement????
}

bool CurrentSensor::isInitialized() {
    return is_initialized;
}

void CurrentSensor::poll() {
// to be implemented
    if (!is_initialized) {SENSOR_NOT_INITIALIZED} ?????????

// need to know the units for proper conversion before print
}

uint16_t CurrentSensor::read16(uint16_t register_addr) {
    uint8_t value[2]; // [MSB, LSB]
    HAL_I2C_Mem_Read(ina219_i2c, (Address<<1), register_addr, 1, value, 2, 1000);
    return static_cast<uint16_t>(value[0] << 8 | value[1]);
}

void CurrentSensor::write16(uint16_t register_addr, uint16_t value) {
    uint8_t data[2]; // [MSB, LSB]
    data[0] = (value >> 8 ) & 0xff;
    data[1] = (value >> 0 ) & 0xff; 
    HAL_I2C_Mem_Write(ina219_i2c, (Address<<1), register_addr, 1, data, 2, 1000);
}

void CurrentSensor::set_config(uint16_t config) {
    write16(INA219_REG_CONFIG, config);
}

void CurrentSensor::set_calibration(uint16_t calibration_value) {
    write16(INA219_REG_CALIBRATION, calibration_value);
}

uint16_t CurrentSensor::read_bus_voltage() {
    uint16_t result = read16(INA219_REG_BUSVOLTAGE);
    return (result >> 3) * 4;
}

uint16_t CurrentSensor::read_shunt_voltage() {
    return read16(INA219_REG_SHUNTVOLTAGE) * 0.01;
}

int16_t CurrentSensor::read_current_raw() {
    return read16(INA219_REG_CURRENT);
}

int16_t CurrentSensor::read_current() {
    return read_current_raw() / current_divider_mA;
}

uint16_t CurrentSensor::get_config() {
    return read16(INA219_REG_CONFIG);
}

void CurrentSensor::reset() {
    write16(INA219_REG_CONFIG, INA219_CONFIG_RESET);
    HAL_Delay(1);
}

void CurrentSensor::set_calibration_32V_2A() {
    calibration_value = 4096;
	current_divider_mA = 10; // Current LSB = 100uA per bit (1000/100 = 10)
	power_multiplier_mW = 2; // Power LSB = 1mW per bit (2/1)
    set_calibration(calibration_value);
    
    uint16_t config = INA219_CONFIG_BVOLTAGERANGE_32V |
                      INA219_CONFIG_GAIN_8_320MV |
                      INA219_CONFIG_BADCRES_12BIT |
                      INA219_CONFIG_SADCRES_12BIT_1S_532US |
                      INA219_CONFIG_MODE_SANDBVOLT_CONTINUOUS;	
	set_config(config);
}

void CurrentSensor::set_calibration_32V_1A() {
    calibration_value = 10240;
	current_divider_mA = 25;    // Current LSB = 40uA per bit (1000/40 = 25)
	power_multiplier_mW = 0.8f; // Power LSB = 800uW per bit
    set_calibration(calibration_value);

    uint16_t config = INA219_CONFIG_BVOLTAGERANGE_32V |
	                  INA219_CONFIG_GAIN_8_320MV |
                      INA219_CONFIG_BADCRES_12BIT |
	                  INA219_CONFIG_SADCRES_12BIT_1S_532US |
	                  INA219_CONFIG_MODE_SANDBVOLT_CONTINUOUS;
    set_config(config);
}

void CurrentSensor::set_calibration_16V_400mA() {
	calibration_value = 40960;
	current_divider_mA = 10;    // Current LSB = 50uA per bit (1000/50 = 20)
	power_multiplier_mW = 1.0f; // Power LSB = 1mW per bit

   	uint16_t config = INA219_CONFIG_BVOLTAGERANGE_16V |
	                  INA219_CONFIG_GAIN_1_40MV |
                      INA219_CONFIG_BADCRES_12BIT |
	                  INA219_CONFIG_SADCRES_12BIT_1S_532US |
	                  INA219_CONFIG_MODE_SANDBVOLT_CONTINUOUS;
    set_config(config);
}

void CurrentSensor::set_power_mode(uint8_t mode) {
    uint16_t config = get_config();

	switch (mode) {
		case INA219_CONFIG_MODE_POWERDOWN:
			config = (config & ~INA219_CONFIG_MODE_MASK) | 
                     (INA219_CONFIG_MODE_POWERDOWN & INA219_CONFIG_MODE_MASK);
			set_config(config);
			break;

		case INA219_CONFIG_MODE_SANDBVOLT_TRIGGERED:
			config = (config & ~INA219_CONFIG_MODE_MASK) | 
                     (INA219_CONFIG_MODE_SANDBVOLT_TRIGGERED & INA219_CONFIG_MODE_MASK);
			set_config(config);
			break;

		case INA219_CONFIG_MODE_SANDBVOLT_CONTINUOUS:
			config = (config & ~INA219_CONFIG_MODE_MASK) | 
                     (INA219_CONFIG_MODE_SANDBVOLT_CONTINUOUS & INA219_CONFIG_MODE_MASK);
			set_config(config);
			break;

		case INA219_CONFIG_MODE_ADCOFF:
			config = (config & ~INA219_CONFIG_MODE_MASK) | 
                     (INA219_CONFIG_MODE_ADCOFF & INA219_CONFIG_MODE_MASK);
			set_config(config);
			break;

        default:
// to be implemented
	}
}
