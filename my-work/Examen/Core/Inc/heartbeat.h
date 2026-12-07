/**
 ******************************************************************************
 * @file    heartbeat.h
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Latido del sistema: TIM2 conmuta el LED de estado desde su
 *          interrupcion.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#ifndef _HEARTBEAT_H_
#define _HEARTBEAT_H_

#include <stdint.h>

/* Arranca TIM2 y deja el LED de estado conmutando cada toggle_ms */
void heartbeat_Init(uint32_t toggle_ms);

#endif /* _HEARTBEAT_H_ */
