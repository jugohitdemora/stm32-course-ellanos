/**
 ******************************************************************************
 * @file    game.h
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Juego de carreras contra el reloj, manejado con el acelerometro.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 */
#ifndef _GAME_H_
#define _GAME_H_

/* Tiempo entre dos pasos del juego. Enviar la imagen tarda unos 95 ms */
#define GAME_STEP_MS   120U

/* Empieza una carrera nueva: cuenta regresiva y toma el nivel de referencia */
void game_Start(void);

/* Un paso del juego: lee la inclinacion, mueve todo y dibuja. Se llama cada
 * GAME_STEP_MS desde el lazo principal */
void game_Step(void);

/* Termina el juego y deja el servo en el centro */
void game_Stop(void);

#endif /* _GAME_H_ */
