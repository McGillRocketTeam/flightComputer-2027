/* 
 * CurrentSensor.cpp
 * 
 * Created on: Dec 06, 2026
 *     Author: Michael Zhou
 *     Refactored from MRT_INA219.c code in FC 2026
 * 
 * =============================================================================
 * 
 * This refactor added heavy sensor status safe guard logic.
 * The reason is that, during URRG launch in March 2026, a board had 
 * disconnected from the main FC board in flight. We suspect that the most 
 * probable cause is mechanical connections diconnected due to vibration.
 * Should such failure occur again in the future, it may cause the board on 
 * which the current sensor sits to disconnect from the MCU. In such cause the 
 * status will change from nominal to errorneous. The connection may or may not 
 * restore itself.
 * Thus:
 * Once initialized, only reset() is allowed if sensor status is not NOMINAL
 */

#include "sensors/CurrentSensor.h"
#include "util/helpers.h" // overloads printf()

CurrentSensor::CurrentSensor(I2C_HandleTypeDef* ina219_i2c, uint8_t Address
                            ) : sensor_status(UNKNOWN),
                                ina219_i2c(ina219_i2c),
                                calibration_value(0),
                                current_divider_mA(0),
                                power_multiplier_mW(0),
                                Address(Address),
                                is_initialized(false)
    {} // initialization is done in init()

Sensor::ErrorCode CurrentSensor::init() {
    if (is_initialized) {
        printf("Initializing current sensor: FAILED. SENSOR ALREADY INITIALIZED.\r\n"
               "Current sensor status is: %d\r\n", sensor_status);
        return sensor_status;
    }

    HAL_StatusTypeDef is_ready = HAL_I2C_IsDeviceReady(ina219_i2c, (Address << 1), 3, 2);
        // bit shift is required. see STM32H7 datasheet sec. 42.2.3
        // don't know why 3 and 2
    if (is_ready != HAL_OK) {
        printf("Initializing current sensor: FAILED. SENSOR IS NOT READY.\r\n");
        sensor_status = SENSOR_NOT_READY;
        return sensor_status;
    }

    reset();
    if (sensor_status != NOMINAL) {
        printf("Initializing current sensor: FAILED.\r\n");
        return sensor_status;
    }

    set_calibration_32V_2A(); // initialize to this config
    if (sensor_status != NOMINAL) {
        printf("Initializing current sensor: FAILED.\r\n");
        return sensor_status;
    }

    is_initialized = true;
    return sensor_status; // NOMINAL
}

void CurrentSensor::poll() {
    printf("WARNING: poll() UNDEFINED for CurrentSensor. To read voltage or current "
           "please call respective functions.\r\n");
}

// private funcs
HAL_StatusTypeDef CurrentSensor::read16(uint8_t register_addr, uint16_t& output) {
    uint8_t value[2]; // [MSB, LSB]
    HAL_StatusTypeDef read_status = HAL_I2C_Mem_Read(ina219_i2c, (Address<<1), register_addr, I2C_MEMADD_SIZE_8BIT, value, 2, 1000);
        /* bit shift is required for Address. see STM32H7 datasheet sec. 42.2.3
         *
         * INA219 requires register_addr to be 8 bit. But Mem_Read/Write takes 
         * uint16 in the 3rd parameter. The reason is that not all I2C devices 
         * use only 1 byte for memory addresses, so they take the largest size 
         * possible (2 bytes), and require us to specify which size the device 
         * is expecting in the 4th parameter (which we specify as 1 byte).
         */

    output = static_cast<uint16_t>(value[0] << 8 | value[1]);
    return read_status;
}

HAL_StatusTypeDef CurrentSensor::write16(uint8_t register_addr, uint16_t value) {
    uint8_t data[2]; // [MSB, LSB]
    data[0] = (value >> 8 ) & 0xff;
    data[1] = (value >> 0 ) & 0xff; 
    HAL_StatusTypeDef write_status = HAL_I2C_Mem_Write(ina219_i2c, (Address<<1), register_addr, I2C_MEMADD_SIZE_8BIT, data, 2, 1000);
        /* bit shift is required for Address. see STM32H7 datasheet sec. 42.2.3
         *
         * INA219 requires register_addr to be 8 bit. But Mem_Read/Write takes 
         * uint16 in the 3rd parameter. The reason is that not all I2C devices 
         * use only 1 byte for memory addresses, so they take the largest size 
         * possible (2 bytes), and require us to specify which size the device 
         * is expecting in the 4th parameter (which we specify as 1 byte).
         */

    return write_status;
}

Sensor::ErrorCode CurrentSensor::set_config(uint16_t config) {
    HAL_StatusTypeDef write_status = write16(INA219_REG_CONFIG, config);
    set_sensor_status_from_HAL_status(write_status);
    return sensor_status;
}

Sensor::ErrorCode CurrentSensor::set_calibration(uint16_t calibration_value) {
    HAL_StatusTypeDef write_status = write16(INA219_REG_CALIBRATION, calibration_value);
    set_sensor_status_from_HAL_status(write_status);
    return sensor_status;
}

void CurrentSensor::set_sensor_status_from_HAL_status(HAL_StatusTypeDef HAL_status) {
    switch (HAL_status) {
        case HAL_OK:
            sensor_status = NOMINAL;
            break;
        case HAL_ERROR:
            sensor_status = ERROR;
            break;
        case HAL_TIMEOUT:
            sensor_status = ERROR;
            break;
        case HAL_BUSY:
            sensor_status = SENSOR_BUSY;
            break;
        default: // should never happen
            sensor_status = UNKNOWN;
            break;
    }
}

// public funcs
Sensor::ErrorCode CurrentSensor::get_config(uint16_t& output) {
    // not used in current version of FC. keeping it for completeness of behavior
    if (!is_initialized) {
        printf("Reading config: UNABLE. SENSOR NOT INITIALIZED.\r\n");
        return sensor_status;
    }

    if (sensor_status != NOMINAL) {
        printf("Reading config: UNABLE. SENSOR NOT NOMINAL.\r\n"
               "Status is %d. Please reset sensor.\r\n", sensor_status);
        return sensor_status;
    }

    HAL_StatusTypeDef read_status = read16(INA219_REG_CONFIG, output);
    
    set_sensor_status_from_HAL_status(read_status);
    if (sensor_status != NOMINAL) {
        printf("Reading config: FAILED. Sensor status is %d.\r\n", sensor_status);
    }
    return sensor_status;
}

Sensor::ErrorCode CurrentSensor::read_bus_voltage(uint16_t& output) { // [mV]
    if (!is_initialized) {
        printf("Reading bus voltage: UNABLE. SENSOR NOT INITIALIZED.\r\n");
        return sensor_status;
    }

    if (sensor_status != NOMINAL) {
        printf("Reading bus voltage: UNABLE. SENSOR NOT NOMINAL.\r\n"
               "Status is %d. Please reset sensor.\r\n", sensor_status);
        return sensor_status;
    }

    uint16_t raw = 0;
    HAL_StatusTypeDef read_status = read16(INA219_REG_BUSVOLTAGE, raw);
    output = (raw >> 3) * 4;
        // disgards the last 3 digits which do not represent voltage
        // 4: converts output into millivolts. see INA219 datasheet sec. 8.6.3.2

    set_sensor_status_from_HAL_status(read_status);
    if (sensor_status != NOMINAL) {
        printf("Reading bus voltage: FAILED. Sensor status is %d.\r\n", sensor_status);
    }
    return sensor_status;
}

Sensor::ErrorCode CurrentSensor::read_shunt_voltage(uint16_t& output) { // [mV]
    if (!is_initialized) {
        printf("Reading shunt voltage: UNABLE. SENSOR NOT INITIALIZED.\r\n");
        return sensor_status;
    }

    if (sensor_status != NOMINAL) {
        printf("Reading shunt voltage: UNABLE. SENSOR NOT NOMINAL.\r\n"
               "Status is %d. Please reset sensor.\r\n", sensor_status);
        return sensor_status;
    }

    uint16_t raw = 0;
    HAL_StatusTypeDef read_status = read16(INA219_REG_SHUNTVOLTAGE, raw);
    output = raw * 0.01; // 0.01: converts output into millivolts. see INA219 datasheet sec. 8.6.3.1

    set_sensor_status_from_HAL_status(read_status);
    if (sensor_status != NOMINAL) {
        printf("Reading shunt voltage: FAILED. Sensor status is %d.\r\n", sensor_status);
    }
    return sensor_status;
}

Sensor::ErrorCode CurrentSensor::read_current(int16_t& output) { // [mA]
    if (!is_initialized) {
        printf("Reading current: UNABLE. SENSOR NOT INITIALIZED.\r\n");
        return sensor_status;
    }

    if (sensor_status != NOMINAL) {
        printf("Reading current: UNABLE. SENSOR NOT NOMINAL.\r\n"
               "Status is %d. Please reset sensor.\r\n", sensor_status);
        return sensor_status;
    }

    uint16_t raw = 0;
    HAL_StatusTypeDef read_status = read16(INA219_REG_CURRENT, raw);
    output = static_cast<int16_t>(raw) / current_divider_mA;
        // reinterpret raw bits into a signed value, then convert into milliamps

    set_sensor_status_from_HAL_status(read_status);
    if (sensor_status != NOMINAL) {
        printf("Reading current: FAILED. Sensor status is %d.\r\n", sensor_status);
    }
    return sensor_status;
}

Sensor::ErrorCode CurrentSensor::reset() {
    HAL_StatusTypeDef write_status = write16(INA219_REG_CONFIG, INA219_CONFIG_RESET);
    HAL_Delay(1); // don't know why delay this amount
    
    set_sensor_status_from_HAL_status(write_status);
    if (sensor_status != NOMINAL) {
        printf("Resetting current sensor: FAILED. Sensor status is %d.\r\n", sensor_status);
    }
    return sensor_status;
}

Sensor::ErrorCode CurrentSensor::set_calibration_32V_2A() {
    /*
     * This implementation is derived from Adafruit
     * github.com/adafruit/Adafruit_INA219/blob/master/Adafruit_INA219.cpp#L192
     */
    if (is_initialized && sensor_status!=NOMINAL) {
        printf("Calibrating to 32V 2A: UNABLE. SENSOR NOT NOMINAL. \r\n"
               "Status is %d. Please reset sensor.\r\n", sensor_status);
        return sensor_status;
    }

    // Calibration Setting
    // Use to Change R_Shunt value
    // Derived per Adafruit impl.

    // max_expected_I = 2;

    // 15-bit case (Minimum current change per bit)
    // min_LSB = max_expected_I / 32767;
    // min_LSB = 0.000061 (A/bit)

    // 12-bit case (Maximum current change per bit)
    // max_LSB = max_expected_I / 4096;
    // max_LSB = 0.000488 (A/bit)

    // Choose current_LSB to be between these (closer to min), and roundish
    float current_LSB = 0.0001; // (100 uA / bit)

    float r_shunt = 0.01;

    calibration_value = (uint16_t)(0.04906 / (current_LSB * r_shunt));
    current_divider_mA = 1 / (1000 * current_LSB); // 1 / (1000 (mA/A) * current_LSB (A/bit)) = (bit/mA)
    // Current Divider = 10
	power_multiplier_mW = 2; // Power LSB = 1mW per bit (2/1)

    set_calibration(calibration_value);
    if (sensor_status != NOMINAL) {
        printf("Setting calibration: FAILED. Sensor status is %d.\r\n", sensor_status);
        return sensor_status;
    }
    
    uint16_t config = INA219_CONFIG_BVOLTAGERANGE_32V |
                      INA219_CONFIG_GAIN_8_320MV |
                      INA219_CONFIG_BADCRES_12BIT |
                      INA219_CONFIG_SADCRES_12BIT_1S_532US |
                      INA219_CONFIG_MODE_SANDBVOLT_CONTINUOUS;	
	set_config(config);
    if (sensor_status != NOMINAL) {
        printf("Setting config: FAILED. Sensor status is %d.\r\n", sensor_status);
        return sensor_status;
    }

    return sensor_status;
}

Sensor::ErrorCode CurrentSensor::set_calibration_32V_1A() {
    if (is_initialized && sensor_status!=NOMINAL) {
        printf("Calibrating to 32V 1A: UNABLE. SENSOR NOT NOMINAL. \r\n"
               "Status is %d. Please reset sensor.\r\n", sensor_status);
        return sensor_status;
    }

    // Calibration Setting
    // Use to Change R_Shunt value
    // Derived per Adafruit impl.

    // max_expected_I = 1;

    // 15-bit case (Minimum current change per bit)
    // min_LSB = max_expected_I / 32767;
    // min_LSB = 0.000030 (A/bit)

    // 12-bit case (Maximum current change per bit)
    // max_LSB = max_expected_I / 4096;
    // max_LSB = 0.000244 (A/bit)

    // Choose current_LSB to be between these (closer to min), and roundish
    float current_LSB = 0.0000400; // (40 uA / bit)

    float r_shunt = 0.01;

    calibration_value = (uint16_t)(0.04906 / (current_LSB * r_shunt));
    current_divider_mA = 1 / (1000 * current_LSB); // 1 / (1000 (mA/A) * current_LSB (A/bit)) = (bit/mA)
    // Current Divider = 25

	power_multiplier_mW = 0.8f; // Power LSB = 800uW per bit

    set_calibration(calibration_value);
    if (sensor_status != NOMINAL) {
        printf("Setting calibration: FAILED. Sensor status is %d.\r\n", sensor_status);
        return sensor_status;
    }

    uint16_t config = INA219_CONFIG_BVOLTAGERANGE_32V |
	                  INA219_CONFIG_GAIN_8_320MV |
                      INA219_CONFIG_BADCRES_12BIT |
	                  INA219_CONFIG_SADCRES_12BIT_1S_532US |
	                  INA219_CONFIG_MODE_SANDBVOLT_CONTINUOUS;
    set_config(config);
    if (sensor_status != NOMINAL) {
        printf("Setting config: FAILED. Sensor status is %d.\r\n", sensor_status);
        return sensor_status;
    }

    return sensor_status;
}

Sensor::ErrorCode CurrentSensor::set_calibration_16V_400mA() {
    if (is_initialized && sensor_status!=NOMINAL) {
        printf("Calibrating to 16V 400mA: UNABLE. SENSOR NOT NOMINAL. \r\n"
               "Status is %d. Please reset sensor.\r\n", sensor_status);
        return sensor_status;
    }
    
    // Calibration Setting
    // Use to Change R_Shunt value
    // Derived per Adafruit impl.

    // max_expected_I = 0.4;

    // 15-bit case (Minimum current change per bit)
    // min_LSB = max_expected_I / 32767;
    // min_LSB = 0.0000122 (A/bit)

    // 12-bit case (Maximum current change per bit)
    // max_LSB = max_expected_I / 4096;
    // max_LSB = 0.0000976 (A/bit)

    // Choose current_LSB to be between these (closer to min), and roundish
    float current_LSB = 0.000050 ; // (50 uA / bit)

    float r_shunt = 0.01;

    calibration_value = (uint16_t)(0.04906 / (current_LSB * r_shunt));
    current_divider_mA = 1 / (1000 * current_LSB); // 1 / (1000 (mA/A) * current_LSB (A/bit)) = (bit/mA)
    // Current Divider = 25

	power_multiplier_mW = 1.0f; // Power LSB = 1mW per bit

    set_calibration(calibration_value);
    if (sensor_status != NOMINAL) {
        printf("Setting calibration: FAILED. Sensor status is %d.\r\n", sensor_status);
        return sensor_status;
    }

   	uint16_t config = INA219_CONFIG_BVOLTAGERANGE_16V |
	                  INA219_CONFIG_GAIN_1_40MV |
                      INA219_CONFIG_BADCRES_12BIT |
	                  INA219_CONFIG_SADCRES_12BIT_1S_532US |
	                  INA219_CONFIG_MODE_SANDBVOLT_CONTINUOUS;
    set_config(config);
    if (sensor_status != NOMINAL) {
        printf("Setting config: FAILED. Sensor status is %d.\r\n", sensor_status);
        return sensor_status;
    }

    return sensor_status;
}