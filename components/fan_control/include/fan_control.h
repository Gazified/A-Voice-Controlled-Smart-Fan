#ifndef FAN_CONTROL_H
#define FAN_CONTROL_H

enum {
    FAN_SPEED_OFF = 0,
    FAN_SPEED_LOW = 33,
    FAN_SPEED_MEDIUM = 66,
    FAN_SPEED_HIGH = 100,
};

int fan_control_snap_speed(int requested_speed);
int fan_control_speed_to_range_value(int speed);
int fan_control_range_value_to_speed(int range_value);

#endif
