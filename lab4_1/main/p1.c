/*
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include <string.h>
// I2C configuration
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
#define GYRO_DATA_Z1                0x15
#define GYRO_DATA_Z0                0x16

// Function to initialize I2C
void i2c_master_init() {
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_MASTER_FREQ_HZ
    };
    i2c_param_config(I2C_MASTER_NUM, &conf);
    i2c_driver_install(I2C_MASTER_NUM, conf.mode, 0, 0, 0);
}

// Function to write to a register
esp_err_t i2c_write_byte(uint8_t reg_addr, uint8_t data) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (ICM42670_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg_addr, true);
    i2c_master_write_byte(cmd, data, true);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_MASTER_NUM, cmd, 1000 / portTICK_PERIOD_MS);
    i2c_cmd_link_delete(cmd);
    return ret;
}

// Function to read two bytes from a register (for 16-bit gyroscope data)
int16_t i2c_read_word(uint8_t reg_addr) {
    uint8_t msb, lsb;
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (ICM42670_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg_addr, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (ICM42670_ADDR << 1) | I2C_MASTER_READ, true);
    i2c_master_read_byte(cmd, &msb, I2C_MASTER_ACK);
    i2c_master_read_byte(cmd, &lsb, I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    i2c_master_cmd_begin(I2C_MASTER_NUM, cmd, 1000 / portTICK_PERIOD_MS);
    i2c_cmd_link_delete(cmd);
    return (msb << 8) | lsb;
}

// Function to configure the gyroscope
void configure_gyroscope() {
	i2c_write_byte(0x1F,0x0F);
    // Configure GYRO_CONFIG0: Set full-scale to ±1000 dps, ODR to 100 Hz
    i2c_write_byte(GYRO_CONFIG0, 0x66); // Adjust values as needed
    // Configure GYRO_CONFIG1: Set low-pass filter to 180 Hz
    i2c_write_byte(GYRO_CONFIG1, 0x37);
    
}
void detect_tilt() {
    int16_t y_data = i2c_read_word(GYRO_DATA_Y1);
    int16_t z_data = i2c_read_word(GYRO_DATA_X1);

    bool is_up = z_data > 500;
    bool is_down = z_data < -500;
    bool is_left = y_data > 500;
    bool is_right = y_data < -500;

    if (is_up || is_down || is_left || is_right) {
        // Construct a single message string based on the detected directions
        char message[20] = "";

        if (is_up) {
            strcat(message, "UP ");
        } else if (is_down) {
            strcat(message, "DOWN ");
        }

        if (is_left) {
            strcat(message, "LEFT");
        } else if (is_right) {
            strcat(message, "RIGHT");
        }

        // Print the final message using ESP_LOGI
        ESP_LOGI("Tilt", "%s", message);
    }
}


void print_raw_data() {
    int16_t x_data = i2c_read_word(GYRO_DATA_X1);
    int16_t y_data = i2c_read_word(GYRO_DATA_Y1);
    int16_t z_data = i2c_read_word(GYRO_DATA_Z1);

    ESP_LOGI("Raw Data", "X: %d, Y: %d, Z: %d", x_data, y_data, z_data);
}
// Main application
void app_main() {
    i2c_master_init();
    configure_gyroscope();

    while (1) {
	    print_raw_data();
        detect_tilt();
        vTaskDelay(400 / portTICK_PERIOD_MS); // Poll every 500ms
    }
}
*/


#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include <string.h>

// I2C configuration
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

// Function to initialize I2C
void i2c_master_init() {
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_MASTER_FREQ_HZ
    };
    i2c_param_config(I2C_MASTER_NUM, &conf);
    i2c_driver_install(I2C_MASTER_NUM, conf.mode, 0, 0, 0);
}

// Function to write to a register
esp_err_t i2c_write_byte(uint8_t reg_addr, uint8_t data) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (ICM42670_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg_addr, true);
    i2c_master_write_byte(cmd, data, true);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_MASTER_NUM, cmd, 1000 / portTICK_PERIOD_MS);
    i2c_cmd_link_delete(cmd);
    return ret;
}

// Function to read two bytes from a register (for 16-bit gyroscope data)
int16_t i2c_read_word(uint8_t reg_addr) {
    uint8_t msb, lsb;
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (ICM42670_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg_addr, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (ICM42670_ADDR << 1) | I2C_MASTER_READ, true);
    i2c_master_read_byte(cmd, &msb, I2C_MASTER_ACK);
    i2c_master_read_byte(cmd, &lsb, I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    i2c_master_cmd_begin(I2C_MASTER_NUM, cmd, 1000 / portTICK_PERIOD_MS);
    i2c_cmd_link_delete(cmd);
    return (msb << 8) | lsb;
}

// Function to configure the gyroscope
void configure_gyroscope() {
    i2c_write_byte(0x1F, 0x0F);
    i2c_write_byte(GYRO_CONFIG0, 0x66); // Adjust values as needed
    i2c_write_byte(GYRO_CONFIG1, 0x37);
}

// Function to read and print raw gyroscope data for X and Y only
void print_raw_data() {
    int16_t x_data = i2c_read_word(GYRO_DATA_X1);
    int16_t y_data = i2c_read_word(GYRO_DATA_Y1);

    ESP_LOGI("Raw Data", "X: %d, Y: %d", x_data, y_data);
}

// Function to detect tilt using only X and Y data
void detect_tilt() {
    int16_t x_data = i2c_read_word(GYRO_DATA_X1);
    int16_t y_data = i2c_read_word(GYRO_DATA_Y1);

    bool is_left = y_data > 750;
    bool is_right = y_data < -750;
    bool is_forward = x_data > 750;
    bool is_backward = x_data < -750;

    if (is_left || is_right || is_forward || is_backward) {
        char message[40] = "";

        if (is_left) strcat(message, "LEFT ");
        else if (is_right) strcat(message, "RIGHT ");
        if (is_forward) strcat(message, "FORWARD");
        else if (is_backward) strcat(message, "BACKWARD");

        ESP_LOGI("Tilt", "%s", message);
    }
}

// Main application
void app_main() {
    i2c_master_init();
    configure_gyroscope();

    while (1) {
        print_raw_data();
        detect_tilt();
        vTaskDelay(400 / portTICK_PERIOD_MS); // Poll every 400ms
    }
}

