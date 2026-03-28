/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_bt.h"
#include "gyro.h"
#include "esp_hidd_prf_api.h"
#include "esp_bt_defs.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_gatt_defs.h"
#include "esp_bt_main.h"
#include "esp_bt_device.h"
#include "driver/gpio.h"
#include "hid_dev.h"



#define HID_DEMO_TAG "HID_DEMO"


static uint16_t hid_conn_id = 0;
static bool sec_conn = false;
static bool send_volum_up = false;
#define CHAR_DECLARATION_SIZE   (sizeof(uint8_t))

static void hidd_event_callback(esp_hidd_cb_event_t event, esp_hidd_cb_param_t *param);

#define HIDD_DEVICE_NAME            "HID"
static uint8_t hidd_service_uuid128[] = {

    0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80, 0x00, 0x10, 0x00, 0x00, 0x12, 0x18, 0x00, 0x00,
};

static esp_ble_adv_data_t hidd_adv_data = {
    .set_scan_rsp = false,
    .include_name = true,
    .include_txpower = true,
    .min_interval = 0x0006, 
    .max_interval = 0x0010, 
    .appearance = 0x03c0,       
    .manufacturer_len = 0,
    .p_manufacturer_data =  NULL,
    .service_data_len = 0,
    .p_service_data = NULL,
    .service_uuid_len = sizeof(hidd_service_uuid128),
    .p_service_uuid = hidd_service_uuid128,
    .flag = 0x6,
};

static esp_ble_adv_params_t hidd_adv_params = {
    .adv_int_min        = 0x20,
    .adv_int_max        = 0x30,
    .adv_type           = ADV_TYPE_IND,
    .own_addr_type      = BLE_ADDR_TYPE_PUBLIC,

    .channel_map        = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};


static void hidd_event_callback(esp_hidd_cb_event_t event, esp_hidd_cb_param_t *param)
{
    switch(event) {
        case ESP_HIDD_EVENT_REG_FINISH: {
            if (param->init_finish.state == ESP_HIDD_INIT_OK) {

                esp_ble_gap_set_device_name(HIDD_DEVICE_NAME);
                esp_ble_gap_config_adv_data(&hidd_adv_data);

            }
            break;
        }
        case ESP_BAT_EVENT_REG: {
            break;
        }
        case ESP_HIDD_EVENT_DEINIT_FINISH:
	     break;
		case ESP_HIDD_EVENT_BLE_CONNECT: {
            ESP_LOGI(HID_DEMO_TAG, "ESP_HIDD_EVENT_BLE_CONNECT");
            hid_conn_id = param->connect.conn_id;
            break;
        }
        case ESP_HIDD_EVENT_BLE_DISCONNECT: {
            sec_conn = false;
            ESP_LOGI(HID_DEMO_TAG, "ESP_HIDD_EVENT_BLE_DISCONNECT");
            esp_ble_gap_start_advertising(&hidd_adv_params);
            break;
        }
        case ESP_HIDD_EVENT_BLE_VENDOR_REPORT_WRITE_EVT: {
            ESP_LOGI(HID_DEMO_TAG, "%s, ESP_HIDD_EVENT_BLE_VENDOR_REPORT_WRITE_EVT", __func__);
            ESP_LOG_BUFFER_HEX(HID_DEMO_TAG, param->vendor_write.data, param->vendor_write.length);
            break;
        }
        case ESP_HIDD_EVENT_BLE_LED_REPORT_WRITE_EVT: {
            ESP_LOGI(HID_DEMO_TAG, "ESP_HIDD_EVENT_BLE_LED_REPORT_WRITE_EVT");
            ESP_LOG_BUFFER_HEX(HID_DEMO_TAG, param->led_write.data, param->led_write.length);
            break;
        }
        default:
            break;
    }
    return;
}

static void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param)
{
    switch (event) {
    case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
        esp_ble_gap_start_advertising(&hidd_adv_params);
        break;
     case ESP_GAP_BLE_SEC_REQ_EVT:
        for(int i = 0; i < ESP_BD_ADDR_LEN; i++) {
             ESP_LOGD(HID_DEMO_TAG, "%x:",param->ble_security.ble_req.bd_addr[i]);
        }
        esp_ble_gap_security_rsp(param->ble_security.ble_req.bd_addr, true);
	 break;
     case ESP_GAP_BLE_AUTH_CMPL_EVT:
        sec_conn = true;
        esp_bd_addr_t bd_addr;
        memcpy(bd_addr, param->ble_security.auth_cmpl.bd_addr, sizeof(esp_bd_addr_t));
        ESP_LOGI(HID_DEMO_TAG, "remote BD_ADDR: %08x%04x",\
                (bd_addr[0] << 24) + (bd_addr[1] << 16) + (bd_addr[2] << 8) + bd_addr[3],
                (bd_addr[4] << 8) + bd_addr[5]);
        ESP_LOGI(HID_DEMO_TAG, "address type = %d", param->ble_security.auth_cmpl.addr_type);
        ESP_LOGI(HID_DEMO_TAG, "pair status = %s",param->ble_security.auth_cmpl.success ? "success" : "fail");
        if(!param->ble_security.auth_cmpl.success) {
            ESP_LOGE(HID_DEMO_TAG, "fail reason = 0x%x",param->ble_security.auth_cmpl.fail_reason);
        }
        break;
    default:
        break;
    }
}
/*void hid_demo_task(void *pvParameters)
{
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    while(1) {
        vTaskDelay(2000 / portTICK_PERIOD_MS);
        if (sec_conn) {
            ESP_LOGI(HID_DEMO_TAG, "Move the mouse left to right");

            // Move the mouse cursor to the right
            for (int i = 0; i < 50; i++) {
                esp_hidd_send_mouse_value(hid_conn_id, 5, 0, 0);
                vTaskDelay(20 / portTICK_PERIOD_MS);
            }

            // Pause for 5 seconds
            vTaskDelay(5000 / portTICK_PERIOD_MS);
        }
    }
}*/

/*void hid_demo_task(void *pvParameters)
{
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    while(1) {
        vTaskDelay(2000 / portTICK_PERIOD_MS);
        if (sec_conn) {
            ESP_LOGI(HID_DEMO_TAG, "Send the volume");
            send_volum_up = true;
            //uint8_t key_vaule = {HID_KEY_A};
            //esp_hidd_send_keyboard_value(hid_conn_id, 0, &key_vaule, 1);
            esp_hidd_send_consumer_value(hid_conn_id, HID_CONSUMER_VOLUME_UP, true);
            vTaskDelay(3000 / portTICK_PERIOD_MS);
            if (send_volum_up) {
                send_volum_up = false;
                esp_hidd_send_consumer_value(hid_conn_id, HID_CONSUMER_VOLUME_UP, false);
                esp_hidd_send_consumer_value(hid_conn_id, HID_CONSUMER_VOLUME_DOWN, true);
                vTaskDelay(3000 / portTICK_PERIOD_MS);
                esp_hidd_send_consumer_value(hid_conn_id, HID_CONSUMER_VOLUME_DOWN, false);
            }
        }
    }
}*/

void hid_demo_task(void *pvParameters)
{
    vTaskDelay(1000 / portTICK_PERIOD_MS); // Initial delay of 1 second
    while (1) {
        vTaskDelay(5000 / portTICK_PERIOD_MS); // Wait for 5 seconds
        
        if (sec_conn) { // Check if device is securely connected
            ESP_LOGI(HID_DEMO_TAG, "Moving mouse left to right");

            // Move mouse right
            esp_hidd_send_mouse_value(hid_conn_id, 0, 10, 0); // Move right by 10 units
            vTaskDelay(100 / portTICK_PERIOD_MS); // Small delay between movements
            
            // Move mouse left
            esp_hidd_send_mouse_value(hid_conn_id, 0, -10, 0); // Move left by 10 units
            vTaskDelay(100 / portTICK_PERIOD_MS); // Small delay between movements
        }
    }
}

/*void app_main(void)
{
    esp_err_t ret;

    // Initialize NVS.
    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK( ret );

    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));

    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ret = esp_bt_controller_init(&bt_cfg);
    if (ret) {
        ESP_LOGE(HID_DEMO_TAG, "%s initialize controller failed", __func__);
        return;
    }

    ret = esp_bt_controller_enable(ESP_BT_MODE_BLE);
    if (ret) {
        ESP_LOGE(HID_DEMO_TAG, "%s enable controller failed", __func__);
        return;
    }

    ret = esp_bluedroid_init();
    if (ret) {
        ESP_LOGE(HID_DEMO_TAG, "%s init bluedroid failed", __func__);
        return;
    }
ret = esp_bluedroid_enable();
    if (ret) {
        ESP_LOGE(HID_DEMO_TAG, "%s init bluedroid failed", __func__);
        return;
    }

    if((ret = esp_hidd_profile_init()) != ESP_OK) {
        ESP_LOGE(HID_DEMO_TAG, "%s init bluedroid failed", __func__);
    }

    ///register the callback function to the gap module
    esp_ble_gap_register_callback(gap_event_handler);
    esp_hidd_register_callbacks(hidd_event_callback);


    esp_ble_auth_req_t auth_req = ESP_LE_AUTH_BOND;     //bonding with peer device after authentication
    esp_ble_io_cap_t iocap = ESP_IO_CAP_NONE;           //set the IO capability to No output No input
    uint8_t key_size = 16;      //the key size should be 7~16 bytes
    uint8_t init_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    uint8_t rsp_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    esp_ble_gap_set_security_param(ESP_BLE_SM_AUTHEN_REQ_MODE, &auth_req, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_IOCAP_MODE, &iocap, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_MAX_KEY_SIZE, &key_size, sizeof(uint8_t));

    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_INIT_KEY, &init_key, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_RSP_KEY, &rsp_key, sizeof(uint8_t));

    i2c_master_init();
    configure_gyroscope();



   while (1) {
    const char* direction = detect_tilt(); // Get the tilt direction as a string
    int x_delta = 0;
    int y_delta = 0;

    // Set x_delta and y_delta based on the tilt direction
    if (strcmp(direction, "LEFT") == 0) {
        x_delta = -10;  // Move left
    } else if (strcmp(direction, "RIGHT") == 0) {
        x_delta = 10;   // Move right
    } else if (strcmp(direction, "FORWARD") == 0) {
        y_delta = -10;  // Move up
    } else if (strcmp(direction, "BACKWARD") == 0) {
        y_delta = 10;   // Move down
    } else if (strcmp(direction, "LEFT FORWARD") == 0) {
        x_delta = -10;
        y_delta = -10;  // Move diagonally left and up
    } else if (strcmp(direction, "LEFT BACKWARD") == 0) {
        x_delta = -10;
        y_delta = 10;   // Move diagonally left and down
    } else if (strcmp(direction, "RIGHT FORWARD") == 0) {
        x_delta = 10;
        y_delta = -10;  // Move diagonally right and up
    } else if (strcmp(direction, "RIGHT BACKWARD") == 0) {
        x_delta = 10;
        y_delta = 10;   // Move diagonally right and down
    }

    // If connected and a movement is needed, send the mouse movement command
    if (sec_conn ) {
        esp_hidd_send_mouse_value(hid_conn_id, x_delta, y_delta, 0);
    }
    

    vTaskDelay(50 / portTICK_PERIOD_MS); // Delay to control polling rate
     esp_hidd_send_mouse_value(hid_conn_id, 0, 0, 1);  // Mouse click down
            esp_hidd_send_mouse_value(hid_conn_id, 0, 0, 0);  // Mouse click release
}

}*/

/*void tilt_mouse_task(void *pvParameters) {
    int8_t x_delta = 5, y_delta = 5;
    int a_x = 1, a_y = 1;
    TickType_t left_start_time = 0, right_start_time = 0;
    bool is_left_set = false, is_right_set = false;

    vTaskDelay(1000 / portTICK_PERIOD_MS);

    while (true) {
        vTaskDelay(10 / portTICK_PERIOD_MS); // Adjust for responsiveness

        if (sec_conn) {
            const char *direction = detect_tilt();

            int8_t delta_x = 0, delta_y = 0;

            // X-axis: LEFT or RIGHT with inclination levels and acceleration
            if (strstr(direction, "LEFT")) {
                if (!is_left_set) {
                    is_left_set = true;
                    left_start_time = xTaskGetTickCount();
                    a_x = 1; // Reset acceleration factor for left direction
                }
                TickType_t time_inclined = xTaskGetTickCount() - left_start_time;
                a_x = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_x = -x_delta * a_x;
            } else if (strstr(direction, "RIGHT")) {
                if (!is_right_set) {
                    is_right_set = true;
                    right_start_time = xTaskGetTickCount();
                    a_x = 1; // Reset acceleration factor for right direction
                }
                TickType_t time_inclined = xTaskGetTickCount() - right_start_time;
                a_x = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_x = x_delta * a_x;
            } else {
                is_left_set = is_right_set = false;
            }

            // Y-axis: FORWARD or BACKWARD with inclination levels and acceleration
            if (strstr(direction, "FORWARD")) {
                a_y = strstr(direction, "A_LOT_FORWARD") ? 3 : 1;
                delta_y = -y_delta * a_y;
            } else if (strstr(direction, "BACKWARD")) {
                a_y = strstr(direction, "A_LOT_BACKWARD") ? 3 : 1;
                delta_y = y_delta * a_y;
            }

            if (delta_x != 0 || delta_y != 0) {
                esp_hidd_send_mouse_value(hid_conn_id, delta_x, delta_y, 0);
                ESP_LOGI(HID_DEMO_TAG, "Mouse moved: X = %d, Y = %d", delta_x, delta_y);
            }
        }
    }
}*/

/*void tilt_mouse_task(void *pvParameters) {
    int8_t x_delta = 5, y_delta = 5;
    int a_x = 1, a_y = 1;
    TickType_t left_start_time = 0, right_start_time = 0;
    bool is_left_set = false, is_right_set = false;

    vTaskDelay(1000 / portTICK_PERIOD_MS);

    while (true) {
        vTaskDelay(10 / portTICK_PERIOD_MS); // Adjust for responsiveness

        if (sec_conn) {
            const char *direction = detect_tilt();

            int8_t delta_x = 0, delta_y = 0;

            // X-axis: LEFT or RIGHT with inclination levels and acceleration
            if (strstr(direction, "LEFT")) {
                if (!is_left_set) {
                    is_left_set = true;
                    left_start_time = xTaskGetTickCount();
                    a_x = 1; // Reset acceleration factor for left direction
                }
                TickType_t time_inclined = xTaskGetTickCount() - left_start_time;
                a_x = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_x = -x_delta * a_x;
            } else if (strstr(direction, "RIGHT")) {
                if (!is_right_set) {
                    is_right_set = true;
                    right_start_time = xTaskGetTickCount();
                    a_x = 1; // Reset acceleration factor for right direction
                }
                TickType_t time_inclined = xTaskGetTickCount() - right_start_time;
                a_x = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_x = x_delta * a_x;
            } else {
                is_left_set = is_right_set = false;
            }

            // Y-axis: FORWARD or BACKWARD with inclination levels and acceleration
            if (strstr(direction, "FORWARD")) {
                a_y = strstr(direction, "A_LOT_FORWARD") ? 3 : 1;
                delta_y = -y_delta * a_y;
            } else if (strstr(direction, "BACKWARD")) {
                a_y = strstr(direction, "A_LOT_BACKWARD") ? 3 : 1;
                delta_y = y_delta * a_y;
            }

            if (delta_x != 0 || delta_y != 0) {
                esp_hidd_send_mouse_value(hid_conn_id, delta_x, delta_y, 0);
                ESP_LOGI(HID_DEMO_TAG, "Mouse moved: X = %d, Y = %d", delta_x, delta_y);
            }
        }
    }
}*/
/*void tilt_mouse_task(void *pvParameters) {
    int8_t x_delta = 5, y_delta = 5;
    int a_x = 1, a_y = 1;
    TickType_t left_start_time = 0, right_start_time = 0, forward_start_time = 0, backward_start_time = 0;
    TickType_t right_forward_start_time = 0, left_forward_start_time = 0, right_backward_start_time = 0, left_backward_start_time = 0;
    bool is_left_set = false, is_right_set = false, is_forward_set = false, is_backward_set = false;
    bool is_right_forward_set = false, is_left_forward_set = false, is_right_backward_set = false, is_left_backward_set = false;

    vTaskDelay(1000 / portTICK_PERIOD_MS);

    while (true) {
        vTaskDelay(10 / portTICK_PERIOD_MS); // Adjust for responsiveness

        if (sec_conn) {
            const char *direction = detect_tilt();

            int8_t delta_x = 0, delta_y = 0;

            // Handle all directions in a single if-else block
            if (strstr(direction, "LEFT")) {
                if (!is_left_set) {
                    is_left_set = true;
                    left_start_time = xTaskGetTickCount();
                    a_x = 1; // Reset acceleration for left direction
                }
                TickType_t time_inclined = xTaskGetTickCount() - left_start_time;
                a_x = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_x = -x_delta * a_x;
            } else if (strstr(direction, "RIGHT")) {
                if (!is_right_set) {
                    is_right_set = true;
                    right_start_time = xTaskGetTickCount();
                    a_x = 1; // Reset acceleration for right direction
                }
                TickType_t time_inclined = xTaskGetTickCount() - right_start_time;
                a_x = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_x = x_delta * a_x;
            } else if (strstr(direction, "FORWARD")) {
                if (!is_forward_set) {
                    is_forward_set = true;
                    forward_start_time = xTaskGetTickCount();
                    a_y = 1; // Reset acceleration for forward direction
                }
                TickType_t time_inclined = xTaskGetTickCount() - forward_start_time;
                a_y = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_y = -y_delta * a_y;
            } else if (strstr(direction, "BACKWARD")) {
                if (!is_backward_set) {
                    is_backward_set = true;
                    backward_start_time = xTaskGetTickCount();
                    a_y = 1; // Reset acceleration for backward direction
                }
                TickType_t time_inclined = xTaskGetTickCount() - backward_start_time;
                a_y = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_y = y_delta * a_y;
            } else if (strstr(direction, "RIGHT FORWARD")) {
                if (!is_right_forward_set) {
                    is_right_forward_set = true;
                    right_forward_start_time = xTaskGetTickCount();
                    a_x = a_y = 1; // Reset acceleration for right forward
                }
                TickType_t time_inclined = xTaskGetTickCount() - right_forward_start_time;
                a_x = a_y = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_x = x_delta * a_x;
                delta_y = -y_delta * a_y;
            } else if (strstr(direction, "LEFT FORWARD")) {
                if (!is_left_forward_set) {
                    is_left_forward_set = true;
                    left_forward_start_time = xTaskGetTickCount();
                    a_x = a_y = 1; // Reset acceleration for left forward
                }
                TickType_t time_inclined = xTaskGetTickCount() - left_forward_start_time;
                a_x = a_y = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_x = -x_delta * a_x;
                delta_y = -y_delta * a_y;
            } else if (strstr(direction, "LEFT BACKWARD")) {
                if (!is_left_backward_set) {
                    is_left_backward_set = true;
                    left_backward_start_time = xTaskGetTickCount();
                    a_x = a_y = 1; // Reset acceleration for left backward
                }
                TickType_t time_inclined = xTaskGetTickCount() - left_backward_start_time;
                a_x = a_y = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_x = -x_delta * a_x;
                delta_y = y_delta * a_y;
            } else if (strstr(direction, "RIGHT BACKWARD")) {
                if (!is_right_backward_set) {
                    is_right_backward_set = true;
                    right_backward_start_time = xTaskGetTickCount();
                    a_x = a_y = 1; // Reset acceleration for right backward
                }
                TickType_t time_inclined = xTaskGetTickCount() - right_backward_start_time;
                a_x = a_y = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_x = x_delta * a_x;
                delta_y = y_delta * a_y;
            } else {
                // Reset all directional flags if no direction is detected
                is_left_set = is_right_set = is_forward_set = is_backward_set = false;
                is_right_forward_set = is_left_forward_set = is_right_backward_set = is_left_backward_set = false;
            }

            // Send mouse movement if there is any tilt detected
            if (delta_x != 0 || delta_y != 0) {
                esp_hidd_send_mouse_value(hid_conn_id, delta_x, delta_y, 0);
                ESP_LOGI(HID_DEMO_TAG, "Mouse moved: X = %d, Y = %d", delta_x, delta_y);
                 vTaskDelay(100 / portTICK_PERIOD_MS);
            }
        }
    }
}*/


 //esp_hidd_send_mouse_value(hid_conn_id, 0x01,0,0) //click mouse


/*void tilt_mouse_task(void *pvParameters) {
    int8_t x_delta = 5, y_delta = 5;
    int a_x = 1, a_y = 1;
    TickType_t left_start_time = 0, right_start_time = 0, forward_start_time = 0, backward_start_time = 0;
    bool is_left_set = false, is_right_set = false, is_forward_set = false, is_backward_set = false;

    vTaskDelay(1000 / portTICK_PERIOD_MS);

    while (true) {
        vTaskDelay(10 / portTICK_PERIOD_MS); // Adjust for responsiveness

        if (sec_conn) {
            const char *direction = detect_tilt();

            int8_t delta_x = 0, delta_y = 0;

            // X-axis: LEFT or RIGHT with inclination levels and acceleration
            if (strstr(direction, "LEFT")) {
                if (!is_left_set) {
                    is_left_set = true;
                    left_start_time = xTaskGetTickCount();
                    a_x = 1; // Reset acceleration factor for left direction
                }
                TickType_t time_inclined = xTaskGetTickCount() - left_start_time;
                a_x = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_x = -x_delta * a_x;
            } else if (strstr(direction, "RIGHT")) {
                if (!is_right_set) {
                    is_right_set = true;
                    right_start_time = xTaskGetTickCount();
                    a_x = 1; // Reset acceleration factor for right direction
                }
                TickType_t time_inclined = xTaskGetTickCount() - right_start_time;
                a_x = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_x = x_delta * a_x;
            } else {
                is_left_set = is_right_set = false;
            }

            // Y-axis: FORWARD or BACKWARD with inclination levels and acceleration
            if (strstr(direction, "FORWARD")) {
                if (!is_forward_set) {
                    is_forward_set = true;
                    forward_start_time = xTaskGetTickCount();
                    a_y = 1; // Reset acceleration factor for forward direction
                }
                TickType_t time_inclined = xTaskGetTickCount() - forward_start_time;
                a_y = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_y = -y_delta * a_y;
            } else if (strstr(direction, "BACKWARD")) {
                if (!is_backward_set) {
                    is_backward_set = true;
                    backward_start_time = xTaskGetTickCount();
                    a_y = 1; // Reset acceleration factor for backward direction
                }
                TickType_t time_inclined = xTaskGetTickCount() - backward_start_time;
                a_y = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_y = y_delta * a_y;
            } else {
                is_forward_set = is_backward_set = false;
            }

            // Send mouse movement if there is any tilt detected
            if (delta_x != 0 || delta_y != 0) {
                esp_hidd_send_mouse_value(hid_conn_id, delta_x, delta_y, 0);
                ESP_LOGI(HID_DEMO_TAG, "Mouse moved: X = %d, Y = %d", delta_x, delta_y);
            }
        }
    }
}*/

/*void tilt_mouse_task(void *pvParameters) {
    int8_t x_delta = 5, y_delta = 5;
    int a_x = 1, a_y = 1;
    TickType_t left_start_time = 0, right_start_time = 0, forward_start_time = 0, backward_start_time = 0;
    bool is_left_set = false, is_right_set = false, is_forward_set = false, is_backward_set = false;

    vTaskDelay(1000 / portTICK_PERIOD_MS);

    while (true) {
        vTaskDelay(10 / portTICK_PERIOD_MS); // Adjust for responsiveness

        if (sec_conn) {
            const char *direction = detect_tilt();

            int8_t delta_x = 0, delta_y = 0;

            // Handle LEFT or RIGHT with acceleration
            if (strstr(direction, "LEFT")) {
                if (!is_left_set) {
                    is_left_set = true;
                    left_start_time = xTaskGetTickCount();
                    a_x = 1; // Reset acceleration for left
                }
                TickType_t time_inclined = xTaskGetTickCount() - left_start_time;
                a_x = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_x = -x_delta * a_x;
            } else if (strstr(direction, "RIGHT")) {
                if (!is_right_set) {
                    is_right_set = true;
                    right_start_time = xTaskGetTickCount();
                    a_x = 1; // Reset acceleration for right
                }
                TickType_t time_inclined = xTaskGetTickCount() - right_start_time;
                a_x = time_inclined >= pdMS_TO_TICKS(50) ? 3 : (time_inclined >= pdMS_TO_TICKS(10) ? 2 : 1);
                delta_x = x_delta * a_x;
            } 

            // Handle diagonal directions
            if (strstr(direction, "RIGHT FORWARD")) {
                delta_x = x_delta * a_x;
                delta_y = -y_delta * a_y;
            } else if (strstr(direction, "LEFT FORWARD")) {
                delta_x = -x_delta * a_x;
                delta_y = -y_delta * a_y;
            } else if (strstr(direction, "LEFT BACKWARD")) {
                delta_x = -x_delta * a_x;
                delta_y = y_delta * a_y;
            } else if (strstr(direction, "RIGHT BACKWARD")) {
                delta_x = x_delta * a_x;
                delta_y = y_delta * a_y;
            } else {
                // Reset acceleration factors if no direction is set
                is_left_set = is_right_set = is_forward_set = is_backward_set = false;
            }

            // Send mouse movement if there is any tilt detected
            if (delta_x != 0 || delta_y != 0) {
                esp_hidd_send_mouse_value(hid_conn_id, delta_x, delta_y, 0);
                ESP_LOGI(HID_DEMO_TAG, "Mouse moved: X = %d, Y = %d", delta_x, delta_y);
            }
        }
    }
}*/

    void app_main(void)
{
    esp_err_t ret;

    // Initialize NVS.
    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK( ret );

    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));

    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ret = esp_bt_controller_init(&bt_cfg);
    if (ret) {
        ESP_LOGE(HID_DEMO_TAG, "%s initialize controller failed", __func__);
        return;
    }

    ret = esp_bt_controller_enable(ESP_BT_MODE_BLE);
    if (ret) {
        ESP_LOGE(HID_DEMO_TAG, "%s enable controller failed", __func__);
        return;
    }

    ret = esp_bluedroid_init();
    if (ret) {
        ESP_LOGE(HID_DEMO_TAG, "%s init bluedroid failed", __func__);
        return;
    }

    ret = esp_bluedroid_enable();
    if (ret) {
        ESP_LOGE(HID_DEMO_TAG, "%s init bluedroid failed", __func__);
        return;
    }

    if((ret = esp_hidd_profile_init()) != ESP_OK) {
        ESP_LOGE(HID_DEMO_TAG, "%s init bluedroid failed", __func__);
    }

    ///register the callback function to the gap module
    esp_ble_gap_register_callback(gap_event_handler);
    esp_hidd_register_callbacks(hidd_event_callback);

    /* set the security iocap & auth_req & key size & init key response key parameters to the stack*/
    esp_ble_auth_req_t auth_req = ESP_LE_AUTH_BOND;     //bonding with peer device after authentication
    esp_ble_io_cap_t iocap = ESP_IO_CAP_NONE;           //set the IO capability to No output No input
    uint8_t key_size = 16;      //the key size should be 7~16 bytes
    uint8_t init_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    uint8_t rsp_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    esp_ble_gap_set_security_param(ESP_BLE_SM_AUTHEN_REQ_MODE, &auth_req, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_IOCAP_MODE, &iocap, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_MAX_KEY_SIZE, &key_size, sizeof(uint8_t));
    /* If your BLE device act as a Slave, the init_key means you hope which types of key of the master should distribute to you,
    and the response key means which key you can distribute to the Master;
    If your BLE device act as a master, the response key means you hope which types of key of the slave should distribute to you,
    and the init key means which key you can distribute to the slave. */
    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_INIT_KEY, &init_key, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_RSP_KEY, &rsp_key, sizeof(uint8_t));


    const int deadzone = 1400; // Define deadzone threshold for ignoring small movements
    vTaskDelay(1000 / portTICK_PERIOD_MS); // Initial delay of 1 second
        i2c_master_init();
    configure_gyroscope();

    while (1) {

        print_raw_data();
        if (sec_conn) { // Check if device is securely connected
            int16_t x_val = rawx(); // Read raw X-axis data
            int16_t y_val = rawy(); // Read raw Y-axis data

            int8_t x_move = 0; // Initialize movement variables
            int8_t y_move = 0;

            // Determine X-axis movement
            if (x_val > deadzone) {
                x_move +=20; // Move right
            } else if (x_val < -deadzone) {
                x_move +=-20; // Move left
            }

            // Determine Y-axis movement
            if (y_val > deadzone) {
                y_move += 20; // Move down
            } else if (y_val < -deadzone) {
                y_move += -20; // Move up
            }

            // Only send movement if there is an X or Y change
            if (x_move != 0 || y_move != 0) {
                esp_hidd_send_mouse_value(hid_conn_id,0, x_move, y_move);
                ESP_LOGI(HID_DEMO_TAG, "Mouse moved by X: %d, Y: %d", x_move, y_move);
            }
             

            vTaskDelay(100 / portTICK_PERIOD_MS); // Delay to control polling rate
        } else {
            vTaskDelay(500 / portTICK_PERIOD_MS); // Wait before retrying if not connected
        }
        
    }
}



/*void app_main(void) {
    esp_err_t ret;

    // Initialize NVS.
    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));

    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ret = esp_bt_controller_init(&bt_cfg);
    if (ret) {
        ESP_LOGE(HID_DEMO_TAG, "%s initialize controller failed", __func__);
        return;
    }

    ret = esp_bt_controller_enable(ESP_BT_MODE_BLE);
    if (ret) {
        ESP_LOGE(HID_DEMO_TAG, "%s enable controller failed", __func__);
        return;
    }

    ret = esp_bluedroid_init();
    if (ret) {
        ESP_LOGE(HID_DEMO_TAG, "%s init bluedroid failed", __func__);
        return;
    }

    ret = esp_bluedroid_enable();
    if (ret) {
        ESP_LOGE(HID_DEMO_TAG, "%s enable bluedroid failed", __func__);
        return;
    }

    if ((ret = esp_hidd_profile_init()) != ESP_OK) {
        ESP_LOGE(HID_DEMO_TAG, "%s init hidd profile failed", __func__);
    }

    // Register the callback function for GAP events
    esp_ble_gap_register_callback(gap_event_handler);
    esp_hidd_register_callbacks(hidd_event_callback);

    // Set BLE security parameters
    esp_ble_auth_req_t auth_req = ESP_LE_AUTH_BOND;
    esp_ble_io_cap_t iocap = ESP_IO_CAP_NONE;
    uint8_t key_size = 16;
    uint8_t init_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    uint8_t rsp_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    esp_ble_gap_set_security_param(ESP_BLE_SM_AUTHEN_REQ_MODE, &auth_req, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_IOCAP_MODE, &iocap, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_MAX_KEY_SIZE, &key_size, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_INIT_KEY, &init_key, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_RSP_KEY, &rsp_key, sizeof(uint8_t));

    // Initialize I2C and configure the gyroscope
    i2c_master_init();
    configure_gyroscope();

    // Create a task for tilt-based mouse control
    xTaskCreate(tilt_mouse_task, "tilt_mouse_task", 2048, NULL, 5, NULL);
}*/


/*void app_main(void) {
    esp_err_t ret;

    // Initialize NVS for BLE pairing
    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Bluetooth Controller and HID Initialization
    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bt_controller_init(&bt_cfg));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_BLE));
    ESP_ERROR_CHECK(esp_bluedroid_init());
    ESP_ERROR_CHECK(esp_bluedroid_enable());
    ESP_ERROR_CHECK(esp_hidd_profile_init());

    esp_ble_gap_register_callback(gap_event_handler);
    esp_hidd_register_callbacks(hidd_event_callback);

    // Security settings
    esp_ble_auth_req_t auth_req = ESP_LE_AUTH_BOND;
    esp_ble_io_cap_t iocap = ESP_IO_CAP_NONE;
    uint8_t key_size = 16;
    uint8_t init_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    uint8_t rsp_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    esp_ble_gap_set_security_param(ESP_BLE_SM_AUTHEN_REQ_MODE, &auth_req, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_IOCAP_MODE, &iocap, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_MAX_KEY_SIZE, &key_size, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_INIT_KEY, &init_key, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_RSP_KEY, &rsp_key, sizeof(uint8_t));


    i2c_master_init();
    configure_gyroscope();

    int x_delta = 0, y_delta = 0;
    TickType_t last_click_time = xTaskGetTickCount();


    while (1) {
        detect_tilt(&x_delta, &y_delta); // Use gyroscope functions to set x and y movement deltas

        // If connected and tilt is detected, move the mouse accordingly
        if (sec_conn && (x_delta != 0 || y_delta != 0)) {
            esp_hidd_send_mouse_value(hid_conn_id, x_delta, y_delta, 0);
        }

        
        if (xTaskGetTickCount() - last_click_time >= pdMS_TO_TICKS(5000)) {
            esp_hidd_send_mouse_value(hid_conn_id, 0, 0, 1);  // Mouse click down
            esp_hidd_send_mouse_value(hid_conn_id, 0, 0, 0);  // Mouse click release
            last_click_time = xTaskGetTickCount();
        }

        vTaskDelay(50 / portTICK_PERIOD_MS);
    }
}*/
