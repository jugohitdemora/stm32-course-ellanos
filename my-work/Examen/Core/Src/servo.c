/**
 ******************************************************************************
 * @file    servo.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Servo MG995 con PWM de 50 Hz en PC6 (TIM3, canal 1).
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  Un servo lee el ANCHO del pulso, no el porcentaje:
 *
 *        1.0 ms          1.5 ms            2.0 ms
 *        un lado         centro            otro lado
 *      _|^|___________  _|^^|__________  _|^^^|_________
 *       <--- 20 ms --->  (se repite 50 veces por segundo)
 *
 *  TIM3 cuenta a 1 MHz, asi 1 cuenta = 1 us y los numeros se leen directo:
 *      PSC = f_timer / 1 MHz - 1 = 100 MHz / 1 MHz - 1 = 99
 *      ARR = 20000 - 1   (20 ms -> 50 Hz)
 *      CCR = ancho del pulso en us
 *
 *  La posicion se maneja en porcentaje del recorrido:
 *      0 % -> 1000 us      50 % -> 1500 us      100 % -> 2000 us
 *      pulso = 1000 + porcentaje x 10
 ******************************************************************************
 */
#include "stm32f4xx_hal.h"
#include "servo.h"
#include "system.h"

#define SERVO_TIM          TIM3
#define SERVO_CHANNEL      TIM_CHANNEL_1
#define SERVO_TICK_HZ      1000000U   /* 1 cuenta = 1 us */
#define SERVO_PERIOD_US    20000U     /* 50 Hz */

static TIM_HandleTypeDef htim_servo;
static uint8_t current_percent = 50U;

bool servo_Init(void)
{
	GPIO_InitTypeDef gpio = {0};
	TIM_OC_InitTypeDef channel = {0};

	/* 1. Relojes */
	__HAL_RCC_GPIOC_CLK_ENABLE();
	__HAL_RCC_TIM3_CLK_ENABLE();

	/* 2. PC6 en funcion alterna 2: TIM3_CH1 */
	gpio.Pin       = GPIO_PIN_6;
	gpio.Mode      = GPIO_MODE_AF_PP;
	gpio.Pull      = GPIO_NOPULL;
	gpio.Speed     = GPIO_SPEED_FREQ_LOW;
	gpio.Alternate = GPIO_AF2_TIM3;
	HAL_GPIO_Init(GPIOC, &gpio);

	/* 3. Base de tiempo: cuentas de 1 us, periodo de 20 ms */
	htim_servo.Instance               = SERVO_TIM;
	htim_servo.Init.Prescaler         = (system_GetApb1TimerClock() / SERVO_TICK_HZ) - 1U;
	htim_servo.Init.CounterMode       = TIM_COUNTERMODE_UP;
	htim_servo.Init.Period            = SERVO_PERIOD_US - 1U;
	htim_servo.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
	htim_servo.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
	if (HAL_TIM_PWM_Init(&htim_servo) != HAL_OK)
	{
		return false;
	}

	/* 4. Canal 1 en PWM modo 1: salida en alto mientras CNT < CCR */
	channel.OCMode     = TIM_OCMODE_PWM1;
	channel.Pulse      = SERVO_PULSE_CENTER_US;
	channel.OCPolarity = TIM_OCPOLARITY_HIGH;
	channel.OCFastMode = TIM_OCFAST_DISABLE;
	if (HAL_TIM_PWM_ConfigChannel(&htim_servo, &channel, SERVO_CHANNEL) != HAL_OK)
	{
		return false;
	}

	return HAL_TIM_PWM_Start(&htim_servo, SERVO_CHANNEL) == HAL_OK;
}

void servo_SetPulseUs(uint16_t pulse_us)
{
	uint16_t pulse = pulse_us;

	if (pulse < SERVO_PULSE_MIN_US)
	{
		pulse = SERVO_PULSE_MIN_US;
	}
	if (pulse > SERVO_PULSE_MAX_US)
	{
		pulse = SERVO_PULSE_MAX_US;
	}
	/* Con la precarga del CCR activa, el ancho nuevo entra en el siguiente
	 * periodo: nunca sale un pulso cortado a la mitad */
	__HAL_TIM_SET_COMPARE(&htim_servo, SERVO_CHANNEL, pulse);
}

void servo_SetPercent(uint8_t percent)
{
	uint8_t value = (percent > SERVO_PERCENT_MAX) ? SERVO_PERCENT_MAX : percent;

	current_percent = value;
	servo_SetPulseUs((uint16_t)(SERVO_PULSE_MIN_US + ((uint16_t)value * SERVO_US_PER_PERCENT)));
}

uint8_t servo_GetPercent(void)
{
	return current_percent;
}
