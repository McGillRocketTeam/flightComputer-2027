#include "sensors/LIS2MDL/MRT_LIS2MDL.h"
#include <string.h>
#include <stdio.h>
#include "../modules/util/helpers.h"
// float *MRT_LIS2MDL_getMagneticData(LIS2MDL_t *self);

// Reset-poll budget, 5ms apart.
#define RESET_POLL_TRIES 100

float *MRT_LIS2MDL_getMagneticData(LIS2MDL_t *self) {
	/* Read output only if new value is available */
	lis2mdl_mag_data_ready_get(&self->ctx, &self->reg);
	if (self->reg) {
		memset(self->data_raw_magnetic, 0x00, 3 * sizeof(int16_t));
		lis2mdl_magnetic_raw_get(&self->ctx, self->data_raw_magnetic);
		self->magnetic_mgauss[0] = lis2mdl_from_lsb_to_mgauss(self->data_raw_magnetic[0]);
		self->magnetic_mgauss[1] = lis2mdl_from_lsb_to_mgauss(self->data_raw_magnetic[1]);
		self->magnetic_mgauss[2] = lis2mdl_from_lsb_to_mgauss(self->data_raw_magnetic[2]);
	}
	return self->magnetic_mgauss;
}

// printf -> bool verbose 
uint8_t MRT_LIS2MDL_Init(LIS2MDL_t* self, void* i2c_bus, 
        uint8_t address, uint8_t boot_time,
		int32_t (*i2c_write)(void *MRT_i2c, 
        uint8_t reg, const uint8_t *bufp, uint16_t len),
		int32_t (*i2c_read)(void *MRT_i2c,
        uint8_t reg, uint8_t *bufp, uint16_t len),
		void (*delay)(int ms),
        uint8_t verbose)
{
	self->delay = delay;
	self->getMagneticData = MRT_LIS2MDL_getMagneticData;

	self->printf("LIS2MDL Init\n");

	/* Initialize mems driver interface */
	self->ctx.write_reg = i2c_write;
	self->ctx.read_reg = i2c_read;
	self->ctx.handle = i2c_bus;

	/* Wait sensor boot time */
	self->delay(boot_time);

	/* Check device ID */
	self->whoamI = 0;
	lis2mdl_device_id_get(&self->ctx, &self->whoamI);

	/* Unconditional. This check used to live inside 'if (verbose)', so a
	 * non-verbose build configured a sensor it had never confirmed was there
	 * and happily returned success. Only the printing is verbose-gated now. */
	if (self->whoamI != address) {
		if (verbose) {
			char buf[16];
			snprintf(buf, sizeof buf, "0x%02X", self->whoamI);
			println("Checking sensor ID... NOT OK\nThis device is: ");
			println(buf);
		}
		return 0;
	}

	self->printf("OK\n");
	self->printf("Restore default configuration...\n");

	// Configure sensor
	lis2mdl_reset_set(&self->ctx, PROPERTY_ENABLE);
	self->delay(500);

	/* Bounded. An unbounded do/while here hung forever whenever the I2C reads
	 * failed: lis2mdl_reset_get leaves self->rst untouched on error, so a
	 * stale 1 never clears. ~500ms of headroom past the 500ms above. */
	for (int i = 0; i < RESET_POLL_TRIES; i++) {
		lis2mdl_reset_get(&self->ctx, &self->rst);
		if (!self->rst) {
			break;
		}
		self->delay(5);
	}
	if (self->rst) {
		self->printf("LIS2MDL: reset never cleared\n");
		return 0;
	}

	self->printf("Reset\n");

	/* Enable Block Data Update */
	lis2mdl_block_data_update_set(&self->ctx, PROPERTY_ENABLE);

	/* Set Output Data Rate */
	lis2mdl_data_rate_set(&self->ctx, LIS2MDL_ODR_20Hz);


	lis2mdl_operating_mode_set(&self->ctx, LIS2MDL_CONTINUOUS_MODE);
	/* Low Pass Filter */
	// lis2mdl_low_pass_bandwidth_set

	return 1;
}
