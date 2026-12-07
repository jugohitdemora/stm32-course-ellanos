/**
 ******************************************************************************
 * @file    commands.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Lo que hace cada comando de la consola.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *      help                    lista de comandos
 *      mco_src <hsi|lse|pll>   senal que sale por MCO1 (PA8)
 *      mco_div <1..5>          divisor de MCO1
 *
 *  Un switch llama al manejador de cada comando. No se usan punteros a
 *  funcion (regla 9 de "The Power of 10").
 ******************************************************************************
 */
#include <stdint.h>
#include <string.h>
#include "commands.h"
#include "console.h"
#include "mco.h"

static void commands_Help(void);
static void commands_McoSource(const cmd_t *cmd);
static void commands_McoDivider(const cmd_t *cmd);
static void commands_PrintMco(void);

void commands_Execute(const cmd_t *cmd)
{
	if ((cmd->id != CMD_UNKNOWN) && cmd->too_many_args)
	{
		console_Print("error: sobran argumentos\r\n");
		return;
	}

	switch (cmd->id)
	{
		case CMD_HELP:
			commands_Help();
			break;
		case CMD_MCO_SRC:
			commands_McoSource(cmd);
			break;
		case CMD_MCO_DIV:
			commands_McoDivider(cmd);
			break;
		case CMD_UNKNOWN:
		default:
			console_Print("error: comando desconocido '%s' (escriba help)\r\n", cmd->name);
			break;
	}
}

static void commands_Help(void)
{
	console_Print("Comandos:\r\n");
	console_Print("  help                   esta lista\r\n");
	console_Print("  mco_src <hsi|lse|pll>  senal de MCO1 en PA8\r\n");
	console_Print("  mco_div <1..5>         divisor de MCO1\r\n");
}

static void commands_McoSource(const cmd_t *cmd)
{
	mco_source_t source;

	if (cmd->argc != 1U)
	{
		console_Print("uso: mco_src <hsi|lse|pll>\r\n");
		return;
	}
	if (strcmp(cmd->argv[0], "hsi") == 0)
	{
		source = MCO_SOURCE_HSI;
	}
	else if (strcmp(cmd->argv[0], "lse") == 0)
	{
		source = MCO_SOURCE_LSE;
	}
	else if (strcmp(cmd->argv[0], "pll") == 0)
	{
		source = MCO_SOURCE_PLL;
	}
	else
	{
		console_Print("error: la fuente debe ser hsi, lse o pll\r\n");
		return;
	}
	if (!mco_SetSource(source))
	{
		console_Print("error: el LSE no arranco\r\n");
		return;
	}
	commands_PrintMco();
}

static void commands_McoDivider(const cmd_t *cmd)
{
	uint32_t divider = 0U;

	if ((cmd->argc != 1U) || (!cmd_ParseNumber(cmd->argv[0], &divider)))
	{
		console_Print("uso: mco_div <1..5>\r\n");
		return;
	}
	if ((divider > MCO_PRESCALER_MAX) || (!mco_SetPrescaler((uint8_t)divider)))
	{
		console_Print("error: el divisor va de 1 a 5\r\n");
		return;
	}
	commands_PrintMco();
}

static void commands_PrintMco(void)
{
	static const char *const names[] = { "HSI", "LSE", "PLL" };

	console_Print("MCO1 en PA8: %s / %u -> %lu Hz\r\n",
	              names[mco_GetSource()], (unsigned)mco_GetPrescaler(),
	              (unsigned long)mco_GetFrequencyHz());
}
