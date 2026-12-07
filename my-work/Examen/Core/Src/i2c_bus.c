/**
 ******************************************************************************
 * @file    i2c_bus.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Los dos buses I2C del montaje y sus operaciones basicas.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  Bus 1 (I2C1, 100 kHz): PB8 = SCL (AF4), PB7 = SDA (AF4)
 *      DS1307 (0x68), memoria del Tiny RTC (0x50) y OLED (0x3C).
 *      Va a 100 kHz porque el DS1307 no admite mas.
 *  Bus 2 (I2C2, 400 kHz): PB10 = SCL (AF4), PB9 = SDA (AF9)
 *      MPU-6050 (0x68). Va solo: tiene la misma direccion que el DS1307 y
 *      necesita velocidad para muestrear a 1 kHz.
 *
 *  Las lineas I2C son de colector abierto: nadie las pone en alto, solo las
 *  sueltan, y una resistencia de pull-up las sube. Sin pull-up el bus no
 *  funciona. El bus 1 usa las resistencias del modulo OLED.
 *
 *  Todas las operaciones son bloqueantes con tiempo limite: si un modulo no
 *  esta, la funcion devuelve false y el programa sigue.
 *
 *  Un pico de ruido o un cable flojo puede dejar el bus trabado en mitad de
 *  una transferencia. Por eso, cuando una lectura o escritura falla, el bus
 *  se libera y se inicia de nuevo: la siguiente operacion ya lo encuentra
 *  sano.
 ******************************************************************************
 */
#include "stm32f4xx_hal.h"
#include "i2c_bus.h"

#define I2C_BUS_TIMEOUT_MS     300U   /* alcanza para los 1024 bytes de la OLED */
#define I2C_BUS_DELAY_LOOPS    600U   /* unos 50 us a 100 MHz */

/* Descripcion fija de los pines de cada bus */
typedef struct
{
	I2C_TypeDef *instance;
	uint32_t speed_hz;
	uint16_t scl_pin;
	uint16_t sda_pin;
	uint8_t scl_af;
	uint8_t sda_af;
} i2c_bus_pins_t;

/* Los dos buses usan pines del puerto B */
static const i2c_bus_pins_t bus_pins[I2C_BUS_COUNT] =
{
	{ I2C1, 100000U, GPIO_PIN_8,  GPIO_PIN_7, GPIO_AF4_I2C1, GPIO_AF4_I2C1 },
	{ I2C2, 400000U, GPIO_PIN_10, GPIO_PIN_9, GPIO_AF4_I2C2, GPIO_AF9_I2C2 }
};

static I2C_HandleTypeDef bus_handles[I2C_BUS_COUNT];
static bool bus_pullups[I2C_BUS_COUNT] = { false, false };   /* como se pidio cada bus */

static void i2c_bus_PinInit(uint16_t pin, uint8_t alternate, uint32_t pull);
static void i2c_bus_SoftDelay(void);
static void i2c_bus_Recover(i2c_bus_t bus);

bool i2c_bus_Init(i2c_bus_t bus, bool internal_pullups)
{
	I2C_HandleTypeDef *handle = &bus_handles[bus];
	uint32_t pull;

	bus_pullups[bus] = internal_pullups;

	/* 0. Si el micro se reinicio en mitad de una transferencia, un esclavo
	 * puede haber quedado esperando: se libera antes de empezar */
	i2c_bus_Recover(bus);

	/* 1. Relojes, y un reinicio del periferico para partir de cero */
	__HAL_RCC_GPIOB_CLK_ENABLE();
	if (bus == I2C_BUS_1)
	{
		__HAL_RCC_I2C1_CLK_ENABLE();
		__HAL_RCC_I2C1_FORCE_RESET();
		__HAL_RCC_I2C1_RELEASE_RESET();
	}
	else
	{
		__HAL_RCC_I2C2_CLK_ENABLE();
		__HAL_RCC_I2C2_FORCE_RESET();
		__HAL_RCC_I2C2_RELEASE_RESET();
	}

	/* 2. Pines: funcion alterna en colector abierto */
	pull = internal_pullups ? GPIO_PULLUP : GPIO_NOPULL;
	i2c_bus_PinInit(bus_pins[bus].scl_pin, bus_pins[bus].scl_af, pull);
	i2c_bus_PinInit(bus_pins[bus].sda_pin, bus_pins[bus].sda_af, pull);

	/* 3. Periferico: maestro, direcciones de 7 bits */
	handle->Instance             = bus_pins[bus].instance;
	handle->Init.ClockSpeed      = bus_pins[bus].speed_hz;
	handle->Init.DutyCycle       = I2C_DUTYCYCLE_2;
	handle->Init.OwnAddress1     = 0U;
	handle->Init.AddressingMode  = I2C_ADDRESSINGMODE_7BIT;
	handle->Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
	handle->Init.OwnAddress2     = 0U;
	handle->Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
	handle->Init.NoStretchMode   = I2C_NOSTRETCH_DISABLE;

	return HAL_I2C_Init(handle) == HAL_OK;
}

bool i2c_bus_Write(i2c_bus_t bus, uint8_t address, uint8_t reg, const uint8_t *data, uint16_t length)
{
	bool ok;

	/* La HAL pide el puntero sin const, pero no modifica los datos */
	ok = HAL_I2C_Mem_Write(&bus_handles[bus], (uint16_t)(address << 1), reg, I2C_MEMADD_SIZE_8BIT,
	                       (uint8_t *)(uintptr_t)data, length, I2C_BUS_TIMEOUT_MS) == HAL_OK;
	if (!ok)
	{
		/* Deja el bus listo para el siguiente intento */
		(void)i2c_bus_Init(bus, bus_pullups[bus]);
	}
	return ok;
}

bool i2c_bus_Read(i2c_bus_t bus, uint8_t address, uint8_t reg, uint8_t *data, uint16_t length)
{
	bool ok;

	ok = HAL_I2C_Mem_Read(&bus_handles[bus], (uint16_t)(address << 1), reg, I2C_MEMADD_SIZE_8BIT,
	                      data, length, I2C_BUS_TIMEOUT_MS) == HAL_OK;
	if (!ok)
	{
		(void)i2c_bus_Init(bus, bus_pullups[bus]);
	}
	return ok;
}

/* Libera un bus trabado. Un esclavo que quedo a mitad de un byte mantiene
 * SDA en bajo hasta recibir los pulsos de reloj que le faltan: se le dan 9
 * pulsos con SDA suelta y despues una condicion de STOP. */
static void i2c_bus_Recover(i2c_bus_t bus)
{
	GPIO_InitTypeDef gpio = {0};
	uint16_t scl_pin = bus_pins[bus].scl_pin;
	uint16_t sda_pin = bus_pins[bus].sda_pin;
	uint8_t pulse;

	__HAL_RCC_GPIOB_CLK_ENABLE();
	HAL_GPIO_WritePin(GPIOB, scl_pin | sda_pin, GPIO_PIN_SET);
	gpio.Pin   = scl_pin | sda_pin;
	gpio.Mode  = GPIO_MODE_OUTPUT_OD;
	gpio.Pull  = GPIO_PULLUP;
	gpio.Speed = GPIO_SPEED_FREQ_LOW;
	HAL_GPIO_Init(GPIOB, &gpio);

	for (pulse = 0U; pulse < 9U; pulse++)
	{
		HAL_GPIO_WritePin(GPIOB, scl_pin, GPIO_PIN_RESET);
		i2c_bus_SoftDelay();
		HAL_GPIO_WritePin(GPIOB, scl_pin, GPIO_PIN_SET);
		i2c_bus_SoftDelay();
	}

	/* STOP: SDA sube mientras SCL esta en alto */
	HAL_GPIO_WritePin(GPIOB, scl_pin, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(GPIOB, sda_pin, GPIO_PIN_RESET);
	i2c_bus_SoftDelay();
	HAL_GPIO_WritePin(GPIOB, scl_pin, GPIO_PIN_SET);
	i2c_bus_SoftDelay();
	HAL_GPIO_WritePin(GPIOB, sda_pin, GPIO_PIN_SET);
	i2c_bus_SoftDelay();
}

/* Espera corta, de decenas de microsegundos: da un bus de pocos kHz */
static void i2c_bus_SoftDelay(void)
{
	volatile uint32_t i;

	for (i = 0U; i < I2C_BUS_DELAY_LOOPS; i++)
	{
		/* solo gasta tiempo */
	}
}

static void i2c_bus_PinInit(uint16_t pin, uint8_t alternate, uint32_t pull)
{
	GPIO_InitTypeDef gpio = {0};

	gpio.Pin       = pin;
	gpio.Mode      = GPIO_MODE_AF_OD;
	gpio.Pull      = pull;
	gpio.Speed     = GPIO_SPEED_FREQ_HIGH;
	gpio.Alternate = alternate;
	HAL_GPIO_Init(GPIOB, &gpio);
}

uint32_t i2c_bus_GetLastError(i2c_bus_t bus)
{
	return HAL_I2C_GetError(&bus_handles[bus]);
}
