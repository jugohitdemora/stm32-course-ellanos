/**
 ******************************************************************************
 * @file    inputs.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Entradas por interrupcion externa (EXTI).
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  PB5 <- pin INT del MPU-6050. El sensor da un pulso en alto de 50 us cada
 *  vez que tiene una muestra nueva, es decir, 1000 pulsos por segundo.
 *
 *      PB5 -> linea EXTI5, flanco de subida, pull-down interno.
 *
 *  PB6 <- pulsador de modo. El otro lado del pulsador va a GND.
 *
 *      PB6 -> linea EXTI6, flanco de bajada, pull-up interno.
 *      Suelto se lee 1 y presionado se lee 0.
 *
 *  Las lineas EXTI5 a EXTI9 comparten una sola rutina de interrupcion,
 *  EXTI9_5_IRQHandler. La HAL revisa que linea fue y llama a
 *  HAL_GPIO_EXTI_Callback() con el pin.
 *
 *  La rutina solo cuenta o levanta una bandera. La lectura del sensor por
 *  I2C tarda unos 0.25 ms y se hace en el lazo principal.
 *
 *  El pulsador distingue dos gestos. La interrupcion anota cuando empezo
 *  la pulsacion y el lazo principal mira el pin para saber como termina:
 *
 *      se suelta antes de 0.8 s   -> CLICK
 *      sigue presionado a 0.8 s   -> HOLD (al soltar ya no cuenta como clic)
 *
 *  Tiene dos protecciones:
 *    - Rebote: los contactos vibran unos milisegundos y dan varios flancos.
 *      Mientras dura una pulsacion, y hasta 50 ms despues de soltar, los
 *      flancos nuevos se ignoran.
 *    - Ruido: el motor del servo mete picos muy cortos en el cable. Una
 *      pulsacion real sigue en bajo cuando la rutina vuelve a leer el pin
 *      varias veces. Un pico ya se fue.
 ******************************************************************************
 */
#include "stm32f4xx_hal.h"
#include "inputs.h"

#define INPUTS_PORT            GPIOB
#define INPUTS_MPU_INT_PIN     GPIO_PIN_5
#define INPUTS_BUTTON_PIN      GPIO_PIN_6
#define INPUTS_IRQ_PRIO        1U
#define INPUTS_DEBOUNCE_MS     50U
#define INPUTS_HOLD_MS         800U
#define INPUTS_GLITCH_READS    32U    /* lecturas seguidas en bajo que se exigen */

static volatile uint32_t sample_count = 0U;
static volatile bool     button_down = false;   /* hay una pulsacion en curso */
static volatile uint32_t press_ms = 0U;         /* cuando empezo              */
static uint32_t          release_ms = 0U;       /* cuando se solto la ultima  */
static bool              hold_reported = false;

void EXTI9_5_IRQHandler(void);

static bool inputs_ButtonIsHeld(void);

void inputs_Init(void)
{
	GPIO_InitTypeDef gpio = {0};

	__HAL_RCC_GPIOB_CLK_ENABLE();

	/* GPIO_MODE_IT_RISING deja el pin como entrada y programa la linea EXTI
	 * para el flanco de subida. El pull-down fija el nivel entre pulsos. */
	gpio.Pin  = INPUTS_MPU_INT_PIN;
	gpio.Mode = GPIO_MODE_IT_RISING;
	gpio.Pull = GPIO_PULLDOWN;
	HAL_GPIO_Init(INPUTS_PORT, &gpio);

	/* Pulsador: flanco de bajada, con el pull-up que lo mantiene en 1 */
	gpio.Pin  = INPUTS_BUTTON_PIN;
	gpio.Mode = GPIO_MODE_IT_FALLING;
	gpio.Pull = GPIO_PULLUP;
	HAL_GPIO_Init(INPUTS_PORT, &gpio);

	HAL_NVIC_SetPriority(EXTI9_5_IRQn, INPUTS_IRQ_PRIO, 0U);
	HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);
}

uint32_t inputs_GetSampleCount(void)
{
	return sample_count;   /* leer 32 bits es una sola instruccion */
}

inputs_button_t inputs_GetButtonEvent(void)
{
	inputs_button_t event = INPUTS_BUTTON_NONE;

	if (!button_down)
	{
		return INPUTS_BUTTON_NONE;
	}
	if (HAL_GPIO_ReadPin(INPUTS_PORT, INPUTS_BUTTON_PIN) == GPIO_PIN_SET)
	{
		/* Se solto. Es un clic solo si no alcanzo a ser pulsacion larga */
		if (!hold_reported)
		{
			event = INPUTS_BUTTON_CLICK;
		}
		hold_reported = false;
		release_ms = HAL_GetTick();
		button_down = false;
	}
	else if ((!hold_reported) && ((HAL_GetTick() - press_ms) >= INPUTS_HOLD_MS))
	{
		hold_reported = true;
		event = INPUTS_BUTTON_HOLD;
	}
	else
	{
		/* Sigue presionado y todavia no hay nada que avisar */
	}
	return event;
}

/* true si el pin sigue en bajo durante todas las lecturas */
static bool inputs_ButtonIsHeld(void)
{
	uint8_t i;

	for (i = 0U; i < INPUTS_GLITCH_READS; i++)
	{
		if (HAL_GPIO_ReadPin(INPUTS_PORT, INPUTS_BUTTON_PIN) != GPIO_PIN_RESET)
		{
			return false;
		}
	}
	return true;
}

/* ---- Rutina de interrupcion y callback de la HAL ---- */

/* Cada llamada revisa su linea: si la bandera esta puesta, la limpia y
 * llama al callback */
void EXTI9_5_IRQHandler(void)
{
	HAL_GPIO_EXTI_IRQHandler(INPUTS_MPU_INT_PIN);
	HAL_GPIO_EXTI_IRQHandler(INPUTS_BUTTON_PIN);
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
	uint32_t now_ms;

	if (GPIO_Pin == INPUTS_MPU_INT_PIN)
	{
		sample_count++;
	}
	else if (GPIO_Pin == INPUTS_BUTTON_PIN)
	{
		now_ms = HAL_GetTick();
		if ((!button_down) && ((now_ms - release_ms) >= INPUTS_DEBOUNCE_MS) && inputs_ButtonIsHeld())
		{
			press_ms = now_ms;
			button_down = true;
		}
	}
	else
	{
		/* Ninguna otra linea esta habilitada */
	}
}
