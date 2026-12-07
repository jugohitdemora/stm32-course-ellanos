/**
 ******************************************************************************
 * @file    main.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Arranque del programa: HAL, reloj, LED de estado y aplicacion.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  La logica del parcial esta en app.c, que aporta app_Init() y app_Loop().
 *
 *  Regla del latido: el LED de estado parpadea siempre desde la interrupcion
 *  de TIM2.
 *    - El LED se detiene             -> la CPU esta bloqueada.
 *    - El LED parpadea, sin respuesta -> la CPU esta bien, falla otra cosa.
 ******************************************************************************
 */
#include "stm32f4xx_hal.h"
#include "system.h"
#include "heartbeat.h"
#include "app.h"

int main(void)
{
	(void)HAL_Init();        /* SysTick de 1 ms para HAL_GetTick y HAL_Delay */
	system_ClockConfig();    /* 100 MHz con el PLL                           */
	heartbeat_Init(250U);    /* conmuta cada 250 ms                          */
	app_Init();              /* perifericos y mensaje de inicio              */

	while (1)
	{
		app_Loop();          /* una vuelta del ciclo principal               */
	}
}
