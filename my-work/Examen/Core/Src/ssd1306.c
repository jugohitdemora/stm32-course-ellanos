/**
 ******************************************************************************
 * @file    ssd1306.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Pantalla OLED SSD1306 de 128 x 64, en el bus I2C 1.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  La pantalla no tiene "dibujar linea": solo recibe bytes. Por eso la imagen
 *  se arma primero en un arreglo en RAM (frame) y luego se envia completa.
 *
 *  Organizacion de la memoria de la pantalla: 8 paginas de 128 bytes.
 *  Cada byte es una columna de 8 pixeles, el bit 0 arriba:
 *
 *      pagina 0 -> filas  0 a  7
 *      pagina 1 -> filas  8 a 15
 *      ...
 *      pagina 7 -> filas 56 a 63
 *
 *      pixel (x, y) -> byte frame[(y / 8) * 128 + x], bit (y % 8)
 *
 *  Cada transferencia I2C empieza con un byte de control:
 *      0x00 -> lo que sigue son comandos
 *      0x40 -> lo que sigue son datos de imagen
 *  Ese byte se envia en el lugar del "registro" de i2c_bus_Write().
 ******************************************************************************
 */
#include <string.h>
#include "ssd1306.h"
#include "i2c_bus.h"

#define SSD1306_BUS            I2C_BUS_1
#define SSD1306_CTRL_COMMAND   0x00U
#define SSD1306_CTRL_DATA      0x40U
#define SSD1306_PAGES          (SSD1306_HEIGHT / 8U)
#define SSD1306_FRAME_BYTES    (SSD1306_WIDTH * SSD1306_PAGES)   /* 1024 */

/* Secuencia de encendido para un panel de 128 x 64 con bomba de carga interna */
static const uint8_t init_commands[] =
{
	0xAEU,          /* pantalla apagada mientras se configura              */
	0xD5U, 0x80U,   /* divisor del reloj interno: valor recomendado        */
	0xA8U, 0x3FU,   /* multiplexado: 64 filas (0x3F = 63)                  */
	0xD3U, 0x00U,   /* sin desplazamiento vertical                         */
	0x40U,          /* la fila 0 de la RAM es la primera fila visible      */
	0x8DU, 0x14U,   /* bomba de carga encendida: genera el voltaje del panel */
	0x20U, 0x00U,   /* direccionamiento horizontal: avanza solo por columnas y paginas */
	0xA1U,          /* columna 127 a la izquierda (imagen sin espejo)      */
	0xC8U,          /* barrido de abajo hacia arriba (imagen al derecho)   */
	0xDAU, 0x12U,   /* cableado de las filas del panel de 128 x 64         */
	0x81U, 0xCFU,   /* contraste                                           */
	0xD9U, 0xF1U,   /* tiempos de precarga                                 */
	0xDBU, 0x40U,   /* nivel de VCOMH                                      */
	0xA4U,          /* muestra el contenido de la RAM                      */
	0xA6U,          /* pixel en 1 = encendido (no invertido)               */
	0xAFU           /* pantalla encendida                                  */
};

/* Antes de cada imagen: ventana completa, columnas 0 a 127 y paginas 0 a 7 */
static const uint8_t window_commands[] =
{
	0x21U, 0x00U, 0x7FU,
	0x22U, 0x00U, 0x07U
};

/* Letras de 5 columnas x 7 filas. Cada byte es una columna, el bit 0 arriba.
 * Ejemplo, el '1':   columnas 0x00 0x42 0x7F 0x40 0x00
 *
 *      . . # . .
 *      . # # . .
 *      . . # . .
 *      . . # . .
 *      . . # . .
 *      . . # . .
 *      . # # # .
 */
#define SSD1306_FONT_COLUMNS   5U
#define SSD1306_FONT_ROWS      7U
#define SSD1306_FONT_ADVANCE   6U    /* 5 columnas de letra + 1 de espacio */

/* La tabla cubre los caracteres ASCII del espacio (0x20) a la Z (0x5A), en
 * orden. El dibujo de un caracter c esta en la fila c - 0x20, sin buscar.
 * Las minusculas se dibujan como mayusculas.
 *
 * Fuente: tipografia clasica de 5 x 7 puntos de las pantallas de caracteres.
 * Los valores coinciden con glcdfont.c de la biblioteca Adafruit GFX
 * (Adafruit Industries, licencia BSD),
 * https://github.com/adafruit/Adafruit-GFX-Library */
#define SSD1306_FONT_FIRST     0x20U   /* espacio */
#define SSD1306_FONT_LAST      0x5AU   /* Z       */

static const uint8_t font_glyphs[][SSD1306_FONT_COLUMNS] =
{
	{ 0x00U, 0x00U, 0x00U, 0x00U, 0x00U },   /* espacio */
	{ 0x00U, 0x00U, 0x5FU, 0x00U, 0x00U },   /* ! */
	{ 0x00U, 0x07U, 0x00U, 0x07U, 0x00U },   /* " */
	{ 0x14U, 0x7FU, 0x14U, 0x7FU, 0x14U },   /* # */
	{ 0x24U, 0x2AU, 0x7FU, 0x2AU, 0x12U },   /* $ */
	{ 0x23U, 0x13U, 0x08U, 0x64U, 0x62U },   /* % */
	{ 0x36U, 0x49U, 0x55U, 0x22U, 0x50U },   /* & */
	{ 0x00U, 0x05U, 0x03U, 0x00U, 0x00U },   /* ' */
	{ 0x00U, 0x1CU, 0x22U, 0x41U, 0x00U },   /* ( */
	{ 0x00U, 0x41U, 0x22U, 0x1CU, 0x00U },   /* ) */
	{ 0x14U, 0x08U, 0x3EU, 0x08U, 0x14U },   /* * */
	{ 0x08U, 0x08U, 0x3EU, 0x08U, 0x08U },   /* + */
	{ 0x00U, 0x50U, 0x30U, 0x00U, 0x00U },   /* , */
	{ 0x08U, 0x08U, 0x08U, 0x08U, 0x08U },   /* - */
	{ 0x00U, 0x60U, 0x60U, 0x00U, 0x00U },   /* . */
	{ 0x20U, 0x10U, 0x08U, 0x04U, 0x02U },   /* / */
	{ 0x3EU, 0x51U, 0x49U, 0x45U, 0x3EU },   /* 0 */
	{ 0x00U, 0x42U, 0x7FU, 0x40U, 0x00U },   /* 1 */
	{ 0x42U, 0x61U, 0x51U, 0x49U, 0x46U },   /* 2 */
	{ 0x21U, 0x41U, 0x45U, 0x4BU, 0x31U },   /* 3 */
	{ 0x18U, 0x14U, 0x12U, 0x7FU, 0x10U },   /* 4 */
	{ 0x27U, 0x45U, 0x45U, 0x45U, 0x39U },   /* 5 */
	{ 0x3CU, 0x4AU, 0x49U, 0x49U, 0x30U },   /* 6 */
	{ 0x01U, 0x71U, 0x09U, 0x05U, 0x03U },   /* 7 */
	{ 0x36U, 0x49U, 0x49U, 0x49U, 0x36U },   /* 8 */
	{ 0x06U, 0x49U, 0x49U, 0x29U, 0x1EU },   /* 9 */
	{ 0x00U, 0x36U, 0x36U, 0x00U, 0x00U },   /* : */
	{ 0x00U, 0x56U, 0x36U, 0x00U, 0x00U },   /* ; */
	{ 0x08U, 0x14U, 0x22U, 0x41U, 0x00U },   /* < */
	{ 0x14U, 0x14U, 0x14U, 0x14U, 0x14U },   /* = */
	{ 0x00U, 0x41U, 0x22U, 0x14U, 0x08U },   /* > */
	{ 0x02U, 0x01U, 0x51U, 0x09U, 0x06U },   /* ? */
	{ 0x32U, 0x49U, 0x79U, 0x41U, 0x3EU },   /* @ */
	{ 0x7EU, 0x11U, 0x11U, 0x11U, 0x7EU },   /* A */
	{ 0x7FU, 0x49U, 0x49U, 0x49U, 0x36U },   /* B */
	{ 0x3EU, 0x41U, 0x41U, 0x41U, 0x22U },   /* C */
	{ 0x7FU, 0x41U, 0x41U, 0x22U, 0x1CU },   /* D */
	{ 0x7FU, 0x49U, 0x49U, 0x49U, 0x41U },   /* E */
	{ 0x7FU, 0x09U, 0x09U, 0x09U, 0x01U },   /* F */
	{ 0x3EU, 0x41U, 0x49U, 0x49U, 0x7AU },   /* G */
	{ 0x7FU, 0x08U, 0x08U, 0x08U, 0x7FU },   /* H */
	{ 0x00U, 0x41U, 0x7FU, 0x41U, 0x00U },   /* I */
	{ 0x20U, 0x40U, 0x41U, 0x3FU, 0x01U },   /* J */
	{ 0x7FU, 0x08U, 0x14U, 0x22U, 0x41U },   /* K */
	{ 0x7FU, 0x40U, 0x40U, 0x40U, 0x40U },   /* L */
	{ 0x7FU, 0x02U, 0x0CU, 0x02U, 0x7FU },   /* M */
	{ 0x7FU, 0x04U, 0x08U, 0x10U, 0x7FU },   /* N */
	{ 0x3EU, 0x41U, 0x41U, 0x41U, 0x3EU },   /* O */
	{ 0x7FU, 0x09U, 0x09U, 0x09U, 0x06U },   /* P */
	{ 0x3EU, 0x41U, 0x51U, 0x21U, 0x5EU },   /* Q */
	{ 0x7FU, 0x09U, 0x19U, 0x29U, 0x46U },   /* R */
	{ 0x46U, 0x49U, 0x49U, 0x49U, 0x31U },   /* S */
	{ 0x01U, 0x01U, 0x7FU, 0x01U, 0x01U },   /* T */
	{ 0x3FU, 0x40U, 0x40U, 0x40U, 0x3FU },   /* U */
	{ 0x1FU, 0x20U, 0x40U, 0x20U, 0x1FU },   /* V */
	{ 0x3FU, 0x40U, 0x38U, 0x40U, 0x3FU },   /* W */
	{ 0x63U, 0x14U, 0x08U, 0x14U, 0x63U },   /* X */
	{ 0x07U, 0x08U, 0x70U, 0x08U, 0x07U },   /* Y */
	{ 0x61U, 0x51U, 0x49U, 0x45U, 0x43U }    /* Z */
};

static uint8_t frame[SSD1306_FRAME_BYTES];
static uint8_t oled_address;
static bool    oled_ready = false;   /* false: hay que enviar la configuracion */

static const uint8_t *ssd1306_FindGlyph(char c);

bool ssd1306_Init(uint8_t address)
{
	oled_address = address;
	ssd1306_Clear();
	oled_ready = false;        /* la primera actualizacion envia la configuracion */
	return ssd1306_Update();
}

void ssd1306_Clear(void)
{
	(void)memset(frame, 0, sizeof(frame));
}

void ssd1306_DrawPixel(uint8_t x, uint8_t y, bool on)
{
	uint16_t index;
	uint8_t mask;

	if ((x >= SSD1306_WIDTH) || (y >= SSD1306_HEIGHT))
	{
		return;   /* fuera de la pantalla: se ignora */
	}
	index = (uint16_t)(((uint16_t)(y / 8U) * SSD1306_WIDTH) + x);
	mask  = (uint8_t)(1U << (y % 8U));
	if (on)
	{
		frame[index] |= mask;
	}
	else
	{
		frame[index] &= (uint8_t)~mask;
	}
}

void ssd1306_FillRect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, bool on)
{
	uint16_t column;
	uint16_t row;

	for (row = y; (row < ((uint16_t)y + height)) && (row < SSD1306_HEIGHT); row++)
	{
		for (column = x; (column < ((uint16_t)x + width)) && (column < SSD1306_WIDTH); column++)
		{
			ssd1306_DrawPixel((uint8_t)column, (uint8_t)row, on);
		}
	}
}

void ssd1306_DrawText(uint8_t x, uint8_t y, const char *text, uint8_t scale)
{
	const uint8_t *glyph;
	uint16_t cursor = x;
	uint8_t column;
	uint8_t row;

	while ((*text != '\0') && (cursor < SSD1306_WIDTH))
	{
		glyph = ssd1306_FindGlyph(*text);
		for (column = 0U; (glyph != NULL) && (column < SSD1306_FONT_COLUMNS); column++)
		{
			for (row = 0U; row < SSD1306_FONT_ROWS; row++)
			{
				/* Cada punto de la letra se dibuja como un cuadro de scale x scale */
				if ((glyph[column] & (uint8_t)(1U << row)) != 0U)
				{
					ssd1306_FillRect((uint8_t)(cursor + ((uint16_t)column * scale)),
					                 (uint8_t)(y + (row * scale)), scale, scale, true);
				}
			}
		}
		cursor += (uint16_t)SSD1306_FONT_ADVANCE * scale;
		text++;
	}
}

bool ssd1306_Update(void)
{
	/* Si el envio anterior fallo, la pantalla pudo quedar a medias o haberse
	 * reiniciado: se configura otra vez antes de enviar la imagen */
	if (!oled_ready)
	{
		oled_ready = i2c_bus_Write(SSD1306_BUS, oled_address, SSD1306_CTRL_COMMAND, init_commands, sizeof(init_commands));
		if (!oled_ready)
		{
			return false;
		}
	}
	oled_ready = i2c_bus_Write(SSD1306_BUS, oled_address, SSD1306_CTRL_COMMAND, window_commands, sizeof(window_commands));
	if (oled_ready)
	{
		oled_ready = i2c_bus_Write(SSD1306_BUS, oled_address, SSD1306_CTRL_DATA, frame, SSD1306_FRAME_BYTES);
	}
	return oled_ready;
}

bool ssd1306_SetInverted(bool inverted)
{
	/* 0xA7 = imagen invertida, 0xA6 = imagen normal */
	uint8_t command = inverted ? 0xA7U : 0xA6U;

	return i2c_bus_Write(SSD1306_BUS, oled_address, SSD1306_CTRL_COMMAND, &command, 1U);
}

/* Devuelve el dibujo de un caracter. NULL si no esta en la tabla, y
 * entonces sale en blanco */
static const uint8_t *ssd1306_FindGlyph(char c)
{
	uint8_t code = (uint8_t)c;

	if ((code >= (uint8_t)'a') && (code <= (uint8_t)'z'))
	{
		code = (uint8_t)(code - 0x20U);   /* 'a' - 'A' = 0x20: pasa a mayuscula */
	}
	if ((code < SSD1306_FONT_FIRST) || (code > SSD1306_FONT_LAST))
	{
		return NULL;
	}
	return font_glyphs[code - SSD1306_FONT_FIRST];
}
