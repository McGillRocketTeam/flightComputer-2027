// Software LIS2MDL, enough of one to run the real ST register driver and the
// real MRT_LIS2MDL_Init against. No HAL, no hardware, no Renode.
//
// The simulated part is deliberately thin: a 256-byte register bank plus the
// handful of behaviours the init path actually depends on (WHO_AM_I, the
// self-clearing soft-reset bit, the ZYXDA data-ready flag, and a power rail
// that NACKs everything while it is down). Everything above the bus is the
// production code.
#pragma once

#include <cstdint>
#include <cstring>
#include <vector>

extern "C" {
#include "sensors/LIS2MDL/lis2mdl_reg.h"
}

struct Transaction {
    bool    write;
    uint8_t reg;
    uint8_t first;
    uint16_t len;
};

struct LIS2MDL_Sim {
    uint8_t regs[256]{};

    // SENSOR_PWR_EN equivalent. While false every transfer NACKs, which is
    // what the real part does before its rail comes up.
    bool powered = true;

    // Soft reset latches CFG_REG_A.soft_rst; the part clears it itself once
    // the reset completes. 'stuck_in_reset' models a part that never does,
    // which is the case the old unbounded do/while loop hung on forever.
    bool stuck_in_reset = false;

    // Transfer number (1-based) that should fail, or -1 for none. Models a
    // flaky bus / a single dropped ACK.
    int fail_at = -1;

    int calls = 0;
    std::vector<Transaction> log;

    // Total milliseconds the code under test asked us to wait.
    unsigned waited_ms = 0;

    LIS2MDL_Sim() { regs[LIS2MDL_WHO_AM_I] = LIS2MDL_ID; }

    // Load a magnetic sample, little-endian across OUTX_L..OUTZ_H, and raise
    // the data-ready flag the driver gates its read on.
    void set_sample(int16_t x, int16_t y, int16_t z) {
        const int16_t axes[3] = {x, y, z};
        for (int i = 0; i < 3; ++i) {
            const uint16_t bits = static_cast<uint16_t>(axes[i]);
            regs[LIS2MDL_OUTX_L_REG + i * 2]     = static_cast<uint8_t>(bits);
            regs[LIS2MDL_OUTX_L_REG + i * 2 + 1] = static_cast<uint8_t>(bits >> 8);
        }
        set_data_ready(true);
    }

    void set_data_ready(bool ready) {
        if (ready) {
            regs[LIS2MDL_STATUS_REG] |= 0x08;  // zyxda
        } else {
            regs[LIS2MDL_STATUS_REG] &= ~0x08;
        }
    }

    // CFG_REG_A is md:2, odr:2, lp:1, soft_rst:1, reboot:1, comp_temp_en:1,
    // so soft_rst is bit 5. CFG_REG_C is drdy_on_pin, self_test, _4wspi, ble,
    // bdu, ... so bdu is bit 4. Both per lis2mdl_reg.h.
    static constexpr uint8_t SOFT_RST = 0x20;
    static constexpr uint8_t BDU      = 0x10;

    uint8_t odr() const        { return (regs[LIS2MDL_CFG_REG_A] >> 2) & 0x03; }
    uint8_t mode() const       { return regs[LIS2MDL_CFG_REG_A] & 0x03; }
    bool    bdu() const        { return (regs[LIS2MDL_CFG_REG_C] & BDU) != 0; }
    bool    reset_latched() const { return (regs[LIS2MDL_CFG_REG_A] & SOFT_RST) != 0; }
};

// ---- the four platform callbacks the production code wants ----------------

inline int32_t sim_read(void* handle, uint8_t reg, uint8_t* buf, uint16_t len) {
    LIS2MDL_Sim& s = *static_cast<LIS2MDL_Sim*>(handle);
    if (!s.powered || ++s.calls == s.fail_at) {
        return -1;
    }
    // The part clears soft_rst on its own once the reset has run.
    if (reg == LIS2MDL_CFG_REG_A && !s.stuck_in_reset) {
        s.regs[LIS2MDL_CFG_REG_A] &= static_cast<uint8_t>(~LIS2MDL_Sim::SOFT_RST);
    }
    std::memcpy(buf, s.regs + reg, len);
    s.log.push_back({false, reg, buf[0], len});
    return 0;
}

inline int32_t sim_write(void* handle, uint8_t reg, const uint8_t* buf, uint16_t len) {
    LIS2MDL_Sim& s = *static_cast<LIS2MDL_Sim*>(handle);
    if (!s.powered || ++s.calls == s.fail_at) {
        return -1;
    }
    std::memcpy(s.regs + reg, buf, len);
    s.log.push_back({true, reg, buf[0], len});
    return 0;
}

// The delay the driver is handed. On the board this is HAL_Delay or osDelay;
// here it just advances a counter, so a test can assert the init path is
// bounded in time instead of waiting for it.
extern "C" void sim_delay(int ms);
int sim_printf(const char* fmt, ...);
