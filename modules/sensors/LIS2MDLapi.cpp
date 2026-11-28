#include "LIS2MDLapi.h"

// Everything between here and the matching #endif is STM32 HAL. The rest of
// this file — the injection constructor, init(), getMagneticDataVec3() and the
// accessors — is platform-free on purpose, so tests/lis2mdl can link it
// against a software I2C bus on the host. STM32 comes from the common
// build_flags in platformio.ini.
#ifdef STM32

#include "util/helpers.h" // printf, delay
#include <i2c.h>          // hi2c1 / hi2c2 / hi2c3

namespace {

// HAL_I2C_Mem_* timeout.
constexpr uint32_t IO_TIMEOUT_MS = 100;

// Which bus the magnetometer hangs off. The 2026 flight computer put the whole
// sensor stack on I2C2 — LSM6DSR, LPS22HH, LPS22HB, MS5611 and the LIS2MDL all
// shared it, with only the INA219 on I2C3 (MRT_setup.h, identical in the
// megaloop and rtos variants). One line to change if the harness moves.
I2C_HandleTypeDef* const SENSOR_BUS = &hi2c2;

// The two platform functions the ST register layer calls. Signatures are
// fixed by stmdev_write_ptr / stmdev_read_ptr in lis2mdl_reg.h; 0 means OK and
// non-zero is an error, which is the convention the rest of that layer uses.
int32_t hal_i2c_write(void* bus, uint8_t reg, const uint8_t* buf, uint16_t len) {
    // HAL takes a non-const pData even though a write never modifies it.
    return HAL_I2C_Mem_Write(static_cast<I2C_HandleTypeDef*>(bus),
                             LIS2MDL_I2C_ADD,
                             reg,
                             I2C_MEMADD_SIZE_8BIT,
                             const_cast<uint8_t*>(buf),
                             len,
                             IO_TIMEOUT_MS) == HAL_OK
               ? 0 : -1;
}

int32_t hal_i2c_read(void* bus, uint8_t reg, uint8_t* buf, uint16_t len) {
    return HAL_I2C_Mem_Read(static_cast<I2C_HandleTypeDef*>(bus),
                            LIS2MDL_I2C_ADD,
                            reg,
                            I2C_MEMADD_SIZE_8BIT,
                            buf,
                            len,
                            IO_TIMEOUT_MS) == HAL_OK
               ? 0 : -1;
}

} // end namespace

LIS2MDL_API::LIS2MDL_API(bool verbose)
    : LIS2MDL_API(SENSOR_BUS,
                  LIS2MDL_ID,
                  hal_i2c_write,
                  hal_i2c_read,
                  delay,
                  printf,
                  verbose) {}

#endif // STM32

LIS2MDL_API::LIS2MDL_API(void* i2c_bus,
                         uint8_t address,
                         I2CWriteFn i2c_write,
                         I2CReadFn  i2c_read,
                         DelayFn    delay,
                         PrintfFn   printf_fn,
                         bool verbose){
    // Nothing here may touch hardware: see the note on init() in the header.
    // Plain assignment only, no I2C, no delay, no printf.
    _dev.printf = printf_fn;               // Init() calls self->printf before setting it
    _bus     = i2c_bus;
    _address = address;
    _write   = i2c_write;
    _read    = i2c_read;
    _delay   = delay;
    _verbose = verbose;
}

bool LIS2MDL_API::init() {
    if (_tried) {
        return _ok;
    }
    _tried = true;

    // Only reachable through the injected constructor, since the flight one
    if (_bus == nullptr) {
        if (_verbose && _dev.printf != nullptr) {
            _dev.printf("LIS2MDL: no I2C bus given\n");
        }
        _ok = false;
        return _ok;
    }

    _ok = MRT_LIS2MDL_Init(&_dev,          // C self
                           _bus,
                           _address,
                           BOOT_TIME,
                           _write,
                           _read,
                           _delay,
                           _verbose);
    return _ok;
}

Vec3 LIS2MDL_API::getMagneticDataVec3() {
    // _dev.getMagneticData is only wired up by MRT_LIS2MDL_Init, so calling
    // this before a successful init() would jump through a null pointer.
    if (!_ok) {
        return Vec3(0.0f, 0.0f, 0.0f);
    }
    const float* data = _dev.getMagneticData(&_dev);
    return Vec3(data[0], data[1], data[2]);
}

bool LIS2MDL_API::get_constructor_status() const {
    return _ok;
}

Sensor::ErrorCode LIS2MDL_API::status() const {
    if (_ok) {
        return Sensor::ErrorCode::NOMINAL;
    }
    // A WHO_AM_I that never matched is the "not present" case; we cannot tell
    // the two apart from a bool, and not-present is the useful default.
    return Sensor::ErrorCode::SENSOR_NOT_PRESENT;
}

uint8_t LIS2MDL_API::whoami() const {
    return _dev.whoamI;
}

void* LIS2MDL_API::which_bus() const {
    return _bus;
}
