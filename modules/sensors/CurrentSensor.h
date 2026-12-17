#pragma once
#include <stm32f4xx_hal_gpio.h>
#include "sensors/Sensor.h"

//
//	Registers (copied from FC 2026)
//
#define	INA219_REG_CONFIG						(0x00)
#define	INA219_REG_SHUNTVOLTAGE					(0x01)
#define	INA219_REG_BUSVOLTAGE					(0x02)
#define	INA219_REG_POWER						(0x03)
#define	INA219_REG_CURRENT						(0x04)
#define	INA219_REG_CALIBRATION					(0x05)
//
#define INA219_CONFIG_RESET 					(0x8000)
//
#define INA219_CONFIG_BVOLTAGERANGE_16V			(0x0000) // 0-16V Range
#define INA219_CONFIG_BVOLTAGERANGE_32V			(0x2000) // 0-32V Range

#define	INA219_CONFIG_GAIN_1_40MV				(0x0000)  // Gain 1, 40mV Range
#define	INA219_CONFIG_GAIN_2_80MV				(0x0800)  // Gain 2, 80mV Range
#define	INA219_CONFIG_GAIN_4_160MV				(0x1000) // Gain 4, 160mV Range
#define	INA219_CONFIG_GAIN_8_320MV				(0x1800) // Gain 8, 320mV Range

#define	INA219_CONFIG_BADCRES_9BIT				(0x0000)  // 9-bit bus res = 0..511
#define	INA219_CONFIG_BADCRES_10BIT				(0x0080) // 10-bit bus res = 0..1023
#define	INA219_CONFIG_BADCRES_11BIT				(0x0100) // 11-bit bus res = 0..2047
#define	INA219_CONFIG_BADCRES_12BIT				(0x0180) // 12-bit bus res = 0..4095
#define	INA219_CONFIG_BADCRES_12BIT_2S_1060US 	(0x0480) // 2 x 12-bit bus samples averaged together
#define	INA219_CONFIG_BADCRES_12BIT_4S_2130US	(0x0500) // 4 x 12-bit bus samples averaged together
#define	INA219_CONFIG_BADCRES_12BIT_8S_4260US	(0x0580) // 8 x 12-bit bus samples averaged together
#define	INA219_CONFIG_BADCRES_12BIT_16S_8510US	(0x0600) // 16 x 12-bit bus samples averaged together
#define	INA219_CONFIG_BADCRES_12BIT_32S_17MS	(0x0680) // 32 x 12-bit bus samples averaged together
#define	INA219_CONFIG_BADCRES_12BIT_64S_34MS	(0x0700) // 64 x 12-bit bus samples averaged together
#define	INA219_CONFIG_BADCRES_12BIT_128S_69MS	(0x0780) // 128 x 12-bit bus samples averaged together

#define	INA219_CONFIG_SADCRES_9BIT_1S_84US		(0x0000) // 1 x 9-bit shunt sample
#define	INA219_CONFIG_SADCRES_10BIT_1S_148US	(0x0008) // 1 x 10-bit shunt sample
#define	INA219_CONFIG_SADCRES_11BIT_1S_276US	(0x0010) // 1 x 11-bit shunt sample
#define	INA219_CONFIG_SADCRES_12BIT_1S_532US	(0x0018) // 1 x 12-bit shunt sample
#define	INA219_CONFIG_SADCRES_12BIT_2S_1060US	(0x0048) // 2 x 12-bit shunt samples averaged together
#define	INA219_CONFIG_SADCRES_12BIT_4S_2130US	(0x0050) // 4 x 12-bit shunt samples averaged together
#define	INA219_CONFIG_SADCRES_12BIT_8S_4260US	(0x0058) // 8 x 12-bit shunt samples averaged together
#define	INA219_CONFIG_SADCRES_12BIT_16S_8510US	(0x0060) // 16 x 12-bit shunt samples averaged together
#define	INA219_CONFIG_SADCRES_12BIT_32S_17MS	(0x0068) // 32 x 12-bit shunt samples averaged together
#define	INA219_CONFIG_SADCRES_12BIT_64S_34MS	(0x0070) // 64 x 12-bit shunt samples averaged together
#define	INA219_CONFIG_SADCRES_12BIT_128S_69MS	(0x0078) // 128 x 12-bit shunt samples averaged together
// operating modes
#define INA219_CONFIG_MODE_MASK					(0x07)
#define	INA219_CONFIG_MODE_POWERDOWN			0x00 /**< power down */
#define	INA219_CONFIG_MODE_SVOLT_TRIGGERED		0x01 /**< shunt voltage triggered */
#define	INA219_CONFIG_MODE_BVOLT_TRIGGERED		0x02 /**< bus voltage triggered */
#define	INA219_CONFIG_MODE_SANDBVOLT_TRIGGERED	0x03 /**< shunt and bus voltage triggered */
#define	INA219_CONFIG_MODE_ADCOFF				0x04 /**< ADC off */
#define	INA219_CONFIG_MODE_SVOLT_CONTINUOUS		0x05 /**< shunt voltage continuous */
#define	INA219_CONFIG_MODE_BVOLT_CONTINUOUS		0x06 /**< bus voltage continuous */
#define	INA219_CONFIG_MODE_SANDBVOLT_CONTINUOUS 0x07

//
// MemAddSize parameter for HAL_I2C_Mem_Write() and ..._Read()
#define I2C_MEMADD_SIZE_8BIT 0x00000001U


class CurrentSensor : Sensor { // we use INA219 sensor

private:
    ErrorCode           sensor_status;

    I2C_HandleTypeDef* const ina219_i2c; // should not be changed after construction
	
    uint16_t            calibration_value; // see INA219 datsheet 8.5.1
    int16_t             current_divider_mA;
    int16_t             power_multiplier_mW;
    
    const uint8_t		Address;    

    bool                is_initialized;

public: // methods inherited from base class
    CurrentSensor(I2C_HandleTypeDef* ina219_i2c, uint8_t Address);
    ~CurrentSensor() = default;

    ErrorCode status() override {return sensor_status;}
    bool isInitialized() override {return is_initialized;}

    ErrorCode init() override;
    void poll() override;

private:
    // driver logic
    HAL_StatusTypeDef read16(uint8_t register_addr, uint16_t& output);
    HAL_StatusTypeDef write16(uint8_t register_addr, uint16_t value);

    ErrorCode set_config(uint16_t config);
    ErrorCode set_calibration(uint16_t calibration_value);

    // helper
    void set_sensor_status_from_HAL_status(HAL_StatusTypeDef HAL_status);

public:
    // getters
    I2C_HandleTypeDef* get_I2C_handle() {return ina219_i2c;}
    uint8_t get_address() {return Address;}
    uint16_t get_calibration_value() {return calibration_value;}
    int16_t get_current_divider_mA() {return current_divider_mA;}
    int16_t get_power_multiplier_mW() {return power_multiplier_mW;}
    // no individual setters. ina219_i2c and Address should remain constant
    // calibration value, current divider, power multiplier can only be set through calibration functions

    // driver logic
    // note: only reset() is allowed if sensor status is not NOMINAL
    ErrorCode get_config(uint16_t& output);
    ErrorCode read_bus_voltage(uint16_t& output);
        // the voltage register is unsigned. (INA219 datasheet sec. 8.6.3.2)
    ErrorCode read_shunt_voltage(uint16_t& output); 
    ErrorCode read_current(int16_t& output);
        // the current register is signed (INA219 datasheet sec. 8.6.3.2)

    ErrorCode reset();
    ErrorCode set_calibration_32V_2A();
    ErrorCode set_calibration_32V_1A();
    ErrorCode set_calibration_16V_400mA();
};