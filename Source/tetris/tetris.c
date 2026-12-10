
/****************************************Copyright (c)**************************************************                         
**--------------File Info-------------------------------------------------------------------------------
** File name:			tetris.c
**
**------------------------------------------------------------------------------------------------------
** Created by:			bpnthpa
** Created date:		2025-12-31
** Version:				  1.0
**
**------------------------------------------------------------------------------------------------------
** Modified by:			
** Modified date:	
** Version:
** Descriptions:		
********************************************************************************************************/

/***************************************************************************************************************************************************************************************************************
Includes
****************************************************************************************************************************************************************************************************************/
#include "tetris.h"

// #include "stdlib.h"
#include <stdio.h>
#include <string.h>

#include "GLCD.h"
// #include "timer.h"
#include "AsciiLib.h"
/***************************************************************************************************************************************************************************************************************
Utils
****************************************************************************************************************************************************************************************************************/

/********************************************************************
Generic
********************************************************************/

#define SWAP(x, y) \
  {                \
    x = x ^ y;     \
    y = x ^ y;     \
    x = x ^ y;     \
  }
#define MIN(x, y) (x <= y ? x : y)
#define MAX(x, y) (x >= y ? x : y)

#define WAIT_DELAY(count) \
  { while (count--); }

#define SET_BIT(val, pos, bit) \
  { val = (bit) ? ((val) | (1 << (pos))) : ((val) & ~(1 << (pos))); }
#define GET_BIT(val, pos) (((val) & (1 << (pos))) ? 1 : 0)
#define POINT(a, s, x, y) ((a[y] & (1 << ((s) - 1 - (x)))) ? 1 : 0)

#define RAND (rand())

#define ATOMIC(func)              \
  {                               \
    NVIC_DisableIRQ(TIMER1_IRQn); \
    func;                         \
    NVIC_EnableIRQ(TIMER1_IRQn);  \
  }


/*******************************************************************************************
Polling
*******************************************************************************************/
#ifdef SIMULATOR
#define SPEEDUP (40)
#else
#define SPEEDUP (1)
#endif
#define CLOCK_FREQUENCY 																	(25000000 / SPEEDUP)
#define CLOCK_FREQUENCY_KHZ 															(CLOCK_FREQUENCY / 1000)
#define POLL_FREQUENCY																		(20)
#define POLL_INTERVAL_MS 																	(1000/POLL_FREQUENCY)  															// 50ms
#define POLL_COUNTER 																			(POLL_INTERVAL_MS * CLOCK_FREQUENCY_KHZ)
#define JOYSTICK_LEFT_RIGHT_UP_REPEAT_FREQUENCY						(4)
#define JOYSTICK_REPEAT_INTERVAL_MS 											(1000/JOYSTICK_LEFT_RIGHT_UP_REPEAT_FREQUENCY)			// 250ms
#define JOYSTICK_REPEAT_COUNTER 													(JOYSTICK_REPEAT_INTERVAL_MS * CLOCK_FREQUENCY_KHZ)
#define JOYSTICK_DOWN_REPEAT_FREQUENCY 										(2)


typedef enum KeyState_s { Released, Pressed, Debounce } KeyState_t;
typedef enum Direction_s { Center, Left, Up, Right, Down } Direction_t;

/********************************************************************
LCD
********************************************************************/

#define BUF_SIZE_ITEM (16)  // LCD Buffer

#define SCALE_X (4)
#define SCALE_Y (4)

#define PX_COLOR (Black)
#define BG_COLOR (White)

#define LCD_SETUP(start_end) \
  {                          \
    LCD_CS(1);               \
    LCD_RS(1);               \
    LCD_RD(1);               \
    LCD_WR(1);               \
    LCD_CS((start_end));     \
  }

#define LCD_OUT(index_data, value) \
  {                                \
    LCD_SEND((value));             \
    /* wait_delay(22); 	*/         \
    LCD_RS((index_data));          \
    LCD_WR(0);                     \
    LCD_WR(1);                     \
  }
#define LCD_INDEX(v) \
  { LCD_OUT(0, (v)); }
#define LCD_DATA(v) \
  { LCD_OUT(1, (v)); }

#define LCD_START() \
  { LCD_SETUP(0); }
#define LCD_INDEX_DATA(i, d) \
  {                          \
    LCD_INDEX((i));          \
    LCD_DATA((d));           \
  }
#define LCD_END() \
  { LCD_SETUP(1); }

#define LCD_SEND(byte)                                   \
  {                                                      \
    LPC_GPIO2->FIODIR |= 0xFF;  /* P2.0...P2.7 Output */ \
    LCD_DIR(1)                  /* Interface A->B */     \
    LCD_EN(0)                   /* Enable 2A->2B */      \
    LPC_GPIO2->FIOPIN = (byte); /* Write D0..D7 */       \
    LCD_LE(1)                                            \
    LCD_LE(0)                        /* latch D0..D7	*/  \
    LPC_GPIO2->FIOPIN = (byte) >> 8; /* Write D8..D15 */ \
  }

#define LCD_DATA_MULTI(c, n)                 \
  {                                          \
    int i;                                   \
    for (i = 0; i < (n); ++i) LCD_DATA((c)); \
  }

#define LCD_SET_CURSOR(x_start, y_start) \
  {                                      \
    LCD_INDEX_DATA(0x20, x_start);       \
    LCD_INDEX_DATA(0x21, y_start);       \
  }

#define LCD_WINDOW(x_start, y_start, x_end, y_end) \
  {                                                \
    LCD_INDEX_DATA(0x50, x_start);                 \
    LCD_INDEX_DATA(0x51, x_end);                   \
    LCD_INDEX_DATA(0x52, y_start);                 \
    LCD_INDEX_DATA(0x53, y_end);                   \
    LCD_SET_CURSOR(x_start, y_start);              \
    LCD_INDEX(0x22);                               \
  }

#define LCD_RESET_WINDOW() LCD_WINDOW(0, 0, MAX_X - 1, MAX_Y - 1)

#define LCD_CLEAR(color)                 \
  {                                      \
    LCD_START();                         \
    LCD_RESET_WINDOW();                  \
    LCD_DATA_MULTI(color, MAX_X* MAX_Y); \
    LCD_END();                           \
  }

#define LCD_RECT(x_start, y_start, x_end, y_end, color)                   \
  {                                                                       \
    LCD_START();                                                          \
    LCD_WINDOW(x_start, y_start, x_end, y_end);                           \
    LCD_DATA_MULTI(color, (x_end - x_start + 1) * (y_end - y_start + 1)); \
    LCD_END();                                                            \
  }

#define PRINTF(...)                            \
  {                                            \
    char s[40];                                \
    sprintf(s, __VA_ARGS__);                   \
    draw_text(0, MAX_Y - 16, s, Black, White); \
  }
#define PRINTF_AT(x, y, ...)              \
  {                                       \
    char s[40];                           \
    sprintf(s, __VA_ARGS__);              \
    draw_text((x), (y), s, Black, White); \
  }
#define PRINTF_AT_WITH_COLORS(x, y, c, bg, ...) \
  {                                             \
    char s[40];                                 \
    sprintf(s, __VA_ARGS__);                    \
    draw_text((x), (y), s, c, bg);              \
  }

#define CLEARF_AT(x, y, ...) 		PRINTF_AT_WITH_COLORS(x, y, Black, White, __VA_ARGS__)
#define WARNF_AT(x, y, ...) 		PRINTF_AT_WITH_COLORS(x, y, Black, Yellow, __VA_ARGS__)
#define DANGERF_AT(x, y, ...) 	PRINTF_AT_WITH_COLORS(x, y, White, Red, __VA_ARGS__)
#define SUCCESSF_AT(x, y, ...) 	PRINTF_AT_WITH_COLORS(x, y, White, Green, __VA_ARGS__)

#define STAT_OFFSET_X 					(PLAY_AREA_START_X + 1 + 10 * BLOCK_SCALE + 1 + 2)
#define STAT_OFFSET_Y 					(40)
#define PRINT_HIGHSCORE() 			PRINTF_AT(STAT_OFFSET_X, STAT_OFFSET_Y + 50 * 0 + 15, "%08d", highscore)
#define PRINT_SCORE() 					PRINTF_AT_WITH_COLORS(STAT_OFFSET_X, STAT_OFFSET_Y + 50 * 1 + 15, score > highscore ? White : Black, score > highscore ? Green : White, "%08d", score)
#define PRINT_LINES_CLEARED() 	PRINTF_AT_WITH_COLORS(STAT_OFFSET_X, STAT_OFFSET_Y + 50 * 2 + 15, Black, White, "%08d", lines_cleared)

#define MESSAGE_OFFSET_X							(MAX_X-1-1-10*8-2)
#define MESSAGE_OFFSET_Y							(MAX_Y-1-16)
#define PRINT_PAUSED_MESSAGE() 				WARNF_AT(MESSAGE_OFFSET_X, MESSAGE_OFFSET_Y, "  PAUSED  ")
#define PRINT_GAMEOVER_MESSAGE() 			DANGERF_AT(MESSAGE_OFFSET_X, MESSAGE_OFFSET_Y, " GAMEOVER ")
#define CLEAR_MESSAGE() 							CLEARF_AT(MESSAGE_OFFSET_X, MESSAGE_OFFSET_Y, "          ")



void draw_rect_filled(uint16_t x_start, uint16_t y_start, uint16_t x_end, uint16_t y_end, color) {
	if (x_start > x_end) SWAP(x_start, x_end);
	if (y_start > y_end) SWAP(y_start, y_end);

	LCD_RECT(x_start, y_start, x_end, y_end, color);
	return;
}

void draw_rect_border(uint16_t x_start, uint16_t y_start, uint16_t x_end, uint16_t y_end, color) {
	if (x_start > x_end) SWAP(x_start, x_end);
	if (y_start > y_end) SWAP(y_start, y_end);

	LCD_RECT(x_start, y_start, x_end, y_start, color);
	LCD_RECT(x_start, y_start, x_start, y_end, color);
	LCD_RECT(x_end, y_start, x_end, y_end, color);
	LCD_RECT(x_start, y_end, x_end, y_end, color);
	return;
}

void draw_rect_border_filled(uint16_t x_start, uint16_t y_start, uint16_t x_end, uint16_t y_end, uint16_t border_color, uint16_t fill_color) {
	if (x_start > x_end) SWAP(x_start, x_end);
	if (y_start > y_end) SWAP(y_start, y_end);

	draw_rect_filled(x_start + 1, y_start + 1, x_end - 1, y_end - 1, fill_color);
	draw_rect_border(x_start, y_start, x_end, y_end, border_color);
	return;
}

void __attribute__((always_inline)) draw_char(uint16_t x_start, uint16_t y_start, char c, uint16_t text_color, uint16_t bg_color) {
	uint8_t ascii_layout[16] = {};
	GetASCIICode(ascii_layout, c);
	int x, y;
	LCD_START();
	LCD_WINDOW(x_start, y_start, x_start + 8 - 1, y_start + 16 - 1);
	for (y = 1; y < 15; ++y)  // Trim upper and lower
		for (x = 0; x < 8; ++x) {
			LCD_DATA(POINT(ascii_layout, 8, x, y) ? text_color : bg_color);
		}
	LCD_RESET_WINDOW();
	LCD_END();
	return;
}
void draw_text(uint16_t x_start, uint16_t y_start, char* str, uint16_t text_color, uint16_t bg_color) {
	uint8_t ascii_layout[16] = {};
	int pos, i, j;
	char c;
	pos = i = j = 0;
	while ((c = str[pos]) != '\0') {
		draw_char(x_start + pos * 8, y_start, c, text_color, bg_color);
		pos++;
	}
}



/*******************************************************************************************
Playarea
*******************************************************************************************/

#define TETRO_SIZE 	(4)
#define TETRO_MASK 	(0b1111)
#define BLOCK_SCALE (15)

#define TETRO_O 1
#define TETRO_J 2
#define TETRO_L 3
#define TETRO_Z 4
#define TETRO_S 5
#define TETRO_T 6
#define TETRO_I 7

#define PLAY_AREA_START_X	(2)
#define PLAY_AREA_START_Y	(17)
#define NBLOCKS_X 				(10)
#define NBLOCKS_Y 				(20)
#define PLAY_AREA_END_X 	(PLAY_AREA_START_X + NBLOCKS_X * BLOCK_SCALE - 1)
#define PLAY_AREA_END_Y 	(PLAY_AREA_START_Y + NBLOCKS_Y * BLOCK_SCALE - 1)

#define RANDOM_TETRO_ID 		((RAND % 7) + 1)
#define RANDOM_TETRO_ANGLE 	((RAND) % 4)

#define PLAY_AREA_MASK 			(0b1111111111)

typedef uint16_t play_area_t;

uint8_t current_tetro_id, current_tetro_angle, current_tetro_x, current_tetro_y;
uint16_t highscore, score, lines_cleared;

uint8_t characters[11][5] = {
	{
		0b11100100,  // 0,1
		0b10101100,
		0b10100100,
		0b10100100,
		0b11101110,
	},
	{
		0b11101110,  // 2,3
		0b00100010,
		0b11101110,
		0b10000010,
		0b11101110,
	},
	{
		0b10101110,  // 4,5
		0b10101000,
		0b11101110,
		0b00100010,
		0b00101110,
	},
	{
		0b11101110,  // 6,7
		0b10000010,
		0b11100010,
		0b10100010,
		0b11100010,
	},
	{
		0b11101110,  // 8,9
		0b10101010,
		0b11101110,
		0b10100010,
		0b10101110,
	},
	{
		0b10101110,  // H I
		0b10100100,
		0b11100100,
		0b10100100,
		0b10101110,
	},
	{
		0b11101110,  // G S
		0b10001000,
		0b10101110,
		0b10100010,
		0b11101110,
	},
	{
		0b11101110,  // C O
		0b10001010,
		0b10001010,
		0b10001010,
		0b11101110,
	},
	{
		0b11101110,  // R E
		0b10101000,
		0b11001110,
		0b10101000,
		0b10101110,
	},
	{
		0b00000000,  // : ||
		0b01001010,
		0b00001010,
		0b01001010,
		0b00000000,
	},
	{
		0b11100000,  // T
		0b01000000,
		0b01000000,
		0b01000000,
		0b01000000,
	},

};

uint32_t tetrominos[4][TETRO_SIZE] = {
	{
		(0b1100 << (TETRO_SIZE * (7 - TETRO_O))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_J))) | (0b0010 << (TETRO_SIZE * (7 - TETRO_L))) | (0b1100 << (TETRO_SIZE * (7 - TETRO_Z))) | (0b0110 << (TETRO_SIZE * (7 - TETRO_S))) | (0b0100 << (TETRO_SIZE * (7 - TETRO_T))) | (0b1111 << (TETRO_SIZE * (7 - TETRO_I))),
		(0b1100 << (TETRO_SIZE * (7 - TETRO_O))) | (0b1110 << (TETRO_SIZE * (7 - TETRO_J))) | (0b1110 << (TETRO_SIZE * (7 - TETRO_L))) | (0b0110 << (TETRO_SIZE * (7 - TETRO_Z))) | (0b1100 << (TETRO_SIZE * (7 - TETRO_S))) | (0b1110 << (TETRO_SIZE * (7 - TETRO_T))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_I))),
		(0b0000 << (TETRO_SIZE * (7 - TETRO_O))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_J))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_L))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_Z))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_S))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_T))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_I))),
		(0b0000 << (TETRO_SIZE * (7 - TETRO_O))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_J))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_L))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_Z))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_S))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_T))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_I))),
	},
	{
		(0b1100 << (TETRO_SIZE * (7 - TETRO_O))) | (0b1100 << (TETRO_SIZE * (7 - TETRO_J))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_L))) | (0b0100 << (TETRO_SIZE * (7 - TETRO_Z))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_S))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_T))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_I))),
		(0b1100 << (TETRO_SIZE * (7 - TETRO_O))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_J))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_L))) | (0b1100 << (TETRO_SIZE * (7 - TETRO_Z))) | (0b1100 << (TETRO_SIZE * (7 - TETRO_S))) | (0b1100 << (TETRO_SIZE * (7 - TETRO_T))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_I))),
		(0b0000 << (TETRO_SIZE * (7 - TETRO_O))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_J))) | (0b1100 << (TETRO_SIZE * (7 - TETRO_L))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_Z))) | (0b0100 << (TETRO_SIZE * (7 - TETRO_S))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_T))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_I))),
		(0b0000 << (TETRO_SIZE * (7 - TETRO_O))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_J))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_L))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_Z))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_S))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_T))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_I))),
	},
	{
		(0b1100 << (TETRO_SIZE * (7 - TETRO_O))) | (0b1110 << (TETRO_SIZE * (7 - TETRO_J))) | (0b1110 << (TETRO_SIZE * (7 - TETRO_L))) | (0b1100 << (TETRO_SIZE * (7 - TETRO_Z))) | (0b0110 << (TETRO_SIZE * (7 - TETRO_S))) | (0b1110 << (TETRO_SIZE * (7 - TETRO_T))) | (0b1111 << (TETRO_SIZE * (7 - TETRO_I))),
		(0b1100 << (TETRO_SIZE * (7 - TETRO_O))) | (0b0010 << (TETRO_SIZE * (7 - TETRO_J))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_L))) | (0b0110 << (TETRO_SIZE * (7 - TETRO_Z))) | (0b1100 << (TETRO_SIZE * (7 - TETRO_S))) | (0b0100 << (TETRO_SIZE * (7 - TETRO_T))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_I))),
		(0b0000 << (TETRO_SIZE * (7 - TETRO_O))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_J))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_L))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_Z))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_S))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_T))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_I))),
		(0b0000 << (TETRO_SIZE * (7 - TETRO_O))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_J))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_L))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_Z))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_S))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_T))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_I))),
	},
	{
		(0b1100 << (TETRO_SIZE * (7 - TETRO_O))) | (0b0100 << (TETRO_SIZE * (7 - TETRO_J))) | (0b1100 << (TETRO_SIZE * (7 - TETRO_L))) | (0b0100 << (TETRO_SIZE * (7 - TETRO_Z))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_S))) | (0b0100 << (TETRO_SIZE * (7 - TETRO_T))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_I))),
		(0b1100 << (TETRO_SIZE * (7 - TETRO_O))) | (0b0100 << (TETRO_SIZE * (7 - TETRO_J))) | (0b0100 << (TETRO_SIZE * (7 - TETRO_L))) | (0b1100 << (TETRO_SIZE * (7 - TETRO_Z))) | (0b1100 << (TETRO_SIZE * (7 - TETRO_S))) | (0b1100 << (TETRO_SIZE * (7 - TETRO_T))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_I))),
		(0b0000 << (TETRO_SIZE * (7 - TETRO_O))) | (0b1100 << (TETRO_SIZE * (7 - TETRO_J))) | (0b0100 << (TETRO_SIZE * (7 - TETRO_L))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_Z))) | (0b0100 << (TETRO_SIZE * (7 - TETRO_S))) | (0b0100 << (TETRO_SIZE * (7 - TETRO_T))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_I))),
		(0b0000 << (TETRO_SIZE * (7 - TETRO_O))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_J))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_L))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_Z))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_S))) | (0b0000 << (TETRO_SIZE * (7 - TETRO_T))) | (0b1000 << (TETRO_SIZE * (7 - TETRO_I))),
	}
};

play_area_t play_area_bg[20] = {
	0b0000000000,  // 0
	0b0000000000,  // 1
	0b0000000000,  // 2
	0b0000000000,  // 3
	0b0000000000,  // 4
	0b0000000000,  // 5
	0b0000000000,  // 6
	0b0000000000,  // 7
	0b0000000000,  // 8
	0b0000000000,  // 9
	0b0000000000,  // 10
	0b0000000000,  // 11
	0b0000000000,  // 12
	0b0000000000,  // 13
	0b0000000000,  // 14
	0b0000000000,  // 15
	0b0000000000,  // 16
	0b0000000000,  // 17
	0b0000000000,  // 18
	0b0000000000,  // 19
};

play_area_t play_area_tetro[20] = {
	/* */
	0b0000000000,  // 0
	0b0000000000,  // 1
	0b0000000000,  // 2
	0b0000000000,  // 3
	0b0000000000,  // 4
	0b0000000000,  // 5
	0b0000000000,  // 6
	0b0000000000,  // 7
	0b0000000000,  // 8
	0b0000000000,  // 9
	0b0000000000,  // 10
	0b0000000000,  // 11
	0b0000000000,  // 12
	0b0000000000,  // 13
	0b0000000000,  // 14
	0b0000000000,  // 15
	0b0000000000,  // 16
	0b0000000000,  // 17
	0b0000000000,  // 18
	0b0000000000,  // 19
	/* */

};

void draw_bg() {
	draw_text(MAX_X / 2 - 6 * 8 / 2, 1, "TETRIS", White, Black);
	draw_rect_border_filled(PLAY_AREA_START_X - 1, PLAY_AREA_START_Y - 1, PLAY_AREA_END_X + 1, PLAY_AREA_END_Y + 1, Black, White);
	draw_text(STAT_OFFSET_X, STAT_OFFSET_Y + 50 * 0, "HIGHSCORE", Black, White);
	//PRINT_HIGHSCORE();
	draw_text(STAT_OFFSET_X, STAT_OFFSET_Y + 50 * 1, "SCORE", Black, White);
	//PRINT_SCORE();
	draw_text(STAT_OFFSET_X, STAT_OFFSET_Y + 50 * 2, "LINES", Black, White);
	//PRINT_LINES_CLEARED();
	return;
}

void refresh_play_area() {
	int x, y, pos, set_unset;
	static play_area_t last_play_area[NBLOCKS_Y];

	for (y = 0; y < NBLOCKS_Y; ++y) {
		play_area_t diff = last_play_area[y] ^ (play_area_bg[y] | play_area_tetro[y]);
		if (diff) {
			for (x = 0; x < NBLOCKS_X; ++x) {
				if (diff & (1 << (NBLOCKS_X - 1 - x))) {
					set_unset = ((play_area_bg[y] | play_area_tetro[y]) & (1 << (NBLOCKS_X - 1 - x))) ? 1 : 0;
					LCD_START();
					LCD_WINDOW(PLAY_AREA_START_X + (x)*BLOCK_SCALE, PLAY_AREA_START_Y + (y)*BLOCK_SCALE, PLAY_AREA_START_X + (x + 1) * BLOCK_SCALE - 1, PLAY_AREA_START_Y + (y + 1) * BLOCK_SCALE - 1);
					int i, j;
					for (j = 0; j < BLOCK_SCALE; ++j) {
						for (i = 0; i < BLOCK_SCALE; ++i) {
							// PRINTF("y:%d, yy:%d, x:%d", y,y/BLOCK_SCALE,x);
							LCD_DATA((set_unset && i != 0 && j != 0) ? Black : White);
						}
					}
					LCD_RESET_WINDOW();
					LCD_END();
				}
			}
			last_play_area[y] = (play_area_bg[y] | play_area_tetro[y]);
		}
	}
	return;
}

void refresh_score_area() {
	int x, y, pos, set_unset, i, j;

	int digit = 0;
	int scale = 2;
	int s = score;
	int place = 10000000;
	int area_start_x = PLAY_AREA_END_X + 2;
	int area_start_y = 100;
	int bg = score > highscore ? Green : White;
	int c = score > highscore ? White : Black;
	int row;
	pos = 0;
	for (pos = 7; pos >= 0; --pos) {
		digit = s % 10;
		for (y = 0; y < 5; ++y) {
			row = characters[digit / 2][y] >> (4 - 4 * (digit % 2));
			for (x = 0; x < 4; ++x) {
				set_unset = row & (1 << (4 - 1 - x)) ? 1 : 0;
				LCD_START();
				LCD_WINDOW(area_start_x + (x + pos * 4) * scale, area_start_y + y * scale, area_start_x + (x + pos * 4 + 1) * scale - 1, area_start_y + (y + 1) * scale - 1);
				for (j = 0; j < scale; ++j) {
					for (i = 0; i < scale; ++i) {
						LCD_DATA(((set_unset) ? c : bg));
					}
				}
				LCD_RESET_WINDOW();
				LCD_END();
			}
		}
		s = s / 10;
	}

	return;
}

void get_tetromino_from_id_and_angle(uint8_t id, uint8_t angle, uint8_t* tetromino) {
	//	   O   J   L   Z   S   T   I
	//	0b1100010001001100011011100000,
	//	0b1100010001000110110001001111,
	//	0b0000110001100000000000000000,
	//	0b0000000000000000000000000000,
	tetromino[0] = (tetrominos[angle][0] >> ((7 - id) * TETRO_SIZE)) & TETRO_MASK;
	tetromino[1] = (tetrominos[angle][1] >> ((7 - id) * TETRO_SIZE)) & TETRO_MASK;
	tetromino[2] = (tetrominos[angle][2] >> ((7 - id) * TETRO_SIZE)) & TETRO_MASK;
	tetromino[3] = (tetrominos[angle][3] >> ((7 - id) * TETRO_SIZE)) & TETRO_MASK;

	return;
}

void place_tetromino_at(uint8_t* tetromino, uint16_t bx, uint16_t by) {
	int x, y;
	play_area_t t;
	for (y = 0; y < TETRO_SIZE; ++y) {
		play_area_tetro[by+y] &= ~((( 0b1111 ) << (NBLOCKS_X-1-(TETRO_SIZE-1)) ) >> bx);
		play_area_tetro[by+y] |= (( (play_area_t)tetromino[y] ) << (NBLOCKS_X-1-(TETRO_SIZE-1)) ) >> bx;
	}
}


void __attribute__((always_inline)) place_tetromino_with_id_angle_at(uint8_t id, uint8_t angle, uint16_t x, uint16_t y) {
	uint8_t tetromino[4] = {};
	get_tetromino_from_id_and_angle(id, angle, tetromino);
	place_tetromino_at(tetromino, x, y);
}

int tetromino_collides_at(uint8_t* tetro, int bx, int by) {
	if (bx < 0 || by < 0 || bx >= NBLOCKS_X || by >= NBLOCKS_Y) return 1; // outside boundary
	int x, y;
	for (y = 0; y < TETRO_SIZE; ++y) {
		play_area_t t = (play_area_t) tetro[y];
		if(t && (by + y >= NBLOCKS_Y)) return 1; // bottom boundary cross

		t = ((t << TETRO_SIZE) << ((NBLOCKS_X-1-(TETRO_SIZE-1)) )) >> bx;

		if (t & 0b1111 ) return 1;  // right boundary cross

		t = t >> TETRO_SIZE;
		if( t & play_area_bg[by+y])	 return 1; // overlap
	}

	return 0;
}

int __attribute__((always_inline)) new_tetro() {
	//(play_area_tetro, 0, sizeof(play_area_t)*NBLOCKS_Y);
	current_tetro_id = RANDOM_TETRO_ID;
	current_tetro_angle = RANDOM_TETRO_ANGLE;
	current_tetro_x = NBLOCKS_X / 2 - TETRO_SIZE / 2 + 1;
	current_tetro_y = 0;

	uint8_t tetromino[TETRO_SIZE] = {};
	get_tetromino_from_id_and_angle(current_tetro_id, current_tetro_angle, tetromino);
	place_tetromino_at(tetromino, current_tetro_x, current_tetro_y);  // print anyway
	if (tetromino_collides_at(tetromino, current_tetro_x, current_tetro_y)) return 1;
	return 0;
}

int rotate_tetro() {
	int x, y;
	uint8_t tetromino[TETRO_SIZE] = {};
	get_tetromino_from_id_and_angle(current_tetro_id, (current_tetro_angle + 1) % 4, tetromino);
	if (tetromino_collides_at(tetromino, current_tetro_x, current_tetro_y)) return 1;
	current_tetro_angle = (current_tetro_angle + 1) % 4;
	place_tetromino_at(tetromino, current_tetro_x, current_tetro_y);
	return 0;
}

int move_tetro(Direction_t direction) {
	int x, y;

	switch (direction) {
	case Left:
		if (current_tetro_x == 0) return 1;  // boundary
		for (y = current_tetro_y; y < MIN(NBLOCKS_Y, current_tetro_y + TETRO_SIZE); ++y) {
			if ((play_area_tetro[y] << 1) & play_area_bg[y]) return 1;  // collision
		}
		for (y = current_tetro_y; y < MIN(NBLOCKS_Y, current_tetro_y + TETRO_SIZE); ++y) {
			play_area_tetro[y] <<= 1;  // shift left
		}
		current_tetro_x--;
		break;
	case Right:
		for (y = current_tetro_y; y < MIN(NBLOCKS_Y, current_tetro_y + TETRO_SIZE); ++y) {
			if (((play_area_tetro[y] >> 1) << 1) != play_area_tetro[y]) return 1;  // boundary
			if ((play_area_tetro[y] >> 1) & play_area_bg[y]) return 1;             // collision
		}
		for (y = current_tetro_y; y < MIN(NBLOCKS_Y, current_tetro_y + TETRO_SIZE); ++y) {
			play_area_tetro[y] >>= 1;  // shift right
		}
		current_tetro_x++;
		break;
	case Down:
		if (play_area_tetro[NBLOCKS_Y - 1]) return 1;  // boundary
		for (y = MIN(NBLOCKS_Y, current_tetro_y + TETRO_SIZE) - 1; y >= current_tetro_y; --y) {
			if ((play_area_tetro[y]) & play_area_bg[y + 1]) return 1;  // collision
		}
		for (y = MIN(NBLOCKS_Y, current_tetro_y + TETRO_SIZE) - 1; y >= current_tetro_y; --y) {
			play_area_tetro[y + 1] = play_area_tetro[y];  // shift down
		}
		play_area_tetro[current_tetro_y++] = 0;
		break;
	default:
		break;
	}

	return 0;
}

void __attribute__((always_inline)) commit_tetro() {
	int y, j;
	int cancel_count, gained_score;

	// move to bg
	for (y = 0; y < NBLOCKS_Y; ++y) {
		play_area_bg[y] |= play_area_tetro[y];
		play_area_tetro[y] = 0;
	}
	// check cancellables, check tetris, update scores
	cancel_count = 0;
	for (y = 0; y < NBLOCKS_Y; ++y) {
		if (play_area_bg[y] && (play_area_bg[y] & PLAY_AREA_MASK) == PLAY_AREA_MASK) {
			for (j = y; j > 0 && play_area_bg[j]; --j) {
				play_area_bg[j] = play_area_bg[j - 1];
			}
			play_area_bg[j] = 0;
			cancel_count++;
		}
	}

	gained_score = 10 + 100 * cancel_count + ((cancel_count == 4) ? 200 : 0);
	score += gained_score;
	lines_cleared += cancel_count;
	PRINT_SCORE();
	PRINTF_AT(MAX_X-2-6*8, STAT_OFFSET_Y+50*1+15*2, "(+%3d)",gained_score);
	PRINT_LINES_CLEARED();
	PRINTF_AT_WITH_COLORS(MAX_X-2-4*8, STAT_OFFSET_Y+50*2+15*2, cancel_count==4? White: Black, cancel_count==4? Green: White, "(+%1d)",cancel_count);
}

/***********************************************************************
Game utils
***********************************************************************/

/******************
Init
******************/
__attribute__((always_inline)) void init_game_handler() {
	// Key1 play/pause
	LPC_PINCON->PINSEL4 &= ~(0b11 << (11 * 2));  // GPIO mode
	LPC_GPIO2->FIODIR &= ~(0b1 << 11);           // Input

	// Key2 harddrop
	LPC_PINCON->PINSEL4 &= ~(0b11 << (12 * 2));  // GPIO mode
	LPC_GPIO2->FIODIR &= ~(0b1 << 12);           // Input

	// Joystick
	LPC_PINCON->PINSEL3 &= ~(0b11 << 20);  // GPIO Pin 26 Down
	LPC_PINCON->PINSEL3 &= ~(0b11 << 22);  // GPIO Pin 27 Left
	LPC_PINCON->PINSEL3 &= ~(0b11 << 24);  // GPIO Pin 28 Right
	LPC_PINCON->PINSEL3 &= ~(0b11 << 26);  // GPIO Pin 29 Up
	LPC_GPIO1->FIODIR &= ~(0b1 << 26);     // Input
	LPC_GPIO1->FIODIR &= ~(0b1 << 27);     // Input
	LPC_GPIO1->FIODIR &= ~(0b1 << 28);     // Input
	LPC_GPIO1->FIODIR &= ~(0b1 << 29);     // Input

	init_timer(1, POLL_COUNTER);  // 50ms, 20Hz
	enable_timer(1);
}


/******************
Reset
******************/

void reset_game() {
	//draw_bg();
	int y;
	for (y = 0; y < NBLOCKS_Y; ++y) {
		play_area_bg[y] = play_area_tetro[y] = 0;
	}
	score = 0;
	lines_cleared = 0;
	//refresh_play_area();
	PRINT_SCORE();
	PRINTF_AT(MAX_X-2-6*8, STAT_OFFSET_Y+50*1+15*2, "(+%3d)",0);
	PRINT_HIGHSCORE();
	PRINT_LINES_CLEARED();
	PRINTF_AT_WITH_COLORS(MAX_X-2-4*8, STAT_OFFSET_Y+50*2+15*2, Black, White, "(+%1d)",0);
	new_tetro();
	refresh_play_area();
}


/******************
Game Handler
******************/
__attribute__((always_inline)) void game_handler() {
	static uint32_t count = 0;
	static int key1, is_game_paused = 1, is_game_over, key2, fall;

	static KeyState_t key1_state = Released, key2_state = Released;
	static int repeat_count = 0;

	static Direction_t joystick_state, joystick;

	key1 = key2 = 0;    // default
	joystick = Center;  // default

	count = count + 1;

	switch (key1_state) {
	case Released: 															// 1  or 1011
		if (!(LPC_GPIO2->FIOPIN & (1 << 11))) { 	// 0
			key1_state = Pressed;
		}
		break;
	case Pressed: 															// 10
		if ((LPC_GPIO2->FIOPIN & (1 << 11))) {	  // 1
			key1_state = Debounce;
		}
		break;
	case Debounce:															// 101
		if ((LPC_GPIO2->FIOPIN & (1 << 11))) {		// 1
			key1_state = Released;
			key1 = 1;
		}
		break;
	default:
		break;
	}

	if (key1) {
		if (is_game_over || !is_game_paused) {
			if(is_game_over) {
				is_game_over = 0;
				reset_game();
			}
			is_game_paused = 1;
			PRINT_PAUSED_MESSAGE();
		}
		else {
			CLEAR_MESSAGE();
			is_game_paused = 0;
		}
	}

	if (is_game_over || is_game_paused) {
		count = 0;
		repeat_count = 0;
		key2_state = Released;
		joystick_state = Center;
		return;
	}

	// game not paused

	switch (key2_state) {
	case Released:
		if (!(LPC_GPIO2->FIOPIN & (1 << 12))) {
			key2_state = Pressed;
		}
		break;
	case Pressed:
		if ((LPC_GPIO2->FIOPIN & (1 << 12))) {
			key2_state = Debounce;
		}
		break;
	case Debounce:
		if ((LPC_GPIO2->FIOPIN & (1 << 12))) {
			key2_state = Released;
			key2 = 1;
		}
		break;
	default:
		break;
	}

	switch ((LPC_GPIO1->FIOPIN >> 26) & 0b1111) {
	case (0b1111):
		// Center
		joystick = Center;
		break;
	case (0b1110):
		// Down
		joystick = (count % (POLL_FREQUENCY/JOYSTICK_DOWN_REPEAT_FREQUENCY) == 0) ? Down: Center; // 2Hz soft drop
		break;
	case (0b1101):
		// Left
		joystick = Left;
		break;
	case (0b1011):
		// Right
		joystick = Right;
		break;
	case (0b0111):
		// Up
		joystick = Up;
		break;
	default:
		joystick = Center;
		break;
	}

	if (joystick_state != joystick) {
		joystick_state = joystick;
		repeat_count = 0;
	} else {
		repeat_count++;
	}

	joystick = (repeat_count == 0 || (repeat_count >= (POLL_FREQUENCY/JOYSTICK_LEFT_RIGHT_UP_REPEAT_FREQUENCY)*2 && count%(POLL_FREQUENCY/JOYSTICK_LEFT_RIGHT_UP_REPEAT_FREQUENCY)==0)) ? joystick : Center;

	if (key2) {
		// hard_drop
		while (move_tetro(Down) == 0);
		refresh_play_area();
	}

	if (key2 || (count % (POLL_FREQUENCY) == 0) || joystick == Down) {  //  1Hz fall rate
		// fall | soft-drop
		if (move_tetro(Down) != 0) {
			commit_tetro();
			if (new_tetro()) {
				refresh_play_area();
				PRINT_GAMEOVER_MESSAGE();
				highscore = score > highscore ? score : highscore;
				is_game_over = 1;
				return;
			}
			refresh_play_area();
		}
	} else if (joystick == Up && rotate_tetro() == 0) {
		refresh_play_area();
	} else if (move_tetro(joystick) == 0) {
		refresh_play_area();  // left,right
	}

	return;
}

/***************************************************************************************************************************************************************************************************************
Main
****************************************************************************************************************************************************************************************************************/

void Tetris_begin(void) {
//	LPC_SC->PCONP |= 1 << 16;
//	LPC_RIT->RICTRL = 0b1100;
	draw_bg();
	PRINT_PAUSED_MESSAGE();
	reset_game();
	init_game_handler();

	return;
}
