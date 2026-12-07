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

/* Longitud maxima de una linea, sin contar el '\0' final */
#define CONSOLE_LINE_MAX   63U

/* Configura USART2 a 115200 8N1 en PA2 (TX) y PA3 (RX), y arranca la
 * recepcion por DMA */
void console_Init(void);

/* Imprime con el formato de printf. Bloquea hasta que termina de enviar */
void console_Print(const char *format, ...);

/* Revisa los bytes recibidos. Devuelve true cuando hay una linea completa,
 * terminada con Enter, y la copia en line sin el Enter. No espera.
 * line debe tener espacio para CONSOLE_LINE_MAX + 1 caracteres. */
bool console_ReadLine(char *line);

#endif /* _CONSOLE_H_ */
