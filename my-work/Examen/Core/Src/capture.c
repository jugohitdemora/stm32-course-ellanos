/**
 ******************************************************************************
 * @file    capture.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Captura por rafaga del acelerometro: 512 muestras a 1 kHz.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  El MPU-6050 muestrea a 1 kHz y avisa cada muestra con un pulso en su pin
 *  INT. La interrupcion externa cuenta los pulsos (inputs.c). Durante una
 *  rafaga, este modulo espera a que el contador cambie y lee la muestra por
 *  I2C. Asi el ritmo de 1 kHz lo marca el sensor y no un retardo del
 *  programa.
 *
 *      pulso INT   _|_____|_____|_____|__      cada 1 ms
 *      lectura       [I2C]  [I2C]  [I2C]       unos 0.25 ms a 400 kHz
 *
 *  Cada eje se guarda en un arreglo de int16_t: el sensor entrega 16 bits
 *  con signo en complemento a dos, y ese tipo los guarda sin perder ni
 *  desperdiciar nada. Son 512 x 2 bytes x 3 ejes = 3072 bytes de RAM.
 *
 *  512 muestras a 1 kHz son 0.512 s de senal. Alcanza para ver varios ciclos
 *  de un tono de 10 Hz (5 ciclos) y de 100 Hz (51 ciclos).
 *
 *  Mientras dura la rafaga no se hace nada mas: ni pantalla ni comandos.
 *  Si el contador de pulsos avanza mas de uno entre dos lecturas, se perdio
 *  una muestra y queda anotado en "missed".
 ******************************************************************************
 */
#include "stm32f4xx_hal.h"
#include "capture.h"
#include "i2c_bus.h"
#include "inputs.h"
#include "system.h"

#define CAPTURE_MPU_ADDRESS   0x68U
#define CAPTURE_MPU_WHO_AM_I  0x68U
#define CAPTURE_TIMEOUT_MS    1500U   /* una rafaga normal dura unos 515 ms */
#define CAPTURE_INIT_ATTEMPTS 3U
#define CAPTURE_RETRY_MS      2000U   /* espera antes de reintentar una lectura suelta */

static int16_t capture_x[CAPTURE_SAMPLES];
static int16_t capture_y[CAPTURE_SAMPLES];
static int16_t capture_z[CAPTURE_SAMPLES];
static capture_info_t capture_info = { false, 0U, 0U };
static bool sensor_ready = false;

static bool capture_TryInit(void);

/* El bus puede fallar por ruido, asi que se intenta hasta tres veces */
bool capture_Init(void)
{
	uint8_t attempt;

	sensor_ready = false;
	for (attempt = 0U; (attempt < CAPTURE_INIT_ATTEMPTS) && (!sensor_ready); attempt++)
	{
		sensor_ready = capture_TryInit();
	}
	return sensor_ready;
}

static bool capture_TryInit(void)
{
	uint8_t who_am_i = 0U;

	if (!i2c_bus_Init(I2C_BUS_2, true))
	{
		return false;
	}
	if (!mpu6050_ReadWhoAmI(CAPTURE_MPU_ADDRESS, &who_am_i))
	{
		return false;
	}
	if (who_am_i != CAPTURE_MPU_WHO_AM_I)
	{
		return false;
	}
	if (!mpu6050_Init(CAPTURE_MPU_ADDRESS))
	{
		return false;
	}
	inputs_Init();
	return true;
}

bool capture_Run(void)
{
	mpu6050_accel_t sample = { 0, 0, 0 };
	uint32_t seen;
	uint32_t now;
	uint32_t start_ms;
	uint32_t first_ms;
	uint16_t count = 0U;

	capture_info.valid = false;
	capture_info.missed = 0U;

	/* Si el sensor fallo antes, se vuelve a iniciar aqui */
	if ((!sensor_ready) && (!capture_Init()))
	{
		return false;
	}
	seen = inputs_GetSampleCount();
	start_ms = HAL_GetTick();
	first_ms = start_ms;

	while ((count < CAPTURE_SAMPLES) && ((HAL_GetTick() - start_ms) < CAPTURE_TIMEOUT_MS))
	{
		now = inputs_GetSampleCount();
		if (now == seen)
		{
			continue;   /* todavia no hay muestra nueva */
		}
		if (count == 0U)
		{
			first_ms = HAL_GetTick();
		}
		else
		{
			capture_info.missed += (now - seen) - 1U;
		}
		seen = now;

		if (!mpu6050_ReadAccel(&sample))
		{
			/* El bus quedo en mal estado. Una rafaga con huecos no sirve:
			 * se abandona, y la proxima llamada reinicia el sensor */
			sensor_ready = false;
			return false;
		}
		capture_x[count] = sample.x;
		capture_y[count] = sample.y;
		capture_z[count] = sample.z;
		count++;
	}

	capture_info.duration_ms = HAL_GetTick() - first_ms;
	capture_info.valid = (count == CAPTURE_SAMPLES);
	return capture_info.valid;
}

/* Si el sensor esta caido, intenta levantarlo una sola vez cada 2 s. Asi
 * una falla del bus no frena el lazo principal en cada llamada */
bool capture_ReadNow(mpu6050_accel_t *sample)
{
	static uint32_t last_retry_ms = 0U;

	if (!sensor_ready)
	{
		if ((HAL_GetTick() - last_retry_ms) < CAPTURE_RETRY_MS)
		{
			return false;
		}
		last_retry_ms = HAL_GetTick();
		sensor_ready = capture_TryInit();
		if (!sensor_ready)
		{
			return false;
		}
	}
	if (!mpu6050_ReadAccel(sample))
	{
		sensor_ready = false;
		last_retry_ms = HAL_GetTick();
		return false;
	}
	return true;
}

void capture_GetInfo(capture_info_t *info)
{
	*info = capture_info;
}

void capture_GetSample(uint16_t index, mpu6050_accel_t *sample)
{
	system_Assert(index < CAPTURE_SAMPLES);
	sample->x = capture_x[index];
	sample->y = capture_y[index];
	sample->z = capture_z[index];
}

/* Con la escala de +-2 g, 16384 cuentas son 1 g = 1000 mg */
int32_t capture_ToMilliG(int32_t counts)
{
	return (counts * 1000) / MPU6050_COUNTS_PER_G;
}
