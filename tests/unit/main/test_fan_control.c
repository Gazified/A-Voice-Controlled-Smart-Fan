#include "unity.h"
#include "unity_test_runner.h"
#include "fan_control.h"

TEST_CASE("percentage requests snap to fan presets at each boundary", "[fan_control]")
{
    TEST_ASSERT_EQUAL_INT(FAN_SPEED_OFF, fan_control_snap_speed(-1));
    TEST_ASSERT_EQUAL_INT(FAN_SPEED_OFF, fan_control_snap_speed(16));
    TEST_ASSERT_EQUAL_INT(FAN_SPEED_LOW, fan_control_snap_speed(17));
    TEST_ASSERT_EQUAL_INT(FAN_SPEED_LOW, fan_control_snap_speed(49));
    TEST_ASSERT_EQUAL_INT(FAN_SPEED_MEDIUM, fan_control_snap_speed(50));
    TEST_ASSERT_EQUAL_INT(FAN_SPEED_MEDIUM, fan_control_snap_speed(82));
    TEST_ASSERT_EQUAL_INT(FAN_SPEED_HIGH, fan_control_snap_speed(83));
    TEST_ASSERT_EQUAL_INT(FAN_SPEED_HIGH, fan_control_snap_speed(101));
}


TEST_CASE("range levels map to off and the three fan presets", "[fan_control]")
{
    TEST_ASSERT_EQUAL_INT(FAN_SPEED_OFF, fan_control_range_value_to_speed(0));
    TEST_ASSERT_EQUAL_INT(FAN_SPEED_OFF, fan_control_range_value_to_speed(-1));
    TEST_ASSERT_EQUAL_INT(FAN_SPEED_LOW, fan_control_range_value_to_speed(1));
    TEST_ASSERT_EQUAL_INT(FAN_SPEED_MEDIUM, fan_control_range_value_to_speed(2));
    TEST_ASSERT_EQUAL_INT(FAN_SPEED_HIGH, fan_control_range_value_to_speed(3));
}

TEST_CASE("fan presets map back to their range levels", "[fan_control]")
{
    TEST_ASSERT_EQUAL_INT(0, fan_control_speed_to_range_value(FAN_SPEED_OFF));
    TEST_ASSERT_EQUAL_INT(1, fan_control_speed_to_range_value(FAN_SPEED_LOW));
    TEST_ASSERT_EQUAL_INT(2, fan_control_speed_to_range_value(FAN_SPEED_MEDIUM));
    TEST_ASSERT_EQUAL_INT(3, fan_control_speed_to_range_value(FAN_SPEED_HIGH));
}
