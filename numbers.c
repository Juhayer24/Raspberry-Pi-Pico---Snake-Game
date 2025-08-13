/**
 * Pico Snake Game 
 * Name: Juhayer Islam
 * Date: April 15, 2025, Tuesday
 * 
 * This program implements a Snake game on the Raspberry Pi Pico that:
 * - Uses keypad for controlling the snake (2:up, 8:down, 4:left, 6:right)
 * - Displays the game on the TFT screen
 * - Tracks and displays score with bargraph LEDs
 * - Allows restarting the game
 * - Plays sound effects on game over
 * 
 * D # 0 *
 * C 9 8 7
 * B 6 5 4
 * A 3 2 1
 */
#include "pico/stdio.h"
#include "pico/stdio/driver.h"
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "class/cdc/cdc_device.h"
#include "hardware/structs/sio.h"
#include "hardware/gpio.h"
#include "hardware/spi.h"
#include "hardware/pwm.h"
#include "pico/binary_info.h"
#include "Adafruit_ST7735.h"
#include "graphics.h"
#include "bootrom_api.h"
#include "tft_stdout.h"
#include <stdio.h>
#include <stdbool.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

// Function prototypes
signed char getkey(void);
signed char mapkey(signed char key_num);
bool check_special_key_combo(void);
void init_game(void);
void draw_game_screen(void);
void update_game_state(void);
void process_input(void);
void spawn_food(void);
void display_score(int score);
void game_over(void);
void init_speaker(void);
void play_tone(uint frequency, uint duration_ms);
void play_game_over_sound(void);

// Define GPIO pins for keypad, bargraph, and speaker
const uint8_t col_pins[4] = {5, 6, 7, 8};     // Columns for keypad (inputs with pull-down)
const uint8_t row_pins[4] = {9, 10, 11, 12};  // Rows for keypad (outputs one at a time)
const uint8_t bargraph_pins[10] = {13, 14, 15, 16, 17, 18, 19, 20, 21, 22}; // Bargraph LEDs
#define SPEAKER_PIN 28  // Define GPIO pin for speaker (physical pin 35 is GPIO 28)

// Keypad mapping
const char keypad_map[16] = {
    'D', '#', '0', '*',
    'C', '9', '8', '7',
    'B', '6', '5', '4',
    'A', '3', '2', '1'
};

// Game constants
#define GRID_WIDTH 21  // Reduced from 20 to fit screen with larger cell size
#define GRID_HEIGHT 28  // Reduced from 20 to fit screen with larger cell size
#define CELL_SIZE 11  // Increased from 7 to make everything bigger
#define MAX_SNAKE_LENGTH 100
#define GAME_SPEED_INITIAL 200  // Initial delay between frames in ms
#define GAME_SPEED_MIN 80       // Minimum delay between frames in ms
#define SPEED_INCREASE_FACTOR 3 // How much to decrease delay per food eaten

// Game variables
typedef enum {
    UP, DOWN, LEFT, RIGHT
} Direction;

typedef struct {
    int x;
    int y;
} Point;

Point snake[MAX_SNAKE_LENGTH];  // Snake body segments
int snake_length;
Direction direction;
Direction next_direction;
Point food;
Point old_food = {-1, -1};      // Track previous food position
Point old_tail = {-1, -1};      // Track previous tail position
int score;
bool game_running;
int game_speed;                 // Delay between frames in ms
bool first_draw = true;         // Flag for first frame drawing

int main(void)
{
    // Initialize components from calculator code
    // Setup stdio - stdio_init_all() directs to USB CDC
    // stdio_set_driver_enabled() sets up the TFT for stdout
    stdio_init_all();
    stdio_set_driver_enabled(&stdio_tft, true);
    
    // Allow the USB to enumerate
    sleep_ms(1000);
    
    // TFT Init
    Adafruit_ST7735_gpio_init();
    Adafruit_ST7735_initBlue();
    Adafruit_ST7735_setRotation(2);
    Adafruit_ST7735_fillScreen(0x0000); // Black background
    graphics_init(240, 320);
    graphics_setTextWrap(true);
    graphics_setTextColor(0xFFFF); // White text
    graphics_setTextSize(2);
    
    // Initialize bargraph LEDs
    for (int i = 0; i < 10; i++) {
        gpio_init(bargraph_pins[i]);
        gpio_set_dir(bargraph_pins[i], GPIO_OUT);
        gpio_put(bargraph_pins[i], 0);
    }
    
    // Initialize keypad GPIOs
    for (int i = 0; i < 4; i++) {
        // Initialize columns (inputs with pull-down)
        gpio_init(col_pins[i]);
        gpio_set_dir(col_pins[i], GPIO_IN);
        gpio_pull_down(col_pins[i]);
        
        // Initialize rows (outputs)
        gpio_init(row_pins[i]);
        gpio_set_dir(row_pins[i], GPIO_OUT);
        gpio_put(row_pins[i], 0); // Default low
    }
    
    // Initialize speaker
    init_speaker();
    
    // Initialize random seed using time
    srand(time_us_32());
    
    // Show black screen with instructions, similar to calculator
    Adafruit_ST7735_fillScreen(0x0000); // Black background
    
    // Display instructions using printf like in the calculator code
    printf("SNAKE GAME\n\n");
    printf("Controls:\n");
    printf("2 = Move Up\n");
    printf("8 = Move Down\n");
    printf("4 = Move Left\n");
    printf("6 = Move Right\n\n");
    printf("A+* = Restart\n");
    printf("*+D = Exit\n\n");
    printf("Press * to start\n");
    
    // Wait for * key to start
    bool start_game = false;
    while (!start_game) {
        signed char key_num = getkey();
        if (key_num != -1) {
            char key_val = mapkey(key_num);
            if (key_val == '*') {
                start_game = true;
            }
            
            // Wait for key release
            while (getkey() != -1) {
                sleep_ms(10);
            }
        }
        
        sleep_ms(10);
    }
    
    // Play startup sound
    play_tone(262, 100); // C4
    play_tone(330, 100); // E4
    play_tone(392, 100); // G4
    play_tone(523, 150); // C5
    
    // Start the game immediately when * is pressed
    init_game();
    
    // Main game loop
    while (1) {
        if (game_running) {
            // Process any pending input
            process_input();
            
            // Update game state
            update_game_state();
            
            // Draw the updated screen
            draw_game_screen();
            
            // Display score on bargraph
            display_score(score);
            
            // Control game speed
            sleep_ms(game_speed);
        } else {
            // If game over, wait for # to restart or just restart automatically
            signed char key_num = getkey();
            if (key_num != -1) {
                char key_val = mapkey(key_num);
                if (key_val == '#') {
                    // Play restart sound
                    play_tone(523, 100); // C5
                    play_tone(659, 100); // E5
                    play_tone(784, 150); // G5
                    
                    init_game();
                }
                
                // Wait for key release
                while (getkey() != -1) {
                    sleep_ms(10);
                }
            }
            
            // Check for special key combinations
            if (check_special_key_combo()) {
                // Check if it's the exit combo (* + D)
                if (gpio_get(col_pins[0]) && gpio_get(col_pins[3])) {
                    reset_usb_boot(0, 0);
                }
                
                // If it's the restart combo (A + *)
                if (gpio_get(row_pins[3]) && gpio_get(col_pins[3])) {
                    // Play restart sound
                    play_tone(523, 100); // C5
                    play_tone(659, 100); // E5
                    play_tone(784, 150); // G5
                    
                    init_game();
                }
                
                // Wait for key release
                while (check_special_key_combo()) {
                    sleep_ms(50);
                }
            }
            
            sleep_ms(10);
        }
    }
    
    return 0;
}

// Initialize the speaker
void init_speaker(void) {
    // Set up the PWM for the speaker
    gpio_set_function(SPEAKER_PIN, GPIO_FUNC_PWM);
    uint slice_num = pwm_gpio_to_slice_num(SPEAKER_PIN);
    uint channel = pwm_gpio_to_channel(SPEAKER_PIN);
    
    // Set PWM frequency (not important for now as we'll reconfigure for each tone)
    pwm_set_wrap(slice_num, 10000);
    pwm_set_chan_level(slice_num, channel, 5000);
    
    // Start with PWM output disabled
    pwm_set_enabled(slice_num, false);
}

// Function to play a tone at a specific frequency for a duration
void play_tone(uint frequency, uint duration_ms) {
    if (frequency == 0) {
        // Silence - just wait for the duration
        sleep_ms(duration_ms);
        return;
    }
    
    // Calculate PWM settings for this frequency
    uint slice_num = pwm_gpio_to_slice_num(SPEAKER_PIN);
    uint channel = pwm_gpio_to_channel(SPEAKER_PIN);
    
    // Ensure we're in a good range for frequency calculation
    uint32_t clock = 125000000;  // 125 MHz system clock
    
    // Calculate appropriate divider for the frequency range
    // For higher frequencies, use a lower divider
    float divider_float = 125.0f;  // Start with a default divider
    
    if (frequency < 500) {
        divider_float = 250.0f;  // Lower frequencies need higher dividers
    } else if (frequency > 2000) {
        divider_float = 50.0f;   // Higher frequencies need lower dividers
    }
    
    // Set the clock divider
    pwm_set_clkdiv(slice_num, divider_float);
    
    // Calculate wrap value based on desired frequency
    uint32_t wrap = (uint32_t)((clock / divider_float) / frequency);
    
    // Ensure wrap value is in a reasonable range
    if (wrap < 10) wrap = 10;
    if (wrap > 65535) wrap = 65535;  // 16-bit limit
    
    pwm_set_wrap(slice_num, wrap);
    
    // Set duty cycle (volume) - this can be adjusted for louder sound
    // Higher duty cycle = louder sound but more distortion
    pwm_set_chan_level(slice_num, channel, wrap * 3 / 4); // 75% duty cycle for louder sound
    
    // Enable PWM output
    pwm_set_enabled(slice_num, true);
    
    // Wait for the specified duration
    sleep_ms(duration_ms);
    
    // Ensure the speaker stops
    pwm_set_enabled(slice_num, false);
    
    // Allow a tiny gap between tones for better distinction
    sleep_ms(5);
}

// Play a "game over" sound effect
void play_game_over_sound(void) {
    // Descending notes for a sad game over effect
    play_tone(880, 150);  // A5
    play_tone(784, 150);  // G5
    play_tone(659, 150);  // E5
    play_tone(587, 150);  // D5
    play_tone(523, 300);  // C5
    
    // Small pause
    sleep_ms(100);
    
    // Final notes
    play_tone(523, 100);  // C5
    play_tone(392, 400);  // G4
}

// Play a sound when food is eaten
void play_food_eaten_sound(void) {
    play_tone(1047, 40);  // C6
    play_tone(1319, 60);  // E6
}

// Initialize a new game
void init_game(void) {
    // Clear screen
    Adafruit_ST7735_fillScreen(0x0000); // Black background
    
    // Draw border
    graphics_drawRect(0, 0, GRID_WIDTH * CELL_SIZE + 2, GRID_HEIGHT * CELL_SIZE + 2, 0xFFFF);
    
    // Initialize snake in the middle of the screen
    snake_length = 3;
    int start_x = GRID_WIDTH / 2;
    int start_y = GRID_HEIGHT / 2;
    
    // Initialize snake positions
    for (int i = 0; i < snake_length; i++) {
        snake[i].x = start_x - i;
        snake[i].y = start_y;
    }
    
    // Set initial direction
    direction = RIGHT;
    next_direction = RIGHT;
    
    // Reset score
    score = 0;
    
    // Spawn initial food
    spawn_food();
    
    // Set game state to running
    game_running = true;
    
    // Set initial game speed
    game_speed = GAME_SPEED_INITIAL;
    
    // Reset tracking variables
    first_draw = true;
    old_tail.x = -1;
    old_tail.y = -1;
    old_food.x = -1;
    old_food.y = -1;
    
    // Display score on bargraph
    display_score(score);
}

// Draw the current game state on the screen
void draw_game_screen(void) {
    // For the first frame, draw everything
    if (first_draw) {
        // Draw all snake segments
        for (int i = 0; i < snake_length; i++) {
            if (i == 0) {
                // Draw head in different color
                Adafruit_ST7735_fillRect(
                    snake[i].x * CELL_SIZE + 1,
                    snake[i].y * CELL_SIZE + 1,
                    CELL_SIZE, CELL_SIZE,
                    0x07E0  // Green
                );
            } else {
                // Draw body
                Adafruit_ST7735_fillRect(
                    snake[i].x * CELL_SIZE + 1,
                    snake[i].y * CELL_SIZE + 1,
                    CELL_SIZE, CELL_SIZE,
                    0x0400  // Dark green
                );
            }
        }
        
        // Draw food
        Adafruit_ST7735_fillRect(
            food.x * CELL_SIZE + 1,
            food.y * CELL_SIZE + 1,
            CELL_SIZE, CELL_SIZE,
            0xF800  // Red
        );
        
        first_draw = false;
        return;
    }
    
    // For subsequent frames, only redraw what changed
    
    // Clear previous snake tail position if it exists
    if (old_tail.x >= 0 && old_tail.y >= 0) {
        Adafruit_ST7735_fillRect(
            old_tail.x * CELL_SIZE + 1,
            old_tail.y * CELL_SIZE + 1,
            CELL_SIZE, CELL_SIZE,
            0x0000  // Black (background color)
        );
    }
    
    // Draw new head position
    Adafruit_ST7735_fillRect(
        snake[0].x * CELL_SIZE + 1,
        snake[0].y * CELL_SIZE + 1,
        CELL_SIZE, CELL_SIZE,
        0x07E0  // Green
    );
    
    // Update previous head to body color if snake length > 1
    if (snake_length > 1) {
        Adafruit_ST7735_fillRect(
            snake[1].x * CELL_SIZE + 1,
            snake[1].y * CELL_SIZE + 1,
            CELL_SIZE, CELL_SIZE,
            0x0400  // Dark green
        );
    }
    
    // Only draw food if it's a new position
    if (food.x != old_food.x || food.y != old_food.y) {
        Adafruit_ST7735_fillRect(
            food.x * CELL_SIZE + 1,
            food.y * CELL_SIZE + 1,
            CELL_SIZE, CELL_SIZE,
            0xF800  // Red
        );
        old_food = food;
    }
    
    // Store current tail position for next frame
    if (snake_length > 0) {
        old_tail = snake[snake_length - 1];
    }
}

// Process user input for snake direction
void process_input(void) {
    signed char key_num = getkey();
    if (key_num != -1) {
        char key_val = mapkey(key_num);
        
        // Set direction based on keypad (using numpad layout)
        switch (key_val) {
            case '2':  // Up
                if (direction != DOWN) {
                    next_direction = UP;
                }
                break;
            case '8':  // Down
                if (direction != UP) {
                    next_direction = DOWN;
                }
                break;
            case '4':  // Left
                if (direction != RIGHT) {
                    next_direction = LEFT;
                }
                break;
            case '6':  // Right
                if (direction != LEFT) {
                    next_direction = RIGHT;
                }
                break;
        }
        
        // Wait for key release (optional - remove if you want faster response)
        while (getkey() != -1) {
            sleep_ms(5);
        }
    }
    
    // Check for special key combinations
    if (check_special_key_combo()) {
        // Check if it's the exit combo (* + D)
        if (gpio_get(col_pins[0]) && gpio_get(col_pins[3])) {
            reset_usb_boot(0, 0);
        }
        
        // If it's the restart combo (A + *)
        if (gpio_get(row_pins[3]) && gpio_get(col_pins[3])) {
            init_game();
        }
        
        // Wait for key release
        while (check_special_key_combo()) {
            sleep_ms(50);
        }
    }
}

// Update the game state (move snake, check for collisions, etc.)
void update_game_state(void) {
    // Apply the next direction
    direction = next_direction;
    
    // Store the current head position
    int head_x = snake[0].x;
    int head_y = snake[0].y;
    
    // Calculate new head position based on direction
    switch (direction) {
        case UP:
            head_y--;
            break;
        case DOWN:
            head_y++;
            break;
        case LEFT:
            head_x--;
            break;
        case RIGHT:
            head_x++;
            break;
    }
    
    // Check for collision with walls
    if (head_x < 0 || head_x >= GRID_WIDTH || head_y < 0 || head_y >= GRID_HEIGHT) {
        game_over();
        return;
    }
    
    // Check for collision with self
    for (int i = 0; i < snake_length; i++) {
        if (head_x == snake[i].x && head_y == snake[i].y) {
            game_over();
            return;
        }
    }
    
    // Check if snake eats food
    bool ate_food = (head_x == food.x && head_y == food.y);
    
    // Move snake body (starting from the tail)
    if (!ate_food) {
        // If we didn't eat food, move each segment to the position of the segment in front of it
        for (int i = snake_length - 1; i > 0; i--) {
            snake[i].x = snake[i - 1].x;
            snake[i].y = snake[i - 1].y;
        }
    } else {
        // If we ate food, grow the snake
        if (snake_length < MAX_SNAKE_LENGTH) {
            // Shift all segments one position ahead to make room for the new head
            for (int i = snake_length; i > 0; i--) {
                snake[i].x = snake[i - 1].x;
                snake[i].y = snake[i - 1].y;
            }
            snake_length++;
            
            // Increment score
            score++;
            
            // Play food eaten sound
            play_food_eaten_sound();
            
            // Spawn new food
            spawn_food();
            
            // Speed up the game slightly
            if (game_speed > GAME_SPEED_MIN) {
                game_speed -= SPEED_INCREASE_FACTOR;
                if (game_speed < GAME_SPEED_MIN) {
                    game_speed = GAME_SPEED_MIN;
                }
            }
        }
    }
    
    // Update head position
    snake[0].x = head_x;
    snake[0].y = head_y;
}

// Spawn food at a random empty location
void spawn_food(void) {
    bool valid_position;
    int attempts = 0;
    const int max_attempts = 100;  // Prevent infinite loop
    
    do {
        // Generate random position
        food.x = rand() % GRID_WIDTH;
        food.y = rand() % GRID_HEIGHT;
        
        // Check if position is empty (not occupied by snake)
        valid_position = true;
        for (int i = 0; i < snake_length; i++) {
            if (food.x == snake[i].x && food.y == snake[i].y) {
                valid_position = false;
                break;
            }
        }
        
        attempts++;
    } while (!valid_position && attempts < max_attempts);
    
    // If we couldn't find a valid position after max attempts, just put food anywhere
    if (attempts >= max_attempts) {
        food.x = rand() % GRID_WIDTH;
        food.y = rand() % GRID_HEIGHT;
    }
}

// Display the current score on the bargraph LEDs
void display_score(int score) {
    // Calculate how many LEDs to light based on score
    int num_leds = score;
    if (num_leds > 10) num_leds = 10;
    
    // Update bargraph LEDs
    for (int i = 0; i < 10; i++) {
        gpio_put(bargraph_pins[i], i < num_leds);
    }
}

// Handle game over state
void game_over(void) {
    game_running = false;
    
    // Play game over sound
    play_game_over_sound();
    
    // Show game over screen with simple text
    Adafruit_ST7735_fillScreen(0x0000); // Black background
    
    // Display game over message
    printf("GAME OVER\n\n");
    printf("Score: %d\n\n", score);
    printf("Press # to\n");
    printf("play again\n");
    
    // Flash the bargraph LEDs
    for (int j = 0; j < 5; j++) {
        for (int i = 0; i < 10; i++) {
            gpio_put(bargraph_pins[i], 1);
        }
        sleep_ms(200);
        for (int i = 0; i < 10; i++) {
            gpio_put(bargraph_pins[i], 0);
        }
        sleep_ms(200);
    }
    
    // Set bargraph to show final score
    display_score(score);
}

// Scan the keypad and return the key number (0 to 15), or -1 if no key is pressed
signed char getkey(void) {
    signed char key_pressed = -1;
    
    // Scan rows one by one
    for (int row = 0; row < 4; row++) {
        // Set current row high, others low
        for (int i = 0; i < 4; i++) {
            gpio_put(row_pins[i], i == row);
        }
        
        // Small delay to allow signal to propagate
        sleep_us(10);
        
        // Check each column in the current row
        for (int col = 0; col < 4; col++) {
            if (gpio_get(col_pins[col])) {
                key_pressed = row * 4 + col;
            }
        }
    }
    
    return key_pressed;
}

// Convert key number (0–15) to actual key value
signed char mapkey(signed char key_num) {
    if (key_num >= 0 && key_num < 16) {
        return keypad_map[key_num];
    }
    return -1;  // Invalid key number
}

// Check for special key combinations
bool check_special_key_combo(void) {
    // Check for * and D pressed simultaneously (exit program)
    bool asterisk_pressed = false;
    bool d_key_pressed = false;
    bool a_key_pressed = false;
    
    // Scan each column directly
    for (int row = 0; row < 4; row++) {
        // Set current row high, others low
        for (int i = 0; i < 4; i++) {
            gpio_put(row_pins[i], i == row);
        }
        
        // Small delay
        sleep_us(10);
        
        // Check columns
        if (row == 0 && gpio_get(col_pins[0])) {  // D key is at row 0, col 0
            d_key_pressed = true;
        }
        if (row == 0 && gpio_get(col_pins[3])) {  // * key is at row 0, col 3
            asterisk_pressed = true;
        }
        if (row == 3 && gpio_get(col_pins[0])) {  // A key is at row 3, col 0
            a_key_pressed = true;
        }
    }
    
    // If * and D are pressed simultaneously, this is the exit combo
    if (asterisk_pressed && d_key_pressed) {
        return true;
    }
    
    // If A and * are pressed simultaneously, this is the restart combo
    if (asterisk_pressed && a_key_pressed) {
        return true;
    }
    
    return false;
}