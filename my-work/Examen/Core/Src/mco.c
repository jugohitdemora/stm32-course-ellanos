/**
 ******************************************************************************
 * @file    mco.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Salida MCO1 en PA8: saca un reloj interno para medirlo.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  MCO1 (Microcontroller Clock Output) copia un reloj interno en el pin PA8.
 *  Con un osciloscopio en ese pin se comprueba la frecuencia real del MCU.
 *
 *  La fuente y el divisor estan en el registro RCC_CFGR:
 *
 *      bits 22:21  MCO1      00 = HSI   01 = LSE   10 = HSE   11 = PLL
 *      bits 26:24  MCO1PRE   0xx = sin dividir, 100 = /2, 101 = /3,
 *                            110 = /4, 111 = /5
 *
 *  HAL_RCC_MCOConfig() escribe esos bits y deja PA8 en funcion alterna 0.
 *
 *  Frecuencias esperadas en PA8:
 *      HSI  16 MHz      /1 a /5  ->  16, 8, 5.33, 4 y 3.2 MHz
 *      LSE  32.768 kHz  /1 a /5  ->  32768, 16384, 10923, 8192 y 6554 Hz
 *      PLL  100 MHz     /1 a /5  ->  100, 50, 33.3, 25 y 20 MHz
 *
 *  Velocidad del pin. HAL_RCC_MCOConfig() deja PA8 en la velocidad mas alta,
 *  con flancos muy rapidos. En el montaje, esos flancos se acoplan al cable
 *  SCL del acelerometro (PB10 esta al lado de PA8) y danan su bus I2C. Por
 *  eso, hasta 8 MHz el pin se pasa a velocidad baja, que alcanza para esa
 *  frecuencia y no molesta. Por encima de 8 MHz se necesita la velocidad
 *  alta, y mco_DisturbsI2c() avisa que el acelerometro puede fallar.
 *
 *  El LSE esta en el dominio de respaldo, que arranca protegido contra
 *  escritura. Para encenderlo primero se habilita el acceso con el modulo
 *  PWR. Se enciende solo la primera vez que se pide.
 ******************************************************************************
 */
#include "stm32f4xx_hal.h"
#include "mco.h"
#include "system.h"

#define MCO_HSI_HZ   16000000U
#define MCO_LSE_HZ   32768U
#define MCO_QUIET_MAX_HZ   8000000U   /* limite de la velocidad baja del pin */

static mco_source_t current_source = MCO_SOURCE_HSI;
static uint8_t current_prescaler = MCO_PRESCALER_MIN;
static bool lse_running = false;

static void mco_Apply(void);
static bool mco_StartLse(void);

void mco_Init(void)
{
	current_source = MCO_SOURCE_HSI;
	current_prescaler = 2U;   /* 8 MHz: no molesta al acelerometro */
	mco_Apply();
}

bool mco_SetSource(mco_source_t source)
{
	if ((source != MCO_SOURCE_HSI) && (source != MCO_SOURCE_LSE) && (source != MCO_SOURCE_PLL))
	{
		return false;
	}
	if ((source == MCO_SOURCE_LSE) && (!lse_running))
	{
		lse_running = mco_StartLse();
		if (!lse_running)
		{
			return false;
		}
	}
	current_source = source;
	mco_Apply();
	return true;
}

bool mco_SetPrescaler(uint8_t prescaler)
{
	if ((prescaler < MCO_PRESCALER_MIN) || (prescaler > MCO_PRESCALER_MAX))
	{
		return false;
	}
	current_prescaler = prescaler;
	mco_Apply();
	return true;
}

mco_source_t mco_GetSource(void)
{
	return current_source;
}

uint8_t mco_GetPrescaler(void)
{
	return current_prescaler;
}

uint32_t mco_GetFrequencyHz(void)
{
	uint32_t source_hz = MCO_HSI_HZ;

	system_Assert(current_prescaler >= MCO_PRESCALER_MIN);
	if (current_source == MCO_SOURCE_LSE)
	{
		source_hz = MCO_LSE_HZ;
	}
	else if (current_source == MCO_SOURCE_PLL)
	{
		source_hz = HAL_RCC_GetSysClockFreq();
	}
	else
	{
		/* HSI: conserva el valor inicial */
	}
	return source_hz / current_prescaler;
}

bool mco_DisturbsI2c(void)
{
	return mco_GetFrequencyHz() > MCO_QUIET_MAX_HZ;
}

/* Pasa la fuente y el divisor guardados a los valores que espera la HAL */
static void mco_Apply(void)
{
	/* Posicion n: valor de la HAL para dividir entre n + 1 */
	static const uint32_t hal_prescalers[MCO_PRESCALER_MAX] =
	{
		RCC_MCODIV_1, RCC_MCODIV_2, RCC_MCODIV_3, RCC_MCODIV_4, RCC_MCODIV_5
	};
	uint32_t hal_source = RCC_MCO1SOURCE_HSI;

	system_Assert(current_prescaler >= MCO_PRESCALER_MIN);
	system_Assert(current_prescaler <= MCO_PRESCALER_MAX);

	if (current_source == MCO_SOURCE_LSE)
	{
		hal_source = RCC_MCO1SOURCE_LSE;
	}
	else if (current_source == MCO_SOURCE_PLL)
	{
		hal_source = RCC_MCO1SOURCE_PLLCLK;
	}
	else
	{
		/* HSI: conserva el valor inicial */
	}
	HAL_RCC_MCOConfig(RCC_MCO1, hal_source, hal_prescalers[current_prescaler - 1U]);

	/* OSPEEDR tiene 2 bits por pin. 00 en los bits de PA8 = velocidad baja */
	if (!mco_DisturbsI2c())
	{
		GPIOA->OSPEEDR &= ~GPIO_OSPEEDER_OSPEEDR8;
	}
}

/* Enciende el cristal de 32.768 kHz. La HAL espera a que se estabilice y
 * devuelve error si no lo logra en 5 segundos. */
static bool mco_StartLse(void)
{
	RCC_OscInitTypeDef osc = {0};

	__HAL_RCC_PWR_CLK_ENABLE();
	HAL_PWR_EnableBkUpAccess();

	osc.OscillatorType = RCC_OSCILLATORTYPE_LSE;
	osc.LSEState       = RCC_LSE_ON;
	osc.PLL.PLLState   = RCC_PLL_NONE;   /* el PLL no se toca */

	return HAL_RCC_OscConfig(&osc) == HAL_OK;
}
