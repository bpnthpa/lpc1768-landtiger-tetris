# Tetris on the NXP LPC1768

Tetris in C for the LandTiger V2 board (NXP LPC1768, Cortex-M3) with its 320×240 LCD.
It runs on the real board and in Keil µVision with the LandTiger emulator.

![Tetris running in Keil with the LandTiger emulator](docs/tetris.gif)


## Controls

| Input               | Action                                                        |
| ------------------- | ------------------------------------------------------------- |
| KEY1                | Start, pause and resume. After game over, reset to a new game |
| KEY2                | Hard drop                                                     |
| Joystick left/right | Move                                                          |
| Joystick up         | Rotate clockwise                                              |
| Joystick down       | Soft drop                                                     |

## Fast drawing

The stock LCD driver sets the cursor for every pixel, which is too slow for a game,
especially in the emulator. This project draws through its own LCD layer in `tetris.c`:

- **Inline bus macros** (`LCD_SEND`, `LCD_DATA`, ...) write the GPIO bus directly,
  without function calls or delays.
- **Hardware address window:** `LCD_WINDOW` sets the controller's window registers
  (0x50 to 0x53) and starts a RAM write (0x22), so pixels stream with no per-pixel addressing.
  `LCD_RECT`, `LCD_CLEAR` and the text drawing use the same method.
- **Only changed blocks are redrawn:** each play-area row is compared with its previous
  state using XOR, and only the blocks that changed are drawn.

## Game design

- **Play area:** 20 rows of 10 blocks, stored as 20 `uint16_t` values. The 10 low bits of
  each value are the blocks of one row.
- **Tetrominoes:** all seven shapes are packed into 32-bit words: each word holds one
  4-bit row of every shape, and four words make a full 4×4 set for each of the four
  rotations. The tetromino ID and angle select the shape with a shift and a mask.
- **Two layers:** a background bitmap holds the fixed blocks, and a foreground bitmap holds
  the falling piece. A move or rotation is valid only if it doesn't overlap the background.
  When the piece can't fall any further, it is merged into the background.
- **Line clears:** a full-row mask finds complete rows, and the rows above shift down.
  Score and line count update after each clear. The high score is kept between games.
- **Scoring:** 10 points per piece, 100 per cleared line, and a 200-point bonus for four
  lines at once.
- **Timing:** one timer interrupt at 20 Hz polls the keys and joystick.
  - Keys register on release, with a simple debounce state machine.
  - Pieces fall once per second, or twice per second with soft drop.
  - Left, right and up act immediately, then repeat every 250 ms after being held for 500 ms.

## Running in the emulator

1. Open `extrapoint1/sample.uvprojx` in Keil µVision.
2. Keep the `SIMULATOR` define in the project settings. It divides the timer counts by
   `SPEEDUP` (40), so interrupts fire often enough for the game to feel real-time in the
   emulator, which runs slower than the real board.
3. Start a debug session with the LandTiger emulator. The default emulator settings work,
   with no timer scaling:

   ![LandTiger emulator settings](docs/emulator-settings.png)

For the real board, remove the `SIMULATOR` define.

## Credits

`GLCD.c`, `AsciiLib`, `HzLib` and the LandTiger emulator come from the course material
at Politecnico di Torino. The game and the fast LCD layer are my own work.