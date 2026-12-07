/**
 ******************************************************************************
 * @file    ssd1306.h
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Pantalla OLED SSD1306 de 128 x 64, en el bus I2C 1.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#ifndef _SSD1306_H_
#define _SSD1306_H_

#include <stdbool.h>
#include <stdint.h>

#define SSD1306_WIDTH    128U
#define SSD1306_HEIGHT   64U

/* Enciende y configura la pantalla. address: 0x3C o 0x3D segun el modulo */
bool ssd1306_Init(uint8_t address);

/* Las funciones de dibujo solo cambian la copia en RAM de la imagen.
 * Nada aparece en la pantalla hasta llamar ssd1306_Update(). */
void ssd1306_Clear(void);
void ssd1306_DrawPixel(uint8_t x, uint8_t y, bool on);
void ssd1306_FillRect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, bool on);

/* Escribe un texto con la esquina superior izquierda en (x, y). Cada letra
 * mide 5 x 7 pixeles multiplicados por scale, y avanza 6 x scale. Conoce
 * mayusculas, digitos y signos. Las minusculas salen como mayusculas. */
void ssd1306_DrawText(uint8_t x, uint8_t y, const char *text, uint8_t scale);

/* Envia la imagen completa a la pantalla (unos 95 ms a 100 kHz) */
bool ssd1306_Update(void);

/* true: la pantalla muestra encendido lo apagado y al reves. Es un comando
 * de la pantalla y actua de inmediato, sin enviar la imagen otra vez */
bool ssd1306_SetInverted(bool inverted);

#endif /* _SSD1306_H_ */
