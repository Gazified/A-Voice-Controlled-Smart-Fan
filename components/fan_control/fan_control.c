#include "fan_control.h"

int fan_control_snap_speed(int requested_speed)
{
    if (requested_speed < 0) requested_speed = 0;
    if (requested_speed > 100) requested_speed = 100;

    if (requested_speed < 17) return FAN_SPEED_OFF;
    if (requested_speed < 50) return FAN_SPEED_LOW;
    if (requested_speed < 83) return FAN_SPEED_MEDIUM;
    return FAN_SPEED_HIGH;
}

int fan_control_speed_to_range_value(int speed)
{
    if (speed == FAN_SPEED_LOW) return 1;
    if (speed == FAN_SPEED_MEDIUM) return 2;
    if (speed == FAN_SPEED_HIGH) return 3;
    return 0;
}

int fan_control_range_value_to_speed(int range_value)
{
    if (range_value <= 0) return FAN_SPEED_OFF;
    if (range_value == 1) return FAN_SPEED_LOW;
    if (range_value == 2) return FAN_SPEED_MEDIUM;
    if (range_value == 3) return FAN_SPEED_HIGH;
    return fan_control_snap_speed(range_value);
}
