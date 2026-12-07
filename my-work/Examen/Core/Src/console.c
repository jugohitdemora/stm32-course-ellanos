/**
 ******************************************************************************
 * @file    console.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Consola de texto por USART2 (el puerto serial del ST-LINK).
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *      PA2 -> USART2_TX (AF7)      PA3 -> USART2_RX (AF7)
 *      115200 baudios, 8 bits, sin paridad, 1 bit de parada
 *
 *  Recepcion por DMA, con el mismo esquema de la Tarea 3.
 *
 *  USART2_RX = DMA1, stream 5, canal 4 (tabla de peticiones DMA1, RM0383).
 *  El DMA copia cada byte de USART2->DR a un bloque de memoria sin ocupar la
 *  CPU. La CPU recibe un aviso cuando la linea queda en reposo (IDLE) o
 *  cuando el bloque se llena.
 *
 *  Hay dos bloques, A y B, y cada uno tiene un dueno a la vez:
 *
 *      ready == false  -> el bloque es del DMA, que puede llenarlo.
 *      ready == true   -> el bloque es del lazo principal. El DMA no lo toca.
 *
 *  Mientras el lazo principal lee un bloque, el DMA llena el otro. Si los
 *  dos estan ocupados, la recepcion queda en pausa hasta que el lazo
 *  principal devuelva uno.
 *
 *  Un bloque no siempre trae una linea completa. Por eso cada byte pasa por
 *  console_AddByte(), que arma la linea hasta encontrar el Enter.
 *
 *  La transmision es bloqueante: console_Print() vuelve cuando el texto ya
 *  salio.
 ******************************************************************************
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "stm32f4xx_hal.h"
#include "console.h"
#include "system.h"

#define CONSOLE_BAUDRATE     115200U
#define CONSOLE_PRINT_MAX    160U    /* largo maximo de un console_Print */
#define CONSOLE_TX_TIMEOUT   200U    /* ms */
#define CONSOLE_BLOCK_SIZE   32U     /* bytes de cada bloque de recepcion */
#define CONSOLE_BLOCKS       2U
#define CONSOLE_IRQ_PRIO     2U
#define CONSOLE_BACKSPACE    0x08U
#define CONSOLE_DELETE       0x7FU

typedef struct
{
	uint8_t           data[CONSOLE_BLOCK_SIZE];
	volatile uint16_t size;    /* cuantos bytes llegaron */
	volatile bool     ready;   /* true: lo lee el lazo principal */
} console_block_t;

static UART_HandleTypeDef huart_console;
static DMA_HandleTypeDef  hdma_console_rx;

static console_block_t  rx_block[CONSOLE_BLOCKS];
static volatile uint8_t rx_dma_index = 0U;   /* bloque que llena el DMA   */
static volatile bool    rx_paused = false;
static uint8_t          read_index = 0U;     /* bloque que toca leer      */
static uint16_t         read_position = 0U;  /* siguiente byte del bloque */

/* Linea en construccion. Solo la toca el lazo principal */
static char    line_buffer[CONSOLE_LINE_MAX + 1U];
static uint8_t line_length = 0U;
static uint8_t previous_byte = 0U;

void USART2_IRQHandler(void);
void DMA1_Stream5_IRQHandler(void);

static void console_StartRx(void);
static void console_ReleaseBlock(void);
static bool console_AddByte(uint8_t new_byte);
static void console_SendBytes(const char *text, uint16_t length);

void console_Init(void)
{
	huart_console.Instance          = USART2;
	huart_console.Init.BaudRate     = CONSOLE_BAUDRATE;
	huart_console.Init.WordLength   = UART_WORDLENGTH_8B;
	huart_console.Init.StopBits     = UART_STOPBITS_1;
	huart_console.Init.Parity       = UART_PARITY_NONE;
	huart_console.Init.Mode         = UART_MODE_TX_RX;
	huart_console.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
	huart_console.Init.OverSampling = UART_OVERSAMPLING_16;
	if (HAL_UART_Init(&huart_console) != HAL_OK)   /* llama a HAL_UART_MspInit() */
	{
		system_ErrorHandler();
	}
	console_StartRx();
}

/* HAL_UART_Init() la llama antes de escribir los registros de USART2.
 * Aqui va el hardware que rodea a la UART: relojes, pines, DMA y NVIC. */
void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
	GPIO_InitTypeDef gpio = {0};

	if (huart->Instance != USART2)
	{
		return;
	}

	/* 1. Relojes. El del DMA va antes de HAL_DMA_Init() */
	__HAL_RCC_GPIOA_CLK_ENABLE();
	__HAL_RCC_USART2_CLK_ENABLE();
	__HAL_RCC_DMA1_CLK_ENABLE();

	/* 2. Pines PA2 (TX) y PA3 (RX) en funcion alterna 7 */
	gpio.Pin       = GPIO_PIN_2 | GPIO_PIN_3;
	gpio.Mode      = GPIO_MODE_AF_PP;
	gpio.Pull      = GPIO_PULLUP;
	gpio.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
	gpio.Alternate = GPIO_AF7_USART2;
	HAL_GPIO_Init(GPIOA, &gpio);

	/* 3. DMA de recepcion: del periferico a la memoria, byte a byte.
	 *    El origen es fijo (USART2->DR) y el destino avanza. */
	hdma_console_rx.Instance                 = DMA1_Stream5;
	hdma_console_rx.Init.Channel             = DMA_CHANNEL_4;
	hdma_console_rx.Init.Direction           = DMA_PERIPH_TO_MEMORY;
	hdma_console_rx.Init.PeriphInc           = DMA_PINC_DISABLE;
	hdma_console_rx.Init.MemInc              = DMA_MINC_ENABLE;
	hdma_console_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
	hdma_console_rx.Init.MemDataAlignment    = DMA_MDATAALIGN_BYTE;
	hdma_console_rx.Init.Mode                = DMA_NORMAL;
	hdma_console_rx.Init.Priority            = DMA_PRIORITY_LOW;
	hdma_console_rx.Init.FIFOMode            = DMA_FIFOMODE_DISABLE;
	if (HAL_DMA_Init(&hdma_console_rx) != HAL_OK)
	{
		system_ErrorHandler();
	}
	__HAL_LINKDMA(huart, hdmarx, hdma_console_rx);   /* une los dos handles */

	/* 4. Interrupciones: el stream del DMA y la USART */
	HAL_NVIC_SetPriority(DMA1_Stream5_IRQn, CONSOLE_IRQ_PRIO, 0U);
	HAL_NVIC_EnableIRQ(DMA1_Stream5_IRQn);
	HAL_NVIC_SetPriority(USART2_IRQn, CONSOLE_IRQ_PRIO, 0U);
	HAL_NVIC_EnableIRQ(USART2_IRQn);
}

void console_Print(const char *format, ...)
{
	static char text[CONSOLE_PRINT_MAX];
	va_list args;
	int length;

	va_start(args, format);
	length = vsnprintf(text, sizeof(text), format, args);
	va_end(args);

	if (length < 0)
	{
		return;
	}
	if ((size_t)length >= sizeof(text))
	{
		/* El texto no cupo: se envia lo que quedo en el arreglo */
		length = (int)sizeof(text) - 1;
	}
	console_SendBytes(text, (uint16_t)length);
}

bool console_ReadLine(char *line)
{
	console_block_t *block = &rx_block[read_index];
	bool line_done = false;

	if (!block->ready)
	{
		return false;
	}
	system_Assert(block->size <= CONSOLE_BLOCK_SIZE);

	/* Recorre el bloque hasta agotarlo o hasta completar una linea. Si la
	 * linea termina antes, el resto del bloque queda para la proxima vez */
	while ((read_position < block->size) && (!line_done))
	{
		line_done = console_AddByte(block->data[read_position]);
		read_position++;
	}
	if (read_position >= block->size)
	{
		console_ReleaseBlock();
	}
	if (line_done)
	{
		(void)memcpy(line, line_buffer, (size_t)line_length + 1U);
		line_length = 0U;
	}
	return line_done;
}

/* Pide al DMA hasta CONSOLE_BLOCK_SIZE bytes en el bloque rx_dma_index. La
 * recepcion termina con la linea en reposo o con el bloque lleno. La HAL
 * activa el aviso de medio bloque en cada arranque y aqui se apaga. */
static void console_StartRx(void)
{
	if (HAL_UARTEx_ReceiveToIdle_DMA(&huart_console, rx_block[rx_dma_index].data,
	                                 CONSOLE_BLOCK_SIZE) == HAL_OK)
	{
		__HAL_DMA_DISABLE_IT(&hdma_console_rx, DMA_IT_HT);
	}
}

/* Devuelve al DMA el bloque que se acaba de leer y pasa al otro. Si la
 * recepcion estaba en pausa, la reanuda sobre el bloque devuelto. Las dos
 * banderas se cambian con las interrupciones apagadas para que el callback
 * no corra entre una y otra. */
static void console_ReleaseBlock(void)
{
	bool restart;

	__disable_irq();
	rx_block[read_index].ready = false;
	restart = rx_paused;
	rx_paused = false;
	__enable_irq();

	if (restart)
	{
		rx_dma_index = read_index;
		console_StartRx();
	}
	read_index = (uint8_t)(1U - read_index);
	read_position = 0U;
}

/* Agrega un byte a la linea y hace el eco. Devuelve true con el Enter */
static bool console_AddByte(uint8_t new_byte)
{
	bool is_second_half = (new_byte == (uint8_t)'\n') && (previous_byte == (uint8_t)'\r');
	char echo = (char)new_byte;

	previous_byte = new_byte;
	if (is_second_half)
	{
		return false;   /* segunda mitad de \r\n: el Enter ya se atendio */
	}
	if ((new_byte == (uint8_t)'\r') || (new_byte == (uint8_t)'\n'))
	{
		line_buffer[line_length] = '\0';
		console_SendBytes("\r\n", 2U);
		return true;
	}
	if ((new_byte == CONSOLE_BACKSPACE) || (new_byte == CONSOLE_DELETE))
	{
		if (line_length > 0U)
		{
			line_length--;
			console_SendBytes("\b \b", 3U);   /* borra el caracter en pantalla */
		}
		return false;
	}
	if (line_length < CONSOLE_LINE_MAX)
	{
		line_buffer[line_length] = (char)new_byte;
		line_length++;
		console_SendBytes(&echo, 1U);
	}
	/* Si la linea ya esta llena, los bytes de mas se descartan */
	return false;
}

static void console_SendBytes(const char *text, uint16_t length)
{
	(void)HAL_UART_Transmit(&huart_console, (const uint8_t *)text, length, CONSOLE_TX_TIMEOUT);
}

/* ---- Interrupciones y callbacks de la HAL ---- */

void USART2_IRQHandler(void)
{
	HAL_UART_IRQHandler(&huart_console);    /* linea en reposo y errores */
}

void DMA1_Stream5_IRQHandler(void)
{
	HAL_DMA_IRQHandler(&hdma_console_rx);   /* bloque lleno y errores del DMA */
}

/* Termino una recepcion: el bloque pasa al lazo principal y el DMA sigue
 * con el otro, si esta libre */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
	uint8_t next;

	if (huart->Instance != USART2)
	{
		return;
	}
	rx_block[rx_dma_index].size  = Size;
	rx_block[rx_dma_index].ready = true;

	next = (uint8_t)(1U - rx_dma_index);
	if (!rx_block[next].ready)
	{
		rx_dma_index = next;
		console_StartRx();
	}
	else
	{
		rx_paused = true;
	}
}

/* Un error (ruido, sobreescritura) detiene la recepcion por DMA. Se vuelve
 * a pedir sobre el mismo bloque, salvo que este en pausa */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
	if ((huart->Instance == USART2) && (!rx_paused))
	{
		console_StartRx();
	}
}
