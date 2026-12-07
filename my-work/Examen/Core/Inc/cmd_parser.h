/**
 ******************************************************************************
 * @file    cmd_parser.h
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Parte una linea de texto en un comando y sus argumentos.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#ifndef _CMD_PARSER_H_
#define _CMD_PARSER_H_

#include <stdbool.h>
#include <stdint.h>

#define CMD_MAX_ARGS   6U

typedef enum
{
	CMD_HELP,
	CMD_MCO_SRC,
	CMD_MCO_DIV,
	CMD_RTC_TIME,
	CMD_RTC_DATE,
	CMD_RTC_SETTIME,
	CMD_RTC_SETDATE,
	CMD_ACC_CAPTURE,
	CMD_ACC_DATA,
	CMD_SERVO_POS,
	CMD_SERVO_SWEEP,
	CMD_MODE,
	CMD_UNKNOWN
} cmd_id_t;

typedef struct
{
	cmd_id_t    id;                    /* CMD_UNKNOWN si no esta en la tabla  */
	const char *name;                  /* la primera palabra                  */
	uint8_t     argc;                  /* cuantos argumentos siguen al nombre */
	const char *argv[CMD_MAX_ARGS];    /* cada argumento, terminado en '\0'   */
	bool        too_many_args;         /* habia mas de CMD_MAX_ARGS           */
} cmd_t;

/* Parte line en el mismo arreglo: los separadores se cambian por '\0'.
 * Devuelve false si la linea esta vacia. */
bool cmd_Parse(char *line, cmd_t *cmd);

/* Convierte un texto de solo digitos a numero. Devuelve false si el texto
 * esta vacio, trae otro caracter o tiene mas de 9 digitos. */
bool cmd_ParseNumber(const char *text, uint32_t *value);

#endif /* _CMD_PARSER_H_ */
