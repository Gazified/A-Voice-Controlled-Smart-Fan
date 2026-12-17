/*
 * Copyright (c) 2019-2025 Sinric. All rights reserved.
 * Licensed under Creative Commons Attribution-Share Alike (CC BY-SA)
 *
 * This file is part of the SinricPro ESP-IDF component
 * (https://github.com/sinricpro/esp-idf)
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "driver/gpio.h"

#include "sinricpro.h"
#include "sinricpro_fan.h"
#include "fan_control.h"

#define RELAY_LOW_GPIO          GPIO_NUM_32
#define RELAY_MEDIUM_GPIO       GPIO_NUM_33
#define RELAY_HIGH_GPIO         GPIO_NUM_25
#define RELAY_ACTIVE_LEVEL      0
#define RELAY_INACTIVE_LEVEL    1

#define BUTTON_OFF_GPIO         GPIO_NUM_19
#define BUTTON_LOW_GPIO         GPIO_NUM_18
#define BUTTON_MEDIUM_GPIO      GPIO_NUM_5
#define BUTTON_HIGH_GPIO        GPIO_NUM_17

static const char *TAG = "fan_example";

static EventGroupHandle_t s_wifi_event_group;
#define WIFI_CONNECTED_BIT BIT0

/* Fan state */
static bool fan_power_state = false;
static int fan_speed = FAN_SPEED_OFF;
static bool sinricpro_connected = false;
static SemaphoreHandle_t s_fan_mutex;
static sinricpro_device_handle_t my_fan = NULL;

/* WiFi Event Handler */
static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                                 int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGI(TAG, "WiFi disconnected, retrying...");
        esp_wifi_connect();
        xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "Got IP:" IPSTR, IP2STR(&event->ip_info.ip));
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

static void wifi_init_sta(void)
{
    s_wifi_event_group = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                                          &wifi_event_handler, NULL, &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                                          &wifi_event_handler, NULL, &instance_got_ip));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = CONFIG_FAN_WIFI_SSID,
            .password = CONFIG_FAN_WIFI_PASSWORD,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    xEventGroupWaitBits(s_wifi_event_group, WIFI_CONNECTED_BIT, pdFALSE, pdFALSE, portMAX_DELAY);
    ESP_LOGI(TAG, "Connected to WiFi");
}

static void relay_init(void)
{
    const gpio_num_t relay_pins[] = {
        RELAY_LOW_GPIO,
        RELAY_MEDIUM_GPIO,
        RELAY_HIGH_GPIO,
    };

    for (size_t i = 0; i < sizeof(relay_pins) / sizeof(relay_pins[0]); i++) {
        ESP_ERROR_CHECK(gpio_set_level(relay_pins[i], RELAY_INACTIVE_LEVEL));
    }

    gpio_config_t relay_conf = {
        .pin_bit_mask = (1ULL << RELAY_LOW_GPIO) |
                        (1ULL << RELAY_MEDIUM_GPIO) |
                        (1ULL << RELAY_HIGH_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&relay_conf));

    ESP_LOGI(TAG, "Relay outputs initialized (GPIO 32, 33, 25)");
}

static void button_init(void)
{
    gpio_config_t button_conf = {
        .mode = GPIO_MODE_INPUT,
        .pin_bit_mask = (1ULL << BUTTON_OFF_GPIO) |
                        (1ULL << BUTTON_LOW_GPIO) |
                        (1ULL << BUTTON_MEDIUM_GPIO) |
                        (1ULL << BUTTON_HIGH_GPIO),
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&button_conf));

    ESP_LOGI(TAG, "Buttons initialized (GPIO 19, 18, 5, 17)");
}

/* Speed changes switch relays one-at-a-time, with a short break between speeds. */
static void update_fan_speed(void)
{
    ESP_ERROR_CHECK(gpio_set_level(RELAY_LOW_GPIO, RELAY_INACTIVE_LEVEL));
    ESP_ERROR_CHECK(gpio_set_level(RELAY_MEDIUM_GPIO, RELAY_INACTIVE_LEVEL));
    ESP_ERROR_CHECK(gpio_set_level(RELAY_HIGH_GPIO, RELAY_INACTIVE_LEVEL));

    if (!fan_power_state || fan_speed == FAN_SPEED_OFF) {
        ESP_LOGI(TAG, "Fan: OFF");
        return;
    }

    vTaskDelay(pdMS_TO_TICKS(100));

    gpio_num_t selected_relay =
        fan_speed == FAN_SPEED_LOW ? RELAY_LOW_GPIO :
        fan_speed == FAN_SPEED_MEDIUM ? RELAY_MEDIUM_GPIO : RELAY_HIGH_GPIO;
    ESP_ERROR_CHECK(gpio_set_level(selected_relay, RELAY_ACTIVE_LEVEL));
    ESP_LOGI(TAG, "Fan: ON, Speed: %d%%", fan_speed);
}

/* SinricPro Callbacks */
static bool on_power_state(const char *device_id, bool *state, void *user_data)
{
    ESP_LOGI(TAG, "Power: %s", *state ? "ON" : "OFF");

    xSemaphoreTake(s_fan_mutex, portMAX_DELAY);
    fan_power_state = *state;
    if (fan_power_state && fan_speed == FAN_SPEED_OFF) {
        fan_speed = FAN_SPEED_LOW;
    }
    update_fan_speed();
    xSemaphoreGive(s_fan_mutex);
    return true;
}

static bool on_power_level(const char *device_id, int *level, void *user_data)
{
    int requested_level = *level;

    xSemaphoreTake(s_fan_mutex, portMAX_DELAY);
    fan_speed = fan_control_snap_speed(requested_level);
    *level = fan_speed;
    fan_power_state = fan_speed != FAN_SPEED_OFF;
    ESP_LOGI(TAG, "Power level request: %d%% -> %d%%", requested_level, fan_speed);
    update_fan_speed();
    xSemaphoreGive(s_fan_mutex);
    return true;
}

static bool on_range_value(const char *device_id, int *range_value, void *user_data)
{
    int requested_value = *range_value;

    xSemaphoreTake(s_fan_mutex, portMAX_DELAY);
    fan_speed = fan_control_range_value_to_speed(requested_value);
    fan_power_state = fan_speed != FAN_SPEED_OFF;
    *range_value = fan_control_speed_to_range_value(fan_speed);
    ESP_LOGI(TAG, "Range request: level %d -> fan speed %d%%",
             requested_value, fan_speed);
    update_fan_speed();
    xSemaphoreGive(s_fan_mutex);
    return true;
}

static bool on_adjust_power_level(const char *device_id, int *delta, void *user_data)
{
    xSemaphoreTake(s_fan_mutex, portMAX_DELAY);
    fan_speed = fan_control_snap_speed(fan_speed + *delta);
    fan_power_state = fan_speed != FAN_SPEED_OFF;
    *delta = fan_speed;
    ESP_LOGI(TAG, "Adjust speed, new: %d%%", fan_speed);
    update_fan_speed();
    xSemaphoreGive(s_fan_mutex);
    return true;
}

static bool on_adjust_range_value(const char *device_id, int *delta, void *user_data)
{
    xSemaphoreTake(s_fan_mutex, portMAX_DELAY);
    int range_value = fan_control_speed_to_range_value(fan_speed) + *delta;
    if (range_value < 0) range_value = 0;
    if (range_value > 3) range_value = 3;

    fan_speed = fan_control_range_value_to_speed(range_value);
    fan_power_state = fan_speed != FAN_SPEED_OFF;
    *delta = range_value;
    ESP_LOGI(TAG, "Adjust range request: level %d -> fan speed %d%%",
             range_value, fan_speed);
    update_fan_speed();
    xSemaphoreGive(s_fan_mutex);
    return true;
}

static void sinricpro_event_handler(void *arg, esp_event_base_t event_base,
                                     int32_t event_id, void *event_data)
{
    if (event_base == SINRICPRO_EVENT) {
        switch (event_id) {
            case SINRICPRO_EVENT_CONNECTED:
                xSemaphoreTake(s_fan_mutex, portMAX_DELAY);
                sinricpro_connected = true;
                xSemaphoreGive(s_fan_mutex);
                ESP_LOGI(TAG, "✓ Connected to SinricPro");
                break;
            case SINRICPRO_EVENT_DISCONNECTED:
                xSemaphoreTake(s_fan_mutex, portMAX_DELAY);
                sinricpro_connected = false;
                xSemaphoreGive(s_fan_mutex);
                ESP_LOGW(TAG, "✗ Disconnected from SinricPro");
                break;
            case SINRICPRO_EVENT_ERROR:
                ESP_LOGE(TAG, "SinricPro error");
                break;
        }
    }
}

static void set_fan_preset(int speed, const char *label)
{
    xSemaphoreTake(s_fan_mutex, portMAX_DELAY);
    fan_speed = speed;
    fan_power_state = speed != FAN_SPEED_OFF;
    update_fan_speed();
    int current_speed = fan_speed;
    bool current_power_state = fan_power_state;
    bool can_sync = sinricpro_connected && my_fan != NULL;
    sinricpro_device_handle_t device = my_fan;
    xSemaphoreGive(s_fan_mutex);

    if (!can_sync) {
        ESP_LOGI(TAG, "Button selected %s; SinricPro is offline, local control still works",
                 label);
        return;
    }

    esp_err_t ret = sinricpro_fan_send_power_state_event(
        device,
        current_power_state,
        SINRICPRO_CAUSE_PHYSICAL_INTERACTION
    );
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Could not sync button state with SinricPro: %s", esp_err_to_name(ret));
    } else if (current_power_state) {
        ret = sinricpro_fan_send_power_level_event(
            device,
            current_speed,
            SINRICPRO_CAUSE_PHYSICAL_INTERACTION
        );
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "Could not sync button speed with SinricPro: %s", esp_err_to_name(ret));
        }
    }

    ret = sinricpro_fan_send_range_value_event(
        device,
        fan_control_speed_to_range_value(current_speed),
        SINRICPRO_CAUSE_PHYSICAL_INTERACTION
    );
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Could not sync button range with SinricPro: %s", esp_err_to_name(ret));
    }

    ESP_LOGI(TAG, "Button selected %s", label);
}

static void button_task(void *arg)
{
    const gpio_num_t button_pins[] = {
        BUTTON_OFF_GPIO,
        BUTTON_LOW_GPIO,
        BUTTON_MEDIUM_GPIO,
        BUTTON_HIGH_GPIO,
    };
    const int speed_presets[] = {
        FAN_SPEED_OFF,
        FAN_SPEED_LOW,
        FAN_SPEED_MEDIUM,
        FAN_SPEED_HIGH,
    };
    const char *preset_names[] = {"OFF", "LOW (33%)", "MEDIUM (66%)", "HIGH (100%)"};
    bool last_button_states[] = {true, true, true, true};

    while (1) {
        for (size_t i = 0; i < sizeof(button_pins) / sizeof(button_pins[0]); i++) {
            bool button_state = gpio_get_level(button_pins[i]);

            if (!button_state && last_button_states[i]) {
                vTaskDelay(pdMS_TO_TICKS(40));
                if (gpio_get_level(button_pins[i]) == 0) {
                    set_fan_preset(speed_presets[i], preset_names[i]);
                }
            }

            last_button_states[i] = gpio_get_level(button_pins[i]);
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "==============================================");
    ESP_LOGI(TAG, " SinricPro Fan Example");
    ESP_LOGI(TAG, " Version: %s", sinricpro_get_version());
    ESP_LOGI(TAG, "==============================================");

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    s_fan_mutex = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(s_fan_mutex != NULL ? ESP_OK : ESP_ERR_NO_MEM);
    relay_init();
    button_init();

    BaseType_t task_result = xTaskCreate(button_task, "button_task", 3072, NULL, 5, NULL);
    ESP_ERROR_CHECK(task_result == pdPASS ? ESP_OK : ESP_FAIL);

    if (CONFIG_FAN_WIFI_SSID[0] == '\0' ||
        CONFIG_FAN_WIFI_PASSWORD[0] == '\0' ||
        CONFIG_FAN_SINRIC_DEVICE_ID[0] == '\0' ||
        CONFIG_FAN_SINRIC_APP_KEY[0] == '\0' ||
        CONFIG_FAN_SINRIC_APP_SECRET[0] == '\0') {
        ESP_LOGE(TAG, "Configure Wi-Fi and Sinric Pro credentials in menuconfig; local buttons remain available");
        while (1) {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    wifi_init_sta();

    ESP_ERROR_CHECK(esp_event_handler_register(SINRICPRO_EVENT, ESP_EVENT_ANY_ID,
                                                 &sinricpro_event_handler, NULL));

    sinricpro_config_t config = {
        .app_key = CONFIG_FAN_SINRIC_APP_KEY,
        .app_secret = CONFIG_FAN_SINRIC_APP_SECRET,
        .auto_reconnect = true,
    };

    ESP_LOGI(TAG, "Initializing SinricPro...");
    ESP_ERROR_CHECK(sinricpro_init(&config));

    ESP_LOGI(TAG, "Creating fan device...");
    sinricpro_device_handle_t device = sinricpro_fan_create(CONFIG_FAN_SINRIC_DEVICE_ID);
    if (device == NULL) {
        ESP_LOGE(TAG, "Failed to create fan");
        return;
    }
    xSemaphoreTake(s_fan_mutex, portMAX_DELAY);
    my_fan = device;
    xSemaphoreGive(s_fan_mutex);

    /* Register callbacks */
    ESP_ERROR_CHECK(sinricpro_fan_on_power_state(my_fan, on_power_state, NULL));
    ESP_ERROR_CHECK(sinricpro_fan_on_power_level(my_fan, on_power_level, NULL));
    ESP_ERROR_CHECK(sinricpro_fan_on_adjust_power_level(my_fan, on_adjust_power_level, NULL));
    ESP_ERROR_CHECK(sinricpro_fan_on_range_value(my_fan, on_range_value, NULL));
    ESP_ERROR_CHECK(sinricpro_fan_on_adjust_range_value(my_fan, on_adjust_range_value, NULL));

    ESP_LOGI(TAG, "Starting SinricPro...");
    ESP_ERROR_CHECK(sinricpro_start());

    ESP_LOGI(TAG, "Fan ready!");
    ESP_LOGI(TAG, "Try: 'Alexa, turn on the fan'");
    ESP_LOGI(TAG, "Try: 'Alexa, set fan speed to 1, 2, or 3'");
    ESP_LOGI(TAG, "Try: 'Alexa, increase fan speed'");
    ESP_LOGI(TAG, "Buttons: GPIO 19=OFF, 18=LOW, 5=MEDIUM, 17=HIGH");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
