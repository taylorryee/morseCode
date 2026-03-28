#ifndef GYROSCOPE_APP_H
#define GYROSCOPE_APP_H

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include <string.h>

// I2C configuration constants
#define I2C_MASTER_SCL_IO           8    // GPIO for SCL line
#define I2C_MASTER_SDA_IO           10   // GPIO for SDA line
#define I2C_MASTER_NUM              I2C_NUM_0
#define I2C_MASTER_FREQ_HZ          400000
#define ICM42670_ADDR               0x68 // I2C address of ICM-42670-P

// Gyroscope registers
#define GYRO_CONFIG0                0x20
#define GYRO_CONFIG1                0x23
#define GYRO_DATA_X1                0x11
#define GYRO_DATA_X0                0x12
#define GYRO_DATA_Y1                0x13
#define GYRO_DATA_Y0                0x14

// Initializes the I2C master for communication
void i2c_master_init();

// Writes a byte to a specific register on the ICM-42670-P sensor
esp_err_t i2c_write_byte(uint8_t reg_addr, uint8_t data);

// Reads a 16-bit word (two bytes) from a specified register for gyroscope data
int16_t i2c_read_word(uint8_t reg_addr);

// Configures the gyroscope settings
void configure_gyroscope();

// Reads and logs raw gyroscope data for X and Y axes
void print_raw_data();

// Detects tilt direction based on gyroscope X and Y data and logs it
//void detect_tilt();
const char* detect_tilt();
int16_t rawx();
int16_t rawy();

#endif // GYROSCOPE_APP_H

