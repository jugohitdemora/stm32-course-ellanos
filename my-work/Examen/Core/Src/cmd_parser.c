/**
 ******************************************************************************
 * @file    cmd_parser.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Parte una linea de texto en un comando y sus argumentos.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  Ejemplo: "mco_div   5" (con espacios de mas)
 *
 *      antes:    m c o _ d i v _ _ _ 5 \0
 *      despues:  m c o _ d i v \0 _ _ 5 \0
 *                ^name                ^argv[0]
 *
 *  cmd_Parse() cambia el primer espacio despues de cada palabra por '\0'.
 *  Cada palabra queda como un string propio y no se copia nada. Despues
 *  busca el nombre en cmd_table para obtener su cmd_id_t.
 *
 *  Para agregar un comando: un valor en el enum de cmd_parser.h, una entrada
 *  en cmd_table, y su case y su texto de ayuda en commands.c.
 ******************************************************************************
 */
#include <stddef.h>
#include <string.h>
#include "cmd_parser.h"

#define CMD_NUMBER_MAX_DIGITS   9U   /* 999999999 cabe en 32 bits */

typedef struct
{
	const char *name;
	cmd_id_t    id;
} cmd_entry_t;

static const cmd_entry_t cmd_table[] =
{
	{ "help",        CMD_HELP        },
	{ "mco_src",     CMD_MCO_SRC     },
	{ "mco_div",     CMD_MCO_DIV     },
	{ "rtc_time",    CMD_RTC_TIME    },
	{ "rtc_date",    CMD_RTC_DATE    },
	{ "rtc_settime", CMD_RTC_SETTIME },
	{ "rtc_setdate", CMD_RTC_SETDATE },
	{ "acc_capture", CMD_ACC_CAPTURE },
	{ "acc_data",    CMD_ACC_DATA    },
	{ "servo_pos",   CMD_SERVO_POS   },
	{ "servo_sweep", CMD_SERVO_SWEEP },
	{ "mode",        CMD_MODE        },
};

/* Numero de entradas: tamano de la tabla entre el tamano de una entrada */
#define CMD_TABLE_LEN   (sizeof(cmd_table) / sizeof(cmd_table[0]))

static bool cmd_IsSeparator(char c);
static cmd_id_t cmd_Lookup(const char *name);

bool cmd_Parse(char *line, cmd_t *cmd)
{
	size_t i = 0U;
	uint8_t k;
	bool have_name = false;
	char *word;

	/* Resultado vacio por defecto */
	cmd->id            = CMD_UNKNOWN;
	cmd->name          = "";
	cmd->argc          = 0U;
	cmd->too_many_args = false;
	for (k = 0U; k < CMD_MAX_ARGS; k++)
	{
		cmd->argv[k] = NULL;
	}

	while (line[i] != '\0')
	{
		if (cmd_IsSeparator(line[i]))
		{
			i++;
			continue;
		}

		/* Aqui empieza una palabra: se avanza hasta su final */
		word = &line[i];
		while ((line[i] != '\0') && (!cmd_IsSeparator(line[i])))
		{
			i++;
		}
		if (line[i] != '\0')
		{
			line[i] = '\0';
			i++;
		}

		/* La primera palabra es el nombre y las demas son argumentos */
		if (!have_name)
		{
			cmd->name = word;
			have_name = true;
		}
		else if (cmd->argc < CMD_MAX_ARGS)
		{
			cmd->argv[cmd->argc] = word;
			cmd->argc++;
		}
		else
		{
			cmd->too_many_args = true;
		}
	}

	if (!have_name)
	{
		return false;
	}
	cmd->id = cmd_Lookup(cmd->name);
	return true;
}

bool cmd_ParseNumber(const char *text, uint32_t *value)
{
	uint32_t result = 0U;
	uint8_t i = 0U;

	if ((text == NULL) || (text[0] == '\0'))
	{
		return false;
	}
	while (text[i] != '\0')
	{
		if ((i >= CMD_NUMBER_MAX_DIGITS) || (text[i] < '0') || (text[i] > '9'))
		{
			return false;
		}
		/* '7' - '0' = 7: la resta convierte el caracter en su valor */
		result = (result * 10U) + (uint32_t)(text[i] - '0');
		i++;
	}
	*value = result;
	return true;
}

static bool cmd_IsSeparator(char c)
{
	return (c == ' ') || (c == '\t');
}

static cmd_id_t cmd_Lookup(const char *name)
{
	size_t i;

	for (i = 0U; i < CMD_TABLE_LEN; i++)
	{
		if (strcmp(name, cmd_table[i].name) == 0)
		{
			return cmd_table[i].id;
		}
	}
	return CMD_UNKNOWN;
}
