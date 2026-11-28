# LIS2MDL host simulation

Runs the real `modules/sensors/LIS2MDLapi.cpp`, `MRT_LIS2MDL.c` and ST's
`lis2mdl_reg.c` against a software LIS2MDL. No hardware, no STM32 HAL, no
Renode. Only the bus and the part are simulated; everything above them is the
code that flies.

```sh
cmake -S tests/lis2mdl -B .pio/build/lis2mdl-host -G Ninja
cmake --build .pio/build/lis2mdl-host
ctest --test-dir .pio/build/lis2mdl-host --output-on-failure
```

Run `./.pio/build/lis2mdl-host/lis2mdl_test` directly to see the trace;
`ctest` only reports pass/fail. Choose another generator if Ninja is
unavailable.

## How it links

`LIS2MDLapi.cpp` keeps its STM32 HAL half — the `hal_i2c_read`/`hal_i2c_write`
wrappers, `SENSOR_BUS`, and the `LIS2MDL_API(bool verbose)` flight constructor
— behind `#ifdef STM32`. The CMake build here does not define `STM32`, so what
is left is platform-free: the injection constructor, `init()`,
`getMagneticDataVec3()` and the accessors.

`MRT_LIS2MDL.c` calls `println`/`print` from `util/helpers.h`, whose
implementation is itself `#ifdef STM32`; the test supplies host versions.
`printf` resolves to libc.

## What the simulation models

`lis2mdl_sim.h` is a 256-byte register bank plus the four behaviours the init
path actually depends on:

- `WHO_AM_I` answering `LIS2MDL_ID`
- `CFG_REG_A.soft_rst` (bit 5) clearing itself after a reset, unless
  `stuck_in_reset` is set
- `STATUS_REG.ZYXDA` (bit 3) gating the output registers
- `powered`, a `SENSOR_PWR_EN` stand-in that NACKs every transfer while low

Plus `fail_at` to drop a single ACK at a chosen transfer, a transaction log,
and a delay counter so tests can assert the init path is time-bounded instead
of waiting on it.

## What it covers

The headline case is initialization order. On the board `imu` is a global, so
its constructor runs out of `__libc_init_array` before `main()` — before
`HAL_Init`, before `MX_I2C2_Init`, before `SENSOR_PWR_EN` goes high. Case 1
asserts the constructor issues zero bus transfers and requests zero
milliseconds of delay, which is the only way that can be safe.

The rest: the happy path and the ODR/mode/BDU registers it leaves behind, the
1.5 mgauss/LSB conversion at both signs and at full scale, cache retention when
`ZYXDA` is low, an unpowered sensor, a `WHO_AM_I` mismatch in both verbose and
quiet builds, a soft-reset bit that never clears, a dropped ACK at every one of
the ten transfers a clean init takes, a null bus, `init()` idempotency, and the
boot delay being a real wait.

Host tests only. Real bus timing, real I2C addressing and sensor performance
still need hardware. In particular `LIS2MDL_I2C_ADD` is `0x3D` (8-bit, as
HAL wants) while `resources/renode-emulator/fcv8.repl` declares the part at
`0x1E` (7-bit); nothing here exercises that.
