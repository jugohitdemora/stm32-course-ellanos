/**
 ******************************************************************************
 * @file    game.c
 * @author  Emanuel Llanos Diaz <ellanos@unal.edu.co>
 * @brief   Juego de carreras contra el reloj, manejado con el acelerometro.
 *          Parcial Taller 5 - NUCLEO-F411RE
 ******************************************************************************
 *
 *  La tarjeta es el control: inclinarla al frente acelera, hacia atras frena
 *  y hacia los lados mueve el carro. Hay que recorrer una distancia fija en
 *  el menor tiempo, esquivando obstaculos. Hay tres vidas: cada choque quita
 *  una, deja el carro quieto y la pantalla da un destello (se invierte
 *  durante un paso). Sin vidas se acaba la carrera. De vez en cuando baja
 *  un corazon en lugar de un obstaculo: tocarlo da una vida mas, y se
 *  pueden acumular.
 *
 *      +------------------+---------+
 *      | :    :  ##  :    | TIEMPO  |     pista de 4 carriles a la izquierda
 *      | :    :    : :    | 12.3 S  |     datos a la derecha
 *      | :    :    : :    | META    |
 *      | :  ##:    : :    | 45 %    |
 *      | :    : [] : :    | VIDAS   |     [] = carro    ## = obstaculo
 *      +------------------+ 3       |
 *
 *  Maquina de estados:
 *
 *      COUNTDOWN --(3 s, toma el nivel)--> RACING --(meta o sin vidas)--> FINISHED
 *
 *  El nivel de referencia se mide al final de la cuenta regresiva. Asi el
 *  juego funciona aunque la mesa o la mano no esten perfectamente planas.
 *
 *  Todo se calcula con enteros. La inclinacion se mide en mg: con la tarjeta
 *  quieta, un eje horizontal marca 0 mg y al inclinarla marca 1000 x sen(angulo).
 *
 *  El servo hace de velocimetro, por eso la pantalla no muestra la
 *  velocidad. Gira al reves del porcentaje (velocidad 0 -> servo en 100 %)
 *  para que la aguja del montaje suba hacia el lado correcto. El mejor tiempo se guarda en la RAM del
 *  DS1307, que conserva los datos con la pila, junto con la hora y la fecha
 *  en que se logro.
 ******************************************************************************
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "stm32f4xx_hal.h"
#include "game.h"
#include "capture.h"
#include "ds1307.h"
#include "servo.h"
#include "ssd1306.h"

/* ---- Pista ---- */
#define GAME_LANES            4U
#define GAME_LANE_WIDTH       18U
#define GAME_ROAD_LEFT        2U     /* primera columna de la pista */
#define GAME_ROAD_RIGHT       74U    /* GAME_ROAD_LEFT + 4 x 18     */
#define GAME_HUD_X            80U
#define GAME_DASH_PERIOD      8U     /* linea punteada: 4 pixeles si, 4 no */

/* ---- Carro y obstaculos ---- */
#define GAME_CAR_WIDTH        10
#define GAME_CAR_HEIGHT       10
#define GAME_CAR_Y            52
#define GAME_OBSTACLES        3U
#define GAME_OBSTACLE_WIDTH   12
#define GAME_OBSTACLE_HEIGHT  8
#define GAME_OBSTACLE_MARGIN  3      /* (18 - 12) / 2: centra en el carril */
#define GAME_SPAWN_DISTANCE   400    /* distancia entre obstaculos         */
#define GAME_HEART_WIDTH      11U
#define GAME_HEART_ROWS       8U

/* ---- Movimiento ---- */
#define GAME_SPEED_MAX        100
#define GAME_LIVES            3U     /* vidas al empezar                   */
#define GAME_LIVES_MAX        99U    /* tope para que el contador no se desborde */
#define GAME_HEART_CHANCE     12U    /* sale un corazon cada tantos obstaculos, en promedio */
#define GAME_TOTAL_DISTANCE   24000  /* a velocidad maxima son 240 pasos */
#define GAME_PIXELS_DIVIDER   8      /* pixeles por paso = velocidad / 8 */
#define GAME_DEAD_ZONE_MG     80     /* inclinacion que se ignora        */
#define GAME_ACCEL_DIVIDER    25     /* mg de inclinacion por unidad de velocidad */
#define GAME_BRAKE_DIVIDER    15
#define GAME_STEER_DIVIDER    40     /* mg de inclinacion por pixel      */

/* ---- Tiempos ---- */
#define GAME_COUNTDOWN_MS     3000U
#define GAME_LEVEL_SAMPLES    16U    /* muestras para promediar el nivel */

/* ---- Record en la RAM del DS1307 ---- */
#define GAME_RECORD_OFFSET    0U
#define GAME_RECORD_BYTES     9U
#define GAME_RECORD_MAGIC     0x5AU  /* marca que dice "aqui hay un record". Cambia
                                      * con el largo de la pista: asi un record de
                                      * otra distancia no se toma como valido */

typedef enum
{
	GAME_COUNTDOWN,
	GAME_RACING,
	GAME_FINISHED
} game_state_t;

typedef struct
{
	bool    active;
	uint8_t lane;
	int16_t y;      /* fila de arriba. Negativa mientras entra a la pantalla */
	bool    is_life;   /* true: es un corazon que da una vida, no un obstaculo */
} game_obstacle_t;

typedef struct
{
	bool     valid;
	uint32_t time_ms;
	uint8_t  hours;
	uint8_t  minutes;
	uint8_t  day;
	uint8_t  month;
} game_record_t;

static game_state_t    state = GAME_COUNTDOWN;
static uint32_t        state_start_ms = 0U;
static int32_t         level_forward = 0;   /* cuentas crudas con la tarjeta nivelada */
static int32_t         level_side = 0;
static int16_t         car_x = 0;
static int16_t         speed = 0;
static uint8_t         lives = GAME_LIVES;
static int32_t         distance = 0;
static int32_t         last_spawn_distance = 0;
static uint32_t        race_time_ms = 0U;
static bool            new_record = false;
static bool            flash_on = false;    /* pantalla invertida por un choque */
static uint32_t        random_state = 1U;
static game_obstacle_t obstacles[GAME_OBSTACLES];
static game_record_t   record = { false, 0U, 0U, 0U, 0U, 0U };

/* Dibujo del corazon: una fila por elemento. El bit 10 es la columna de la
 * izquierda y el bit 0 la de la derecha
 *
 *      .###...###.
 *      #####.#####
 *      ###########
 *      .#########.
 *      ..#######..
 *      ...#####...
 *      ....###....
 *      .....#.....
 */
static const uint16_t heart_rows[GAME_HEART_ROWS] =
{
	0x38EU, 0x7DFU, 0x7FFU, 0x3FEU, 0x1FCU, 0x0F8U, 0x070U, 0x020U
};

static void game_TakeLevel(void);
static void game_StepRace(void);
static void game_Drive(void);
static void game_MoveObstacles(int16_t pixels);
static void game_SpawnObstacle(void);
static void game_Finish(void);
static void game_ShowSpeed(void);
static void game_SetFlash(bool on);
static void game_LoadRecord(void);
static void game_SaveRecord(void);
static void game_DrawCountdown(void);
static void game_DrawRace(void);
static void game_DrawFinish(void);
static void game_DrawHeart(uint8_t x, uint8_t y);
static int16_t game_Clamp(int32_t value, int16_t min, int16_t max);

void game_Start(void)
{
	uint8_t i;

	for (i = 0U; i < GAME_OBSTACLES; i++)
	{
		obstacles[i].active = false;
	}
	car_x = (int16_t)((GAME_ROAD_LEFT + GAME_ROAD_RIGHT - GAME_CAR_WIDTH) / 2U);
	speed = 0;
	lives = GAME_LIVES;
	distance = 0;
	last_spawn_distance = 0;
	new_record = false;
	random_state = HAL_GetTick() | 1U;   /* semilla distinta en cada carrera */
	game_LoadRecord();
	game_ShowSpeed();
	game_SetFlash(false);

	state = GAME_COUNTDOWN;
	state_start_ms = HAL_GetTick();
}

void game_Step(void)
{
	switch (state)
	{
		case GAME_COUNTDOWN:
			if ((HAL_GetTick() - state_start_ms) >= GAME_COUNTDOWN_MS)
			{
				game_TakeLevel();
				state = GAME_RACING;
				state_start_ms = HAL_GetTick();
			}
			else
			{
				game_DrawCountdown();
			}
			break;
		case GAME_RACING:
			game_StepRace();
			break;
		case GAME_FINISHED:
		default:
			game_DrawFinish();
			break;
	}
}

void game_Stop(void)
{
	servo_SetPercent(SERVO_PERCENT_MAX / 2U);
	game_SetFlash(false);
}

/* Promedia unas muestras con la tarjeta quieta. Ese valor es el "cero" */
static void game_TakeLevel(void)
{
	mpu6050_accel_t accel;
	int32_t sum_forward = 0;
	int32_t sum_side = 0;
	int32_t count = 0;
	uint8_t i;

	for (i = 0U; i < GAME_LEVEL_SAMPLES; i++)
	{
		if (capture_ReadNow(&accel))
		{
			sum_forward += accel.x;
			sum_side += accel.y;
			count++;
		}
		HAL_Delay(2U);   /* el sensor entrega una muestra nueva cada 1 ms */
	}
	if (count > 0)
	{
		level_forward = sum_forward / count;
		level_side = sum_side / count;
	}
}

static void game_StepRace(void)
{
	int16_t pixels;

	game_SetFlash(false);   /* el destello de un choque dura un solo paso */
	game_Drive();

	pixels = (int16_t)(speed / GAME_PIXELS_DIVIDER);
	distance += speed;
	game_MoveObstacles(pixels);
	if ((distance - last_spawn_distance) >= GAME_SPAWN_DISTANCE)
	{
		last_spawn_distance = distance;
		game_SpawnObstacle();
	}

	race_time_ms = HAL_GetTick() - state_start_ms;
	game_ShowSpeed();

	if ((distance >= GAME_TOTAL_DISTANCE) || (lives == 0U))
	{
		game_Finish();
	}
	else
	{
		game_DrawRace();
	}
}

/* Lee la inclinacion y cambia la velocidad y la posicion del carro. Si el
 * sensor no responde, el carro sigue como iba */
static void game_Drive(void)
{
	mpu6050_accel_t accel;
	int32_t forward_mg;
	int32_t side_mg;

	if (!capture_ReadNow(&accel))
	{
		return;
	}
	forward_mg = capture_ToMilliG((int32_t)accel.x - level_forward);
	/* El signo menos deja "inclinar a la derecha" como valor positivo */
	side_mg    = -capture_ToMilliG((int32_t)accel.y - level_side);

	if (forward_mg > GAME_DEAD_ZONE_MG)
	{
		speed = game_Clamp(speed + (forward_mg / GAME_ACCEL_DIVIDER), 0, GAME_SPEED_MAX);
	}
	else if (forward_mg < -GAME_DEAD_ZONE_MG)
	{
		speed = game_Clamp(speed + (forward_mg / GAME_BRAKE_DIVIDER), 0, GAME_SPEED_MAX);
	}
	else
	{
		speed = game_Clamp((int32_t)speed - 1, 0, GAME_SPEED_MAX);   /* friccion */
	}

	if ((side_mg > GAME_DEAD_ZONE_MG) || (side_mg < -GAME_DEAD_ZONE_MG))
	{
		car_x = game_Clamp(car_x + (side_mg / GAME_STEER_DIVIDER), (int16_t)GAME_ROAD_LEFT,
		                   (int16_t)(GAME_ROAD_RIGHT - GAME_CAR_WIDTH));
	}
}

/* Baja los obstaculos y revisa si alguno toca el carro */
static void game_MoveObstacles(int16_t pixels)
{
	int16_t obstacle_x;
	bool overlap_x;
	bool overlap_y;
	uint8_t i;

	for (i = 0U; i < GAME_OBSTACLES; i++)
	{
		if (!obstacles[i].active)
		{
			continue;
		}
		obstacles[i].y = (int16_t)(obstacles[i].y + pixels);
		if (obstacles[i].y >= (int16_t)SSD1306_HEIGHT)
		{
			obstacles[i].active = false;   /* salio por abajo */
			continue;
		}
		obstacle_x = (int16_t)(GAME_ROAD_LEFT + (obstacles[i].lane * GAME_LANE_WIDTH) + GAME_OBSTACLE_MARGIN);

		/* Dos rectangulos se tocan si se cruzan en X y tambien en Y */
		overlap_x = (obstacle_x < (car_x + GAME_CAR_WIDTH)) && (car_x < (obstacle_x + GAME_OBSTACLE_WIDTH));
		overlap_y = ((obstacles[i].y + GAME_OBSTACLE_HEIGHT) > GAME_CAR_Y) &&
		            (obstacles[i].y < (GAME_CAR_Y + GAME_CAR_HEIGHT));
		if (overlap_x && overlap_y)
		{
			obstacles[i].active = false;
			if (obstacles[i].is_life)
			{
				if (lives < GAME_LIVES_MAX)
				{
					lives++;
				}
			}
			else
			{
				speed = 0;
				game_SetFlash(true);
				if (lives > 0U)
				{
					lives--;
				}
			}
		}
	}
}

/* Pone un obstaculo arriba, en un carril al azar. El generador es un
 * congruencial lineal: multiplica, suma y toma dos bits altos (0 a 3) para
 * el carril. Otros ocho bits (0 a 255) deciden si es un corazon: sale cuando
 * su residuo al dividir entre 12 es 0, es decir, cerca de una de cada doce
 * veces */
static void game_SpawnObstacle(void)
{
	uint8_t i;

	random_state = (random_state * 1103515245U) + 12345U;
	for (i = 0U; i < GAME_OBSTACLES; i++)
	{
		if (!obstacles[i].active)
		{
			obstacles[i].active = true;
			obstacles[i].lane = (uint8_t)((random_state >> 16) & 0x03U);
			obstacles[i].is_life = ((((random_state >> 18) & 0xFFU) % GAME_HEART_CHANCE) == 0U);
			obstacles[i].y = -GAME_OBSTACLE_HEIGHT;
			return;
		}
	}
}

static void game_Finish(void)
{
	state = GAME_FINISHED;
	speed = 0;
	game_ShowSpeed();
	/* Solo cuenta para el record una carrera que llego a la meta */
	if ((lives > 0U) && ((!record.valid) || (race_time_ms < record.time_ms)))
	{
		new_record = true;
		game_SaveRecord();
	}
}

/* Record en 9 bytes: marca, tiempo en 4 bytes (el mas significativo primero),
 * hora, minuto, dia y mes */
static void game_LoadRecord(void)
{
	uint8_t raw[GAME_RECORD_BYTES] = {0};

	record.valid = false;
	if (!ds1307_ReadRam(GAME_RECORD_OFFSET, raw, GAME_RECORD_BYTES))
	{
		return;
	}
	if (raw[0] != GAME_RECORD_MAGIC)
	{
		return;
	}
	record.time_ms = ((uint32_t)raw[1] << 24) | ((uint32_t)raw[2] << 16) |
	                 ((uint32_t)raw[3] << 8) | (uint32_t)raw[4];
	record.hours   = raw[5];
	record.minutes = raw[6];
	record.day     = raw[7];
	record.month   = raw[8];
	record.valid   = true;
}

static void game_SaveRecord(void)
{
	uint8_t raw[GAME_RECORD_BYTES];
	ds1307_time_t now = { 0U, 0U, 0U, 1U, 1U, 1U, 0U };

	(void)ds1307_GetTime(&now);   /* si falla, queda la fecha por defecto */
	record.valid   = true;
	record.time_ms = race_time_ms;
	record.hours   = now.hours;
	record.minutes = now.minutes;
	record.day     = now.day;
	record.month   = now.month;

	raw[0] = GAME_RECORD_MAGIC;
	raw[1] = (uint8_t)(record.time_ms >> 24);
	raw[2] = (uint8_t)(record.time_ms >> 16);
	raw[3] = (uint8_t)(record.time_ms >> 8);
	raw[4] = (uint8_t)record.time_ms;
	raw[5] = record.hours;
	raw[6] = record.minutes;
	raw[7] = record.day;
	raw[8] = record.month;
	(void)ds1307_WriteRam(GAME_RECORD_OFFSET, raw, GAME_RECORD_BYTES);
}

/* ============================ Dibujo ====================================== */

static void game_DrawCountdown(void)
{
	char digit[2] = { '3', '\0' };
	char line[32];
	uint32_t elapsed_ms = HAL_GetTick() - state_start_ms;

	/* 0 a 999 ms -> '3', 1000 a 1999 -> '2', 2000 a 2999 -> '1' */
	digit[0] = (char)('3' - (char)(elapsed_ms / 1000U));

	ssd1306_Clear();
	ssd1306_DrawText(4U, 0U, "CARRERA", 2U);
	ssd1306_DrawText(56U, 18U, digit, 3U);
	if (record.valid)
	{
		/* El tiempo que hay que superar */
		(void)snprintf(line, sizeof(line), "RECORD: %lu.%lu S", (unsigned long)(record.time_ms / 1000U),
		               (unsigned long)((record.time_ms % 1000U) / 100U));
		ssd1306_DrawText(22U, 44U, line, 1U);
	}
	ssd1306_DrawText(1U, 55U, "MANTENGA NIVELADA", 1U);
	(void)ssd1306_Update();
}

static void game_DrawRace(void)
{
	char line[16];
	uint8_t lane;
	uint8_t y;
	uint8_t i;
	uint8_t obstacle_x;
	uint8_t dash_offset = (uint8_t)((distance / GAME_PIXELS_DIVIDER) % GAME_DASH_PERIOD);

	ssd1306_Clear();

	/* Bordes de la pista y lineas punteadas, que bajan con la distancia */
	ssd1306_FillRect(GAME_ROAD_LEFT - 2U, 0U, 1U, SSD1306_HEIGHT, true);
	ssd1306_FillRect(GAME_ROAD_RIGHT + 1U, 0U, 1U, SSD1306_HEIGHT, true);
	for (y = 0U; y < SSD1306_HEIGHT; y++)
	{
		if (((y + GAME_DASH_PERIOD - dash_offset) % GAME_DASH_PERIOD) < (GAME_DASH_PERIOD / 2U))
		{
			for (lane = 1U; lane < GAME_LANES; lane++)
			{
				ssd1306_DrawPixel((uint8_t)(GAME_ROAD_LEFT + (lane * GAME_LANE_WIDTH) - 1U), y, true);
			}
		}
	}

	/* Obstaculos. La parte que todavia esta arriba de la pantalla no se dibuja */
	for (i = 0U; i < GAME_OBSTACLES; i++)
	{
		if (obstacles[i].active && (obstacles[i].y >= 0))
		{
			obstacle_x = (uint8_t)(GAME_ROAD_LEFT + (obstacles[i].lane * GAME_LANE_WIDTH) + GAME_OBSTACLE_MARGIN);
			if (obstacles[i].is_life)
			{
				game_DrawHeart(obstacle_x, (uint8_t)obstacles[i].y);
			}
			else
			{
				ssd1306_FillRect(obstacle_x, (uint8_t)obstacles[i].y, GAME_OBSTACLE_WIDTH, GAME_OBSTACLE_HEIGHT, true);
			}
		}
	}

	/* Carro: un rectangulo con el parabrisas apagado */
	ssd1306_FillRect((uint8_t)car_x, GAME_CAR_Y, GAME_CAR_WIDTH, GAME_CAR_HEIGHT, true);
	ssd1306_FillRect((uint8_t)(car_x + 2), GAME_CAR_Y + 2U, GAME_CAR_WIDTH - 4U, 2U, false);

	/* Datos a la derecha */
	ssd1306_DrawText(GAME_HUD_X, 0U, "TIEMPO", 1U);
	(void)snprintf(line, sizeof(line), "%lu.%lu S", (unsigned long)(race_time_ms / 1000U),
	               (unsigned long)((race_time_ms % 1000U) / 100U));
	ssd1306_DrawText(GAME_HUD_X, 9U, line, 1U);
	ssd1306_DrawText(GAME_HUD_X, 22U, "META", 1U);
	(void)snprintf(line, sizeof(line), "%ld %%", (long)((distance * 100) / GAME_TOTAL_DISTANCE));
	ssd1306_DrawText(GAME_HUD_X, 31U, line, 1U);
	ssd1306_DrawText(GAME_HUD_X, 44U, "VIDAS", 1U);
	(void)snprintf(line, sizeof(line), "%u", (unsigned)lives);
	ssd1306_DrawText(GAME_HUD_X, 53U, line, 1U);

	(void)ssd1306_Update();
}

static void game_DrawFinish(void)
{
	char line[32];

	game_SetFlash(false);   /* apaga el destello del ultimo choque */
	ssd1306_Clear();
	if (lives > 0U)
	{
		ssd1306_DrawText(34U, 0U, "META!", 2U);
	}
	else
	{
		ssd1306_DrawText(4U, 0U, "SIN VIDAS", 2U);
	}
	(void)snprintf(line, sizeof(line), "TIEMPO: %lu.%lu S", (unsigned long)(race_time_ms / 1000U),
	               (unsigned long)((race_time_ms % 1000U) / 100U));
	ssd1306_DrawText(0U, 20U, line, 1U);
	if (record.valid)
	{
		(void)snprintf(line, sizeof(line), "RECORD: %lu.%lu S", (unsigned long)(record.time_ms / 1000U),
		               (unsigned long)((record.time_ms % 1000U) / 100U));
		ssd1306_DrawText(0U, 31U, line, 1U);
		(void)snprintf(line, sizeof(line), "EL %02u/%02u A LAS %02u:%02u", (unsigned)record.day,
		               (unsigned)record.month, (unsigned)record.hours, (unsigned)record.minutes);
		ssd1306_DrawText(0U, 42U, line, 1U);
	}
	if (new_record)
	{
		ssd1306_DrawText(22U, 55U, "NUEVO RECORD!", 1U);
	}
	(void)ssd1306_Update();
}

static int16_t game_Clamp(int32_t value, int16_t min, int16_t max)
{
	if (value < min)
	{
		return min;
	}
	if (value > max)
	{
		return max;
	}
	return (int16_t)value;
}

/* Pone el servo segun la velocidad. El servo esta montado de modo que debe
 * girar en sentido contrario al porcentaje */
static void game_ShowSpeed(void)
{
	servo_SetPercent((uint8_t)(SERVO_PERCENT_MAX - (uint8_t)speed));
}

/* Invierte la pantalla o la deja normal. Solo envia el comando cuando el
 * estado cambia, para no ocupar el bus en cada paso */
static void game_SetFlash(bool on)
{
	if (on != flash_on)
	{
		flash_on = on;
		(void)ssd1306_SetInverted(on);
	}
}

/* Dibuja el corazon con la esquina superior izquierda en (x, y). Recorre la
 * tabla fila por fila y enciende el pixel de cada bit en 1 */
static void game_DrawHeart(uint8_t x, uint8_t y)
{
	uint8_t row;
	uint8_t column;

	for (row = 0U; row < GAME_HEART_ROWS; row++)
	{
		for (column = 0U; column < GAME_HEART_WIDTH; column++)
		{
			if (((heart_rows[row] >> (GAME_HEART_WIDTH - 1U - column)) & 0x01U) != 0U)
			{
				ssd1306_DrawPixel((uint8_t)(x + column), (uint8_t)(y + row), true);
			}
		}
	}
}
