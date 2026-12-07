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
 *  El pulsador tiene dos protecciones:
 *    - Rebote: los contactos vibran unos milisegundos y dan varios flancos.
 *      Despues de aceptar una pulsacion se ignoran las de los 250 ms
 *      siguientes.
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
#define INPUTS_DEBOUNCE_MS     250U
#define INPUTS_GLITCH_READS    32U    /* lecturas seguidas en bajo que se exigen */

static volatile uint32_t sample_count = 0U;
static volatile bool     button_pressed = false;
static volatile uint32_t last_press_ms = 0U;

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

bool inputs_TakeButtonPress(void)
{
	bool pressed;

	/* Leer y borrar la bandera sin que la interrupcion entre en medio */
	__disable_irq();
	pressed = button_pressed;
	button_pressed = false;
	__enable_irq();
	return pressed;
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
		if (((now_ms - last_press_ms) >= INPUTS_DEBOUNCE_MS) && inputs_ButtonIsHeld())
		{
			last_press_ms = now_ms;
			button_pressed = true;
		}
	}
	else
	{
		/* Ninguna otra linea esta habilitada */
	}
}
