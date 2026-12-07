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
 *      rtc_time                hora del DS1307
 *      rtc_date                fecha del DS1307
 *      rtc_settime <h> <m> <s> pone la hora (24 horas)
 *      rtc_setdate <d> <m> <a> pone la fecha (ano de 0 a 99)
 *      acc_capture             toma 512 muestras del acelerometro a 1 kHz
 *      acc_data                imprime las 512 muestras de la ultima rafaga
 *      servo_pos <0..100>      posicion del servo en porcentaje del recorrido
 *      servo_sweep             barrido de un extremo al otro y regreso
 *      mode <captura|juego>    cambia de modo, igual que el pulsador
 *
 *  Un switch llama al manejador de cada comando. No se usan punteros a
 *  funcion (regla 9 de "The Power of 10").
 ******************************************************************************
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "stm32f4xx_hal.h"
#include "app.h"
#include "capture.h"
#include "commands.h"
#include "console.h"
#include "ds1307.h"
#include "mco.h"
#include "servo.h"

static void commands_Help(void);
static void commands_McoSource(const cmd_t *cmd);
static void commands_McoDivider(const cmd_t *cmd);
static void commands_PrintMco(void);
static void commands_RtcShow(bool show_date);
static void commands_RtcSet(const cmd_t *cmd, bool set_date);
static bool commands_ParseThree(const cmd_t *cmd, uint8_t *values);
static void commands_AccCapture(void);
static void commands_AccData(void);
static void commands_ServoPos(const cmd_t *cmd);
static void commands_ServoSweep(void);
static void commands_Mode(const cmd_t *cmd);

#define COMMANDS_SWEEP_STEP      5U     /* porcentaje por paso del barrido */
#define COMMANDS_SWEEP_DELAY_MS  40U    /* dos periodos de PWM por paso    */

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
		case CMD_RTC_TIME:
			commands_RtcShow(false);
			break;
		case CMD_RTC_DATE:
			commands_RtcShow(true);
			break;
		case CMD_RTC_SETTIME:
			commands_RtcSet(cmd, false);
			break;
		case CMD_RTC_SETDATE:
			commands_RtcSet(cmd, true);
			break;
		case CMD_ACC_CAPTURE:
			commands_AccCapture();
			break;
		case CMD_ACC_DATA:
			commands_AccData();
			break;
		case CMD_SERVO_POS:
			commands_ServoPos(cmd);
			break;
		case CMD_SERVO_SWEEP:
			commands_ServoSweep();
			break;
		case CMD_MODE:
			commands_Mode(cmd);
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
	console_Print("  help                     esta lista\r\n");
	console_Print("  mco_src <hsi|lse|pll>    senal de MCO1 en PA8\r\n");
	console_Print("  mco_div <1..5>           divisor de MCO1\r\n");
	console_Print("  rtc_time                 muestra la hora\r\n");
	console_Print("  rtc_date                 muestra la fecha\r\n");
	console_Print("  rtc_settime <h> <m> <s>  pone la hora, formato de 24 h\r\n");
	console_Print("  rtc_setdate <d> <m> <a>  pone la fecha, ano de 0 a 99\r\n");
	console_Print("  acc_capture              toma 512 muestras a 1 kHz\r\n");
	console_Print("  acc_data                 imprime la ultima rafaga\r\n");
	console_Print("  servo_pos <0..100>       posicion del servo en porcentaje\r\n");
	console_Print("  servo_sweep              barrido de ida y vuelta\r\n");
	console_Print("  mode <captura|juego>     cambia de modo, igual que mantener el pulsador\r\n");
}

static void commands_RtcShow(bool show_date)
{
	ds1307_time_t now;

	if (!ds1307_GetTime(&now))
	{
		console_Print("error: el RTC no responde\r\n");
		return;
	}
	if (show_date)
	{
		console_Print("fecha: %02u/%02u/20%02u\r\n", (unsigned)now.day,
		              (unsigned)now.month, (unsigned)now.year);
	}
	else
	{
		console_Print("hora: %02u:%02u:%02u\r\n", (unsigned)now.hours,
		              (unsigned)now.minutes, (unsigned)now.seconds);
	}
}

/* Lee la fecha y la hora actuales, cambia una de las dos y escribe todo de
 * nuevo. El DS1307 no revisa los valores: se revisan aqui. */
static void commands_RtcSet(const cmd_t *cmd, bool set_date)
{
	ds1307_time_t now;
	uint8_t values[3] = {0U, 0U, 0U};
	bool valid;

	if (!commands_ParseThree(cmd, values))
	{
		console_Print(set_date ? "uso: rtc_setdate <dia> <mes> <ano>\r\n"
		                       : "uso: rtc_settime <hora> <min> <seg>\r\n");
		return;
	}
	if (!ds1307_GetTime(&now))
	{
		console_Print("error: el RTC no responde\r\n");
		return;
	}
	if (set_date)
	{
		valid = (values[0] >= 1U) && (values[0] <= 31U) &&
		        (values[1] >= 1U) && (values[1] <= 12U) && (values[2] <= 99U);
		now.day   = values[0];
		now.month = values[1];
		now.year  = values[2];
	}
	else
	{
		valid = (values[0] <= 23U) && (values[1] <= 59U) && (values[2] <= 59U);
		now.hours   = values[0];
		now.minutes = values[1];
		now.seconds = values[2];
	}
	if (!valid)
	{
		console_Print("error: valor fuera de rango\r\n");
		return;
	}
	if (!ds1307_SetTime(&now))
	{
		console_Print("error: el RTC no responde\r\n");
		return;
	}
	commands_RtcShow(set_date);
}

/* Convierte los tres argumentos del comando a numeros de 0 a 255 */
static bool commands_ParseThree(const cmd_t *cmd, uint8_t *values)
{
	uint32_t number = 0U;
	uint8_t i;

	if (cmd->argc != 3U)
	{
		return false;
	}
	for (i = 0U; i < 3U; i++)
	{
		if ((!cmd_ParseNumber(cmd->argv[i], &number)) || (number > 255U))
		{
			return false;
		}
		values[i] = (uint8_t)number;
	}
	return true;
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
	if (mco_DisturbsI2c())
	{
		console_Print("aviso: por encima de 8 MHz MCO1 puede interferir con el acelerometro\r\n");
	}
}

/* Toma la rafaga y resume cada eje: promedio, minimo y maximo en mg */
static void commands_AccCapture(void)
{
	static const char axis_names[3] = { 'x', 'y', 'z' };
	capture_info_t info;
	mpu6050_accel_t sample;
	int32_t value[3];
	int32_t sum[3] = { 0, 0, 0 };
	int32_t min[3] = { INT16_MAX, INT16_MAX, INT16_MAX };
	int32_t max[3] = { INT16_MIN, INT16_MIN, INT16_MIN };
	uint16_t i;
	uint8_t axis;

	if (!capture_Run())
	{
		console_Print("error: el acelerometro no entrego las muestras\r\n");
		return;
	}
	for (i = 0U; i < CAPTURE_SAMPLES; i++)
	{
		capture_GetSample(i, &sample);
		value[0] = sample.x;
		value[1] = sample.y;
		value[2] = sample.z;
		for (axis = 0U; axis < 3U; axis++)
		{
			sum[axis] += value[axis];
			min[axis] = (value[axis] < min[axis]) ? value[axis] : min[axis];
			max[axis] = (value[axis] > max[axis]) ? value[axis] : max[axis];
		}
	}
	capture_GetInfo(&info);
	console_Print("%u muestras en %lu ms, perdidas: %lu\r\n", (unsigned)CAPTURE_SAMPLES,
	              (unsigned long)info.duration_ms, (unsigned long)info.missed);
	for (axis = 0U; axis < 3U; axis++)
	{
		console_Print("  %c: promedio %ld mg, min %ld mg, max %ld mg\r\n", axis_names[axis],
		              (long)capture_ToMilliG(sum[axis] / (int32_t)CAPTURE_SAMPLES),
		              (long)capture_ToMilliG(min[axis]), (long)capture_ToMilliG(max[axis]));
	}
}

/* Una linea por muestra, separada por comas, lista para graficar */
static void commands_AccData(void)
{
	capture_info_t info;
	mpu6050_accel_t sample;
	uint16_t i;

	capture_GetInfo(&info);
	if (!info.valid)
	{
		console_Print("error: no hay rafaga, use acc_capture primero\r\n");
		return;
	}
	console_Print("n,x_mg,y_mg,z_mg\r\n");
	for (i = 0U; i < CAPTURE_SAMPLES; i++)
	{
		capture_GetSample(i, &sample);
		console_Print("%u,%ld,%ld,%ld\r\n", (unsigned)i, (long)capture_ToMilliG(sample.x),
		              (long)capture_ToMilliG(sample.y), (long)capture_ToMilliG(sample.z));
	}
}

static void commands_ServoPos(const cmd_t *cmd)
{
	uint32_t percent = 0U;

	if ((cmd->argc != 1U) || (!cmd_ParseNumber(cmd->argv[0], &percent)))
	{
		console_Print("uso: servo_pos <0..100>\r\n");
		return;
	}
	if (percent > SERVO_PERCENT_MAX)
	{
		console_Print("error: la posicion va de 0 a 100\r\n");
		return;
	}
	servo_SetPercent((uint8_t)percent);
	console_Print("servo en %lu %%\r\n", (unsigned long)percent);
}

/* Va de 0 a 100 y regresa a 0, en pasos de 5. Dura cerca de 1.7 s y al
 * final vuelve a la posicion que tenia */
static void commands_ServoSweep(void)
{
	uint8_t previous = servo_GetPercent();
	uint8_t step;

	for (step = 0U; step <= (SERVO_PERCENT_MAX / COMMANDS_SWEEP_STEP); step++)
	{
		servo_SetPercent((uint8_t)(step * COMMANDS_SWEEP_STEP));
		HAL_Delay(COMMANDS_SWEEP_DELAY_MS);
	}
	for (step = 0U; step <= (SERVO_PERCENT_MAX / COMMANDS_SWEEP_STEP); step++)
	{
		servo_SetPercent((uint8_t)(SERVO_PERCENT_MAX - (step * COMMANDS_SWEEP_STEP)));
		HAL_Delay(COMMANDS_SWEEP_DELAY_MS);
	}
	servo_SetPercent(previous);
	console_Print("barrido terminado, servo en %u %%\r\n", (unsigned)previous);
}

static void commands_Mode(const cmd_t *cmd)
{
	if ((cmd->argc == 1U) && (strcmp(cmd->argv[0], "captura") == 0))
	{
		app_SetMode(APP_MODE_CAPTURE);
		console_Print("modo captura\r\n");
	}
	else if ((cmd->argc == 1U) && (strcmp(cmd->argv[0], "juego") == 0))
	{
		app_SetMode(APP_MODE_GAME);
		console_Print("modo juego: incline la tarjeta para manejar\r\n");
	}
	else
	{
		console_Print("uso: mode <captura|juego>\r\n");
	}
}
