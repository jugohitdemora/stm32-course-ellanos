/**
 ******************************************************************************
 * @file    servo.h
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Servo MG995 con PWM de 50 Hz en PC6 (TIM3, canal 1).
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#ifndef _SERVO_H_
#define _SERVO_H_

#include <stdbool.h>
#include <stdint.h>

/* Rango seguro del pulso, lejos de los topes mecanicos */
#define SERVO_PULSE_MIN_US      1000U
#define SERVO_PULSE_CENTER_US   1500U
#define SERVO_PULSE_MAX_US      2000U
#define SERVO_PERCENT_MAX        100U
#define SERVO_US_PER_PERCENT     10U     /* (2000 - 1000) / 100 */

/* Arranca el PWM con el servo en el centro */
bool servo_Init(void);

/* Ancho del pulso en microsegundos. Se recorta a los limites de arriba */
void servo_SetPulseUs(uint16_t pulse_us);

/* Posicion en porcentaje del recorrido: 0 a 100. Valores mayores se
 * recortan a 100 */
void servo_SetPercent(uint8_t percent);

/* Ultima posicion pedida con servo_SetPercent() */
uint8_t servo_GetPercent(void);

#endif /* _SERVO_H_ */
