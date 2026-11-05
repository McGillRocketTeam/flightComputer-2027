#include <unity.h>
#include "test_setup.h"

void setUp(void) {}
void tearDown(void) {}

void always_fail(void) {
    TEST_ASSERT(0);
}

void always_succeed(void){
    TEST_ASSERT(1);
}

int main(void) {
    test_fc_init();
    UNITY_BEGIN();
    RUN_TEST(always_fail);
    RUN_TEST(always_succeed);
    return UNITY_END();
}