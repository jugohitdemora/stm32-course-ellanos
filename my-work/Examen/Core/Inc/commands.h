/**
 ******************************************************************************
 * @file    commands.h
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Lo que hace cada comando de la consola.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#ifndef _COMMANDS_H_
#define _COMMANDS_H_

#include "cmd_parser.h"

/* Ejecuta el comando y escribe la respuesta en la consola */
void commands_Execute(const cmd_t *cmd);

#endif /* _COMMANDS_H_ */
