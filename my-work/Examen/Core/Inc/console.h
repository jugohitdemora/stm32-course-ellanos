/**
 ******************************************************************************
 * @file    console.h
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Consola de texto por USART2 (el puerto serial del ST-LINK).
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#ifndef _CONSOLE_H_
#define _CONSOLE_H_

#include <stdbool.h>

/* Configura USART2 a 115200 8N1 en PA2 (TX) y PA3 (RX) */
void console_Init(void);

/* Imprime con el formato de printf. Bloquea hasta que termina de enviar */
void console_Print(const char *format, ...);

/* Devuelve true y deja en *c el siguiente caracter recibido. No espera */
bool console_ReadChar(char *c);

#endif /* _CONSOLE_H_ */
