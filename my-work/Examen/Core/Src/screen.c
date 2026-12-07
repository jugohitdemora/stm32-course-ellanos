/**
 ******************************************************************************
 * @file    screen.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Lo que se muestra en la pantalla OLED.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  Pantalla de estado (128 x 64 pixeles):
 *
 *      +----------------------+
 *      |       22:44:11       |   hora del RTC, letra doble
 *      |      06/12/2026      |   fecha del RTC
 *      |----------------------|
 *      | SERVO [#####    ] 50%|   elemento de salida, con barra
 *      | X:  11 Y: -34 Z: 930 |   aceleracion en mg
 *      |----------------------|
 *      | MCO: HSI/2 8000 KHZ  |   senal en PA8
 *      +----------------------+
 *
 *  La barra del servo es un marco de 64 pixeles con un relleno proporcional
 *  al porcentaje: relleno = porcentaje x 62 / 100.
 *
 *  Cada llamada lee los modulos, arma los textos con snprintf() y envia la
 *  imagen completa. Si un modulo no responde, su renglon lo dice.
 ******************************************************************************
 */
#include <stdint.h>
#include <stdio.h>
#include "screen.h"
#include "capture.h"
#include "ds1307.h"
#include "mco.h"
#include "servo.h"
#include "ssd1306.h"

#define SCREEN_OLED_ADDRESS   0x3CU
#define SCREEN_LINE_CHARS     22U    /* 21 letras de 6 pixeles + el '\0' */
#define SCREEN_TIME_X         16U
#define SCREEN_TIME_Y         0U
#define SCREEN_DATE_X         34U
#define SCREEN_DATE_Y         18U
#define SCREEN_RULE1_Y        26U    /* linea que separa el reloj          */
#define SCREEN_SERVO_Y        30U
#define SCREEN_ACCEL_Y        41U
#define SCREEN_RULE2_Y        51U    /* linea que separa el MCO            */
#define SCREEN_MCO_Y          55U
#define SCREEN_BAR_X          36U    /* barra del servo: marco de 64 x 7   */
#define SCREEN_BAR_WIDTH      64U
#define SCREEN_BAR_HEIGHT     7U
#define SCREEN_BAR_VALUE_X    104U   /* donde va el numero, hasta "100%"   */

static void screen_DrawClock(void);
static void screen_DrawServo(void);
static void screen_DrawAccel(void);
static void screen_DrawMco(void);

bool screen_Init(void)
{
	return ssd1306_Init(SCREEN_OLED_ADDRESS);
}

void screen_ShowStatus(void)
{
	ssd1306_Clear();
	screen_DrawClock();
	ssd1306_FillRect(0U, SCREEN_RULE1_Y, SSD1306_WIDTH, 1U, true);
	screen_DrawServo();
	screen_DrawAccel();
	ssd1306_FillRect(0U, SCREEN_RULE2_Y, SSD1306_WIDTH, 1U, true);
	screen_DrawMco();
	(void)ssd1306_Update();
}

static void screen_DrawClock(void)
{
	char line[SCREEN_LINE_CHARS];
	ds1307_time_t now;

	if (!ds1307_GetTime(&now))
	{
		ssd1306_DrawText(SCREEN_TIME_X, SCREEN_TIME_Y, "--:--:--", 2U);
		ssd1306_DrawText(SCREEN_DATE_X, SCREEN_DATE_Y, "SIN RTC", 1U);
		return;
	}
	(void)snprintf(line, sizeof(line), "%02u:%02u:%02u", (unsigned)now.hours,
	               (unsigned)now.minutes, (unsigned)now.seconds);
	ssd1306_DrawText(SCREEN_TIME_X, SCREEN_TIME_Y, line, 2U);

	(void)snprintf(line, sizeof(line), "%02u/%02u/20%02u", (unsigned)now.day,
	               (unsigned)now.month, (unsigned)now.year);
	ssd1306_DrawText(SCREEN_DATE_X, SCREEN_DATE_Y, line, 1U);
}

/* Nombre, barra y numero. La barra se arma con tres rectangulos: el marco
 * encendido, el interior apagado y el relleno segun el porcentaje */
static void screen_DrawServo(void)
{
	char line[SCREEN_LINE_CHARS];
	uint8_t percent = servo_GetPercent();
	uint8_t fill = (uint8_t)(((uint32_t)percent * (SCREEN_BAR_WIDTH - 2U)) / SERVO_PERCENT_MAX);

	ssd1306_DrawText(0U, SCREEN_SERVO_Y, "SERVO", 1U);
	ssd1306_FillRect(SCREEN_BAR_X, SCREEN_SERVO_Y, SCREEN_BAR_WIDTH, SCREEN_BAR_HEIGHT, true);
	ssd1306_FillRect(SCREEN_BAR_X + 1U, SCREEN_SERVO_Y + 1U, SCREEN_BAR_WIDTH - 2U, SCREEN_BAR_HEIGHT - 2U, false);
	ssd1306_FillRect(SCREEN_BAR_X + 1U, SCREEN_SERVO_Y + 1U, fill, SCREEN_BAR_HEIGHT - 2U, true);

	(void)snprintf(line, sizeof(line), "%3u%%", (unsigned)percent);
	ssd1306_DrawText(SCREEN_BAR_VALUE_X, SCREEN_SERVO_Y, line, 1U);
}

static void screen_DrawAccel(void)
{
	char line[SCREEN_LINE_CHARS];
	mpu6050_accel_t accel;

	if (!capture_ReadNow(&accel))
	{
		ssd1306_DrawText(0U, SCREEN_ACCEL_Y, "ACEL: SIN DATO", 1U);
		return;
	}
	(void)snprintf(line, sizeof(line), "X:%4ld Y:%4ld Z:%4ld", (long)capture_ToMilliG(accel.x),
	               (long)capture_ToMilliG(accel.y), (long)capture_ToMilliG(accel.z));
	ssd1306_DrawText(0U, SCREEN_ACCEL_Y, line, 1U);
}

static void screen_DrawMco(void)
{
	static const char *const names[] = { "HSI", "LSE", "PLL" };
	char line[SCREEN_LINE_CHARS];
	uint32_t hz = mco_GetFrequencyHz();

	if (hz >= 1000000U)
	{
		(void)snprintf(line, sizeof(line), "MCO: %s/%u %lu KHZ", names[mco_GetSource()],
		               (unsigned)mco_GetPrescaler(), (unsigned long)(hz / 1000U));
	}
	else
	{
		(void)snprintf(line, sizeof(line), "MCO: %s/%u %lu HZ", names[mco_GetSource()],
		               (unsigned)mco_GetPrescaler(), (unsigned long)hz);
	}
	ssd1306_DrawText(0U, SCREEN_MCO_Y, line, 1U);
}
