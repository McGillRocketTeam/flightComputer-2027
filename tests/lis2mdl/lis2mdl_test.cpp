// Host simulation for the LIS2MDL magnetometer stack.
//
// Links the real LIS2MDLapi.cpp, the real MRT_LIS2MDL.c and the real ST
// lis2mdl_reg.c against the software bus in lis2mdl_sim.h. The point is the
// initialization-order bug: on the board, 'imu' is a global, so its
// constructor used to run out of __libc_init_array before main() and therefore
// before HAL_Init, before MX_I2C2_Init and before SENSOR_PWR_EN went high.
// Case 1 below is the regression test for exactly that.

#include "sensors/LIS2MDLapi.h"
#include "lis2mdl_sim.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <cstdarg>
#include <cstdio>

// ---- the helpers.h symbols MRT_LIS2MDL.c expects, host versions -----------

static unsigned g_waited_ms = 0;
static bool     g_quiet     = true;

extern "C" {
void sim_delay(int ms) { g_waited_ms += static_cast<unsigned>(ms); }
void println(const char* s) { if (!g_quiet) std::printf("      | %s\n", s); }
void print(const char* s)   { if (!g_quiet) std::printf("%s", s); }
}

int sim_printf(const char* fmt, ...) {
    if (g_quiet) return 0;
    std::printf("      | ");
    va_list args;
    va_start(args, fmt);
    const int n = std::vprintf(fmt, args);
    va_end(args);
    return n;
}

// ---- harness --------------------------------------------------------------

static int g_checks = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        ++g_checks;                                                        \
        if (!(cond)) {                                                     \
            std::printf("  FAIL  %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            std::fflush(stdout);                                           \
            assert(false);                                                 \
        }                                                                  \
    } while (0)

static void heading(const char* name) {
    std::printf("\n== %s\n", name);
}

static bool near(float a, float b) { return std::fabs(a - b) < 0.001f; }

// Build the sensor the way the flight code does, but with the software bus.
static LIS2MDL_API make(LIS2MDL_Sim& sim, bool verbose = false) {
    g_waited_ms = 0;
    return LIS2MDL_API(&sim, LIS2MDL_ID, sim_write, sim_read,
                       sim_delay, sim_printf, verbose);
}

// ---------------------------------------------------------------------------
// 1. The actual bug. A constructed-but-not-initialized sensor must not have
//    touched the bus, because on the board there is no bus yet.
// ---------------------------------------------------------------------------
static void constructor_touches_no_hardware() {
    heading("constructor is silent (the __libc_init_array case)");

    LIS2MDL_Sim sim;
    sim.powered = false;  // rail is down, exactly as it is before main()

    LIS2MDL_API mag = make(sim);

    std::printf("   bus transfers during construction : %d\n", sim.calls);
    std::printf("   ms of delay requested             : %u\n", g_waited_ms);

    CHECK(sim.calls == 0);        // no I2C at all
    CHECK(g_waited_ms == 0);      // no delay() -> cannot hang on a dead SysTick
    CHECK(sim.log.empty());
    CHECK(mag.get_constructor_status() == false);
    CHECK(mag.status() == Sensor::ErrorCode::SENSOR_NOT_PRESENT);
    CHECK(mag.which_bus() == &sim);
}

// ---------------------------------------------------------------------------
// 2. Happy path, init() called once the bus and the rail exist.
// ---------------------------------------------------------------------------
static void init_then_read() {
    heading("init() after power-up, then getMagneticDataVec3()");

    LIS2MDL_Sim sim;
    LIS2MDL_API mag = make(sim);

    CHECK(mag.init() == true);
    CHECK(mag.get_constructor_status() == true);
    CHECK(mag.status() == Sensor::ErrorCode::NOMINAL);

    std::printf("   WHO_AM_I read back  : 0x%02X (expected 0x%02X)\n",
                mag.whoami(), LIS2MDL_ID);
    CHECK(mag.whoami() == LIS2MDL_ID);

    // Configuration the init path is supposed to have left behind.
    std::printf("   ODR field           : %u (LIS2MDL_ODR_20Hz = %u)\n",
                sim.odr(), static_cast<unsigned>(LIS2MDL_ODR_20Hz));
    std::printf("   operating mode      : %u (CONTINUOUS = %u)\n",
                sim.mode(), static_cast<unsigned>(LIS2MDL_CONTINUOUS_MODE));
    std::printf("   block data update   : %s\n", sim.bdu() ? "on" : "off");
    CHECK(sim.odr() == LIS2MDL_ODR_20Hz);
    CHECK(sim.mode() == LIS2MDL_CONTINUOUS_MODE);
    CHECK(sim.bdu());
    CHECK(!sim.reset_latched());
    CHECK(g_waited_ms >= 600);  // 100ms boot + 500ms post-reset

    // 1.5 mgauss per LSB, per lis2mdl_from_lsb_to_mgauss.
    sim.set_sample(100, -200, 3000);
    Vec3 v = mag.getMagneticDataVec3();
    std::printf("   sample (100,-200,3000) -> %.1f, %.1f, %.1f mgauss\n",
                v.x, v.y, v.z);
    CHECK(near(v.x, 150.0f));
    CHECK(near(v.y, -300.0f));
    CHECK(near(v.z, 4500.0f));

    // Full-scale extremes, to pin the signed conversion down.
    sim.set_sample(32767, -32768, 0);
    v = mag.getMagneticDataVec3();
    std::printf("   sample (32767,-32768,0) -> %.1f, %.1f, %.1f mgauss\n",
                v.x, v.y, v.z);
    CHECK(near(v.x, 49150.5f));
    CHECK(near(v.y, -49152.0f));
    CHECK(near(v.z, 0.0f));
}

// ---------------------------------------------------------------------------
// 3. Data-ready low. The driver keeps the previous sample rather than
//    returning a torn or zeroed one.
// ---------------------------------------------------------------------------
static void stale_data_is_held() {
    heading("ZYXDA low holds the last good sample");

    LIS2MDL_Sim sim;
    LIS2MDL_API mag = make(sim);
    CHECK(mag.init());

    sim.set_sample(10, 20, 30);
    Vec3 first = mag.getMagneticDataVec3();

    // New values land in the output registers but the flag stays low.
    sim.set_sample(999, 999, 999);
    sim.set_data_ready(false);
    Vec3 second = mag.getMagneticDataVec3();

    std::printf("   first  : %.1f, %.1f, %.1f\n", first.x, first.y, first.z);
    std::printf("   second : %.1f, %.1f, %.1f  (flag low, cache held)\n",
                second.x, second.y, second.z);
    CHECK(near(second.x, first.x));
    CHECK(near(second.y, first.y));
    CHECK(near(second.z, first.z));

    sim.set_data_ready(true);
    Vec3 third = mag.getMagneticDataVec3();
    std::printf("   third  : %.1f, %.1f, %.1f  (flag high, fresh)\n",
                third.x, third.y, third.z);
    CHECK(near(third.x, 1498.5f));
}

// ---------------------------------------------------------------------------
// 4. Rail still down when init() runs. This is what the board was really
//    doing before the fix, and it must fail cleanly instead of hanging or
//    faulting.
// ---------------------------------------------------------------------------
static void unpowered_sensor_fails_cleanly() {
    heading("init() with the sensor unpowered");

    LIS2MDL_Sim sim;
    sim.powered = false;
    LIS2MDL_API mag = make(sim);

    CHECK(mag.init() == false);
    CHECK(mag.status() == Sensor::ErrorCode::SENSOR_NOT_PRESENT);
    std::printf("   init() returned false, whoami = 0x%02X\n", mag.whoami());
    CHECK(mag.whoami() == 0);

    // The guard added to getMagneticDataVec3: _dev.getMagneticData is a null
    // function pointer until a successful init, so without this the call
    // below would branch to address 0.
    Vec3 v = mag.getMagneticDataVec3();
    std::printf("   getMagneticDataVec3() -> %.1f, %.1f, %.1f (no crash)\n",
                v.x, v.y, v.z);
    CHECK(near(v.x, 0.0f) && near(v.y, 0.0f) && near(v.z, 0.0f));
}

// ---------------------------------------------------------------------------
// 5. Wrong part on the address. The ID check used to live inside
//    'if (verbose)', so a quiet build configured whatever answered and
//    reported success.
// ---------------------------------------------------------------------------
static void wrong_whoami_is_rejected_even_when_quiet() {
    heading("WHO_AM_I mismatch is rejected in a non-verbose build");

    for (bool verbose : {false, true}) {
        LIS2MDL_Sim sim;
        sim.regs[LIS2MDL_WHO_AM_I] = 0x6A;  // an LSM6DSR answering, say
        LIS2MDL_API mag = make(sim, verbose);

        const bool ok = mag.init();
        std::printf("   verbose=%-5s -> init() %s, whoami 0x%02X\n",
                    verbose ? "true" : "false", ok ? "true" : "false",
                    mag.whoami());
        CHECK(ok == false);
        CHECK(mag.status() == Sensor::ErrorCode::SENSOR_NOT_PRESENT);

        // It must bail before writing any configuration.
        bool configured = false;
        for (const Transaction& t : sim.log) {
            if (t.write) configured = true;
        }
        CHECK(!configured);
    }
}

// ---------------------------------------------------------------------------
// 6. A part whose soft-reset bit never clears. The old do/while had no exit.
// ---------------------------------------------------------------------------
static void stuck_reset_times_out() {
    heading("stuck soft-reset bit terminates instead of hanging");

    LIS2MDL_Sim sim;
    sim.stuck_in_reset = true;
    LIS2MDL_API mag = make(sim);

    CHECK(mag.init() == false);
    std::printf("   init() returned false after %u ms and %d transfers\n",
                g_waited_ms, sim.calls);
    CHECK(g_waited_ms < 2000);   // bounded, not infinite
    CHECK(sim.calls < 500);
    CHECK(mag.status() == Sensor::ErrorCode::SENSOR_NOT_PRESENT);
}

// ---------------------------------------------------------------------------
// 7. A dropped ACK at each point in the init path. None may hang or lie.
// ---------------------------------------------------------------------------
static void every_transfer_failure_is_survivable() {
    heading("single dropped transfer at each step of init()");

    // How many transfers a clean init takes, to know the range to sweep.
    int clean_calls = 0;
    {
        LIS2MDL_Sim sim;
        LIS2MDL_API mag = make(sim);
        CHECK(mag.init());
        clean_calls = sim.calls;
    }
    std::printf("   a clean init() costs %d transfers; failing each in turn\n",
                clean_calls);

    for (int n = 1; n <= clean_calls; ++n) {
        LIS2MDL_Sim sim;
        sim.fail_at = n;
        LIS2MDL_API mag = make(sim);

        const bool ok = mag.init();
        // Whatever it decides, it must terminate, stay bounded, and keep
        // status() consistent with the return value.
        CHECK(g_waited_ms < 2000);
        CHECK((ok ? Sensor::ErrorCode::NOMINAL
                  : Sensor::ErrorCode::SENSOR_NOT_PRESENT) == mag.status());
        CHECK(ok == mag.get_constructor_status());
        if (!ok) {
            Vec3 v = mag.getMagneticDataVec3();
            CHECK(near(v.x, 0.0f) && near(v.y, 0.0f) && near(v.z, 0.0f));
        }
    }
    std::printf("   all %d failure points terminated cleanly\n", clean_calls);
}

// ---------------------------------------------------------------------------
// 8. Null bus, the only path the old constructor guarded.
// ---------------------------------------------------------------------------
static void null_bus_is_rejected() {
    heading("null I2C bus");

    LIS2MDL_API mag(nullptr, LIS2MDL_ID, sim_write, sim_read,
                    sim_delay, sim_printf, false);
    CHECK(mag.init() == false);
    CHECK(mag.which_bus() == nullptr);
    Vec3 v = mag.getMagneticDataVec3();
    CHECK(near(v.x, 0.0f) && near(v.y, 0.0f) && near(v.z, 0.0f));
    std::printf("   init() false, no crash on read\n");
}

// ---------------------------------------------------------------------------
// 9. init() is idempotent. setup_IMU calls it once, but a retry path or a
//    second caller must not re-run the reset sequence on a flying rocket.
// ---------------------------------------------------------------------------
static void init_is_idempotent() {
    heading("init() called twice");

    LIS2MDL_Sim sim;
    LIS2MDL_API mag = make(sim);

    CHECK(mag.init() == true);
    const int after_first = sim.calls;
    CHECK(mag.init() == true);
    std::printf("   transfers after 1st call: %d, after 2nd: %d\n",
                after_first, sim.calls);
    CHECK(sim.calls == after_first);

    // And a failed init stays failed without re-probing.
    LIS2MDL_Sim dead;
    dead.powered = false;
    LIS2MDL_API bad = make(dead);
    CHECK(bad.init() == false);
    CHECK(bad.init() == false);
}

// ---------------------------------------------------------------------------
// 10. The boot-time delay is actually honoured. It was 0 before, so the
//     "wait sensor boot time" step waited for nothing.
// ---------------------------------------------------------------------------
static void boot_delay_is_honoured() {
    heading("boot time is a real wait");

    LIS2MDL_Sim sim;
    LIS2MDL_API mag = make(sim);
    CHECK(mag.init());
    std::printf("   total delay across init(): %u ms\n", g_waited_ms);
    CHECK(g_waited_ms >= 100);
}

// ---------------------------------------------------------------------------
// A short run that looks like the flight sequence, printed so the numbers can
// be eyeballed rather than only asserted.
// ---------------------------------------------------------------------------
static void flight_sequence_trace() {
    heading("simulated flight sequence (verbose driver output shown)");

    LIS2MDL_Sim sim;
    sim.powered = false;  // pre-main: nothing is up yet

    std::printf("   [__libc_init_array] constructing global 'imu'\n");
    LIS2MDL_API imu = make(sim, true);
    std::printf("   [__libc_init_array] done, %d bus transfers\n", sim.calls);
    CHECK(sim.calls == 0);

    std::printf("   [main] HAL_Init / SystemClock_Config / MX_GPIO_Init\n");
    std::printf("   [main] MX_I2C2_Init -- the bus exists from here on\n");
    std::printf("   [main] osKernelStart\n");
    std::printf("   [setup_IMU] SENSOR_PWR_EN high, osDelay(500)\n");
    sim.powered = true;

    std::printf("   [setup_IMU] imu.init()\n");
    g_quiet = false;
    const bool ok = imu.init();
    g_quiet = true;
    std::printf("   [setup_IMU] status = %d (NOMINAL=%d)\n",
                static_cast<int>(imu.status()),
                static_cast<int>(Sensor::ErrorCode::NOMINAL));
    CHECK(ok);
    CHECK(imu.status() == Sensor::ErrorCode::NOMINAL);

    // Earth's field is roughly 500 mgauss; 333 LSB * 1.5 = 499.5 mgauss.
    std::printf("   [Telemetry] 5 polls:\n");
    for (int i = 0; i < 5; ++i) {
        sim.set_sample(static_cast<int16_t>(333 + i),
                       static_cast<int16_t>(-120 - i),
                       static_cast<int16_t>(20 * i));
        Vec3 v = imu.getMagneticDataVec3();
        std::printf("      x=%9.2f  y=%9.2f  z=%9.2f mgauss\n", v.x, v.y, v.z);
        CHECK(near(v.x, (333 + i) * 1.5f));
    }
}

int main() {
    std::printf("LIS2MDL host simulation\n");
    std::printf("real LIS2MDLapi.cpp + MRT_LIS2MDL.c + lis2mdl_reg.c "
                "over a software I2C bus\n");

    constructor_touches_no_hardware();
    init_then_read();
    stale_data_is_held();
    unpowered_sensor_fails_cleanly();
    wrong_whoami_is_rejected_even_when_quiet();
    stuck_reset_times_out();
    every_transfer_failure_is_survivable();
    null_bus_is_rejected();
    init_is_idempotent();
    boot_delay_is_honoured();
    flight_sequence_trace();

    std::printf("\n%d checks passed\n", g_checks);
    return 0;
}
