#ifndef MOTOR_MAIN_HPP
#define MOTOR_MAIN_HPP

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Main CPP hook
 * Treat this as the main program file and manage all task and device initialization here
 */
void app_main(void);

void TIM14_ISR(void);
void TIM16_ISR(void);
void HALL_ISR(void);

#ifdef __cplusplus
}
#endif

#endif