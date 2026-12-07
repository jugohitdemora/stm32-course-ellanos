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

/* Una vez, cuando el reloj y el LED de estado ya corren */
void app_Init(void);

/* Para siempre, desde el while (1) de main() */
void app_Loop(void);

#endif /* _APP_H_ */
