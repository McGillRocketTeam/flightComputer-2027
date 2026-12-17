#pragma once

class Sensor {
   public:
    enum ErrorCode {
        NOMINAL = 0,
        UNKNOWN,
        ERROR,
        SENSOR_NOT_PRESENT,
        SENSOR_NOT_READY,
        SENSOR_BUSY,
        READ_FAILED,
        WRITE_FAILED
    };

    virtual ~Sensor() = default;

    virtual ErrorCode init() = 0;
    virtual ErrorCode status() = 0;
    virtual bool isInitialized() = 0;

    virtual void poll() = 0;

   protected:
    Sensor() = default;
    Sensor(const Sensor&) = delete;
    Sensor& operator=(const Sensor&) = delete;
};