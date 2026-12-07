/**
 ******************************************************************************
 * @file    screen.h
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Lo que se muestra en la pantalla OLED.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#ifndef _SCREEN_H_
#define _SCREEN_H_

#include <stdbool.h>

/* Enciende la pantalla. Devuelve false si no responde */
bool screen_Init(void);

/* Dibuja la pantalla de estado: hora y fecha del RTC, posicion del servo,
 * aceleracion de los tres ejes y senal de MCO1. Tarda unos 100 ms. */
void screen_ShowStatus(void);

#endif /* _SCREEN_H_ */
