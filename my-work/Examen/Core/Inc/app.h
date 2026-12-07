/**
 ******************************************************************************
 * @file    app.h
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Las dos funciones de la aplicacion que llama main().
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#ifndef _APP_H_
#define _APP_H_

/* Modos del sistema. Se cambia con el pulsador o con el comando mode */
typedef enum
{
	APP_MODE_CAPTURE = 0,   /* pantalla de estado y captura por comandos */
	APP_MODE_GAME    = 1    /* juego de carreras                         */
} app_mode_t;

/* Una vez, cuando el reloj y el LED de estado ya corren */
void app_Init(void);

/* Para siempre, desde el while (1) de main() */
void app_Loop(void);

/* Cambia de modo. Entrar al juego empieza una carrera nueva */
void app_SetMode(app_mode_t mode);

#endif /* _APP_H_ */
