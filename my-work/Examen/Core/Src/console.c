/**
 ******************************************************************************
 * @file    console.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Consola de texto por USART2 (el puerto serial del ST-LINK).
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  Primera version de la consola: envia de forma bloqueante y recibe por
 *  interrupcion, byte a byte, hacia una cola circular. En la parte 2 la
 *  recepcion pasa a DMA.
 *
 *  Cola circular: head es donde escribe la interrupcion y tail donde lee el
 *  lazo principal. Esta vacia cuando head == tail.
 *
 *        tail            head
 *         v               v
 *      [ . a b c d e f g . . . ]
 *
 *      PA2 -> USART2_TX (AF7)      PA3 -> USART2_RX (AF7)
 *      115200 baudios, 8 bits, sin paridad, 1 bit de parada
 ******************************************************************************
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "stm32f4xx_hal.h"
#include "console.h"
#include "system.h"

#define CONSOLE_BAUDRATE     115200U
#define CONSOLE_LINE_MAX     160U    /* largo maximo de un console_Print */
#define CONSOLE_TX_TIMEOUT   200U    /* ms */
#define CONSOLE_RX_SIZE      64U     /* bytes de la cola de recepcion */
#define CONSOLE_IRQ_PRIO     1U

static UART_HandleTypeDef huart_console;
static volatile uint8_t rx_queue[CONSOLE_RX_SIZE];
static volatile uint8_t rx_head;
static volatile uint8_t rx_tail;

void USART2_IRQHandler(void);

void console_Init(void)
{
	GPIO_InitTypeDef gpio = {0};

	/* 1. Relojes */
	__HAL_RCC_GPIOA_CLK_ENABLE();
	__HAL_RCC_USART2_CLK_ENABLE();

	/* 2. Pines en funcion alterna 7 */
	gpio.Pin       = GPIO_PIN_2 | GPIO_PIN_3;
	gpio.Mode      = GPIO_MODE_AF_PP;
	gpio.Pull      = GPIO_PULLUP;
	gpio.Speed     = GPIO_SPEED_FREQ_LOW;
	gpio.Alternate = GPIO_AF7_USART2;
	HAL_GPIO_Init(GPIOA, &gpio);

	/* 3. USART2 */
	huart_console.Instance          = USART2;
	huart_console.Init.BaudRate     = CONSOLE_BAUDRATE;
	huart_console.Init.WordLength   = UART_WORDLENGTH_8B;
	huart_console.Init.StopBits     = UART_STOPBITS_1;
	huart_console.Init.Parity       = UART_PARITY_NONE;
	huart_console.Init.Mode         = UART_MODE_TX_RX;
	huart_console.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
	huart_console.Init.OverSampling = UART_OVERSAMPLING_16;
	if (HAL_UART_Init(&huart_console) != HAL_OK)
	{
		system_ErrorHandler();
	}

	/* 4. Interrupcion por cada byte recibido (bandera RXNE) */
	HAL_NVIC_SetPriority(USART2_IRQn, CONSOLE_IRQ_PRIO, 0U);
	HAL_NVIC_EnableIRQ(USART2_IRQn);
	__HAL_UART_ENABLE_IT(&huart_console, UART_IT_RXNE);
}

void console_Print(const char *format, ...)
{
	static char line[CONSOLE_LINE_MAX];
	va_list args;
	int length;

	va_start(args, format);
	length = vsnprintf(line, sizeof(line), format, args);
	va_end(args);

	if (length < 0)
	{
		return;
	}
	if ((size_t)length >= sizeof(line))
	{
		/* El texto no cupo: se envia lo que quedo en el arreglo */
		length = (int)sizeof(line) - 1;
	}
	(void)HAL_UART_Transmit(&huart_console, (uint8_t *)line, (uint16_t)length, CONSOLE_TX_TIMEOUT);
}

bool console_ReadChar(char *c)
{
	if (rx_tail == rx_head)
	{
		return false;   /* cola vacia */
	}
	*c = (char)rx_queue[rx_tail];
	rx_tail = (uint8_t)((rx_tail + 1U) % CONSOLE_RX_SIZE);
	return true;
}

/* Llega un byte: se guarda en la cola. Leer DR limpia las banderas RXNE y ORE */
void USART2_IRQHandler(void)
{
	uint32_t status = USART2->SR;
	uint8_t byte = (uint8_t)USART2->DR;
	uint8_t next;

	if ((status & USART_SR_RXNE) != 0U)
	{
		next = (uint8_t)((rx_head + 1U) % CONSOLE_RX_SIZE);
		if (next != rx_tail)
		{
			rx_queue[rx_head] = byte;
			rx_head = next;
		}
		/* Si la cola esta llena el byte se descarta */
	}
}
