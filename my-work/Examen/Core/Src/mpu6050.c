/**
 ******************************************************************************
 * @file    mpu6050.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Acelerometro MPU-6050 (modulo GY-521), solo en el bus I2C 2.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  Registros que se usan:
 *
 *      0x19 SMPLRT_DIV    frecuencia de muestreo = base / (1 + SMPLRT_DIV)
 *      0x1A CONFIG        filtro pasa bajos (DLPF). Con DLPF = 1 la base es
 *                         1 kHz. Con DLPF = 0 (apagado) la base es 8 kHz.
 *      0x1C ACCEL_CONFIG  escala: 0 -> +-2 g (16384 cuentas por g)
 *      0x37 INT_PIN_CFG   0 -> INT activo en alto, pulso de 50 us
 *      0x38 INT_ENABLE    bit 0 = DATA_RDY: un pulso por cada muestra nueva
 *      0x3B ACCEL_XOUT_H  6 bytes: X, Y, Z, cada uno alto y luego bajo
 *      0x6B PWR_MGMT_1    al encender vale 0x40 (dormido). 0x01 lo despierta
 *                         0x80 reinicia todos los registros del sensor
 *                         y usa el giroscopio X como reloj, que es mas estable.
 *      0x75 WHO_AM_I      identificacion: 0x68 en un MPU-6050 original
 *
 *  1 kHz = base de 1 kHz / (1 + 0)  ->  DLPF = 1 y SMPLRT_DIV = 0
 ******************************************************************************
 */
#include "stm32f4xx_hal.h"
#include "mpu6050.h"
#include "i2c_bus.h"

#define MPU6050_BUS               I2C_BUS_2
#define MPU6050_REG_SMPLRT_DIV    0x19U
#define MPU6050_REG_CONFIG        0x1AU
#define MPU6050_REG_ACCEL_CONFIG  0x1CU
#define MPU6050_REG_INT_PIN_CFG   0x37U
#define MPU6050_REG_INT_ENABLE    0x38U
#define MPU6050_REG_ACCEL_XOUT_H  0x3BU
#define MPU6050_REG_PWR_MGMT_1    0x6BU
#define MPU6050_REG_WHO_AM_I      0x75U
#define MPU6050_RESET_DELAY_MS    100U   /* tiempo que tarda el reinicio */
#define MPU6050_WAKE_DELAY_MS     50U    /* tiempo para que arranque el reloj interno */
#define MPU6050_ACCEL_BYTES       6U

static uint8_t mpu_address;

static bool mpu6050_WriteReg(uint8_t reg, uint8_t value);

bool mpu6050_ReadWhoAmI(uint8_t address, uint8_t *who_am_i)
{
	return i2c_bus_Read(MPU6050_BUS, address, MPU6050_REG_WHO_AM_I, who_am_i, 1U);
}

bool mpu6050_Init(uint8_t address)
{
	bool ok;

	mpu_address = address;

	/* 0. Reinicio: todos los registros vuelven a su valor de encendido. Asi
	 * no queda ninguna configuracion vieja o danada por ruido en el bus */
	ok = mpu6050_WriteReg(MPU6050_REG_PWR_MGMT_1, 0x80U);
	HAL_Delay(MPU6050_RESET_DELAY_MS);

	/* 1. Despertar: sale del modo dormido y cambia al reloj del giroscopio */
	ok = ok && mpu6050_WriteReg(MPU6050_REG_PWR_MGMT_1, 0x01U);
	HAL_Delay(MPU6050_WAKE_DELAY_MS);

	/* 2. Filtro pasa bajos en 1 (184 Hz): la base de muestreo queda en 1 kHz */
	ok = ok && mpu6050_WriteReg(MPU6050_REG_CONFIG, 0x01U);

	/* 3. Sin divisor: 1 kHz / (1 + 0) = 1 kHz */
	ok = ok && mpu6050_WriteReg(MPU6050_REG_SMPLRT_DIV, 0x00U);

	/* 4. Escala del acelerometro: +-2 g */
	ok = ok && mpu6050_WriteReg(MPU6050_REG_ACCEL_CONFIG, 0x00U);

	/* 5. Pin INT: activo en alto, pulso corto por cada muestra nueva */
	ok = ok && mpu6050_WriteReg(MPU6050_REG_INT_PIN_CFG, 0x00U);
	ok = ok && mpu6050_WriteReg(MPU6050_REG_INT_ENABLE, 0x01U);

	return ok;
}

bool mpu6050_ReadAccel(mpu6050_accel_t *accel)
{
	uint8_t raw[MPU6050_ACCEL_BYTES] = {0};

	if (!i2c_bus_Read(MPU6050_BUS, mpu_address, MPU6050_REG_ACCEL_XOUT_H, raw, MPU6050_ACCEL_BYTES))
	{
		return false;
	}
	/* Cada eje llega en dos bytes, primero el alto. Se unen en 16 bits con signo */
	accel->x = (int16_t)(((uint16_t)raw[0] << 8) | raw[1]);
	accel->y = (int16_t)(((uint16_t)raw[2] << 8) | raw[3]);
	accel->z = (int16_t)(((uint16_t)raw[4] << 8) | raw[5]);
	return true;
}

static bool mpu6050_WriteReg(uint8_t reg, uint8_t value)
{
	return i2c_bus_Write(MPU6050_BUS, mpu_address, reg, &value, 1U);
}
