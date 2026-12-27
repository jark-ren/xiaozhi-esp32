#pragma once
// 小智AI 智能小车 MCP 控车模块 · ESP32-S3 + L9110S
// 接线：GPIO17 -> A-1A, GPIO18 -> A-1B（右轮）；GPIO10 -> B-1A, GPIO11 -> B-1B（左轮） 
// 放到 main/boards/bread-compact-wifi/car_motor.h，并在 compact_wifi_board.cc 中调用 InitCarMotor()

#include <string>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>
#include "mcp_server.h"

#define MOTOR_A1A GPIO_NUM_17   // 右轮
#define MOTOR_A1B GPIO_NUM_18
#define MOTOR_B1A GPIO_NUM_10   // 左轮
#define MOTOR_B1B GPIO_NUM_11
#define CAR_AUTO_STOP_MS 3000   // 3 秒无新指令自动刹车，防跑丢

static TimerHandle_t s_car_stop_timer = nullptr;

static void CarSet(int a1a, int a1b, int b1a, int b1b) {
    gpio_set_level(MOTOR_A1A, a1a);
    gpio_set_level(MOTOR_A1B, a1b);
    gpio_set_level(MOTOR_B1A, b1a);
    gpio_set_level(MOTOR_B1B, b1b);
}

static void CarStopTimerCb(TimerHandle_t) {
    CarSet(0, 0, 0, 0);
}

static void CarAction(const std::string& action, int ms) {
    if (s_car_stop_timer) {
        xTimerStop(s_car_stop_timer, 0);
    }
    if (action == "前进")      CarSet(1, 0, 1, 0);
    else if (action == "后退") CarSet(0, 1, 0, 1);
    else if (action == "左转") CarSet(1, 0, 0, 1); // 原地差速左转
    else if (action == "右转") CarSet(0, 1, 1, 0); // 原地差速右转
    else                       CarSet(0, 0, 0, 0); // 停止

    if (ms > 0 && s_car_stop_timer) {
        xTimerChangePeriod(s_car_stop_timer, pdMS_TO_TICKS(ms), 0);
        xTimerStart(s_car_stop_timer, 0);
    }
}

inline void InitCarMotor() {
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << MOTOR_A1A) | (1ULL << MOTOR_A1B) |
                        (1ULL << MOTOR_B1A) | (1ULL << MOTOR_B1B),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&cfg));
    CarSet(0, 0, 0, 0);

    if (!s_car_stop_timer) {
        s_car_stop_timer = xTimerCreate("car_stop", pdMS_TO_TICKS(CAR_AUTO_STOP_MS),
                                        pdFALSE, nullptr, CarStopTimerCb);
    }

    auto& mcp = McpServer::GetInstance();
    mcp.AddTool("self.car.control",
        "控制小车行驶。action 只能是：前进、后退、左转、右转、停止。执行 3 秒后自动停止。",
        PropertyList({ Property("action", kPropertyTypeString) }),
        [](const PropertyList& p) -> ToolResult {
            auto action = p["action"].value<std::string>();
            if (action != "前进" && action != "后退" && action != "左转" &&
                action != "右转" && action != "停止") {
                return std::unexpected(std::string("无效动作，请用：前进/后退/左转/右转/停止"));
            }
            CarAction(action, CAR_AUTO_STOP_MS);
            return ToolResult(std::string("小车已执行：" + action));
        });
}
