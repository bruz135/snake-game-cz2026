/*
 * Console Snake Game v2.2
 * Name: Bruz___
 *
 * Platform : Windows only
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <conio.h>
#include <windows.h>

/* =====================================================================
 *                            CONSTANTS
 * ===================================================================== */
#define WIDTH        40
#define HEIGHT       20
#define MAX_LEN      (WIDTH * HEIGHT)
#define MAX_SCORES   10
#define NAME_LEN     17

/* Centering offsets — game box is (WIDTH*2+2) wide and (HEIGHT+4) tall */
#define OX           ((120 - (WIDTH * 2 + 2)) / 2)   /* horizontal offset */
#define OY           ((30  - (HEIGHT + 4))    / 2)   /* vertical offset   */

/* Map cell values */
#define EMPTY        0
#define SNAKE_BODY   1
#define RED_APPLE    2
#define GOLD_APPLE   3
#define BOMB         4
#define OBSTACLE     5

/* Directions */
#define RIGHT        0
#define LEFT         1
#define UP           2
#define DOWN         3

/* Game modes */
#define CLASSIC      0
#define INFERNO      1

/* Colors (Windows console) */
#define COL_DEFAULT  7
#define COL_GREEN    10
#define COL_RED      12
#define COL_YELLOW   14
#define COL_MAGENTA  13
#define COL_CYAN     11
#define COL_WHITE    15
#define COL_DARK     8

/* Speed settings */
#define CLASSIC_START_DELAY  180
#define CLASSIC_MIN_DELAY    80
#define INFERNO_START_DELAY  140
#define INFERNO_MIN_DELAY    50

/* Bomb chance (1 in N per frame) */
#define CLASSIC_BOMB_CHANCE  300
#define INFERNO_BOMB_CHANCE  120

/* Golden apple duration in seconds */
#define GOLD_DURATION        5

/* Obstacle spawn interval in seconds (Inferno) */
#define OBSTACLE_INTERVAL    20
#define MAX_BOMBS            5

/* =====================================================================
 *                           STRUCTURES
 * ===================================================================== */
typedef struct {
    char name[NAME_LEN];
    int  score;
} ScoreEntry;

/* =====================================================================
 *                        GLOBAL GAME STATE
 * ===================================================================== */
int map[HEIGHT][WIDTH];

/* Snake */
int body_x[MAX_LEN];
int body_y[MAX_LEN];
int length;
int dir;

/* Food */
int apple_x, apple_y;
int gold_x,  gold_y;
int gold_active;
time_t gold_spawn_time;

/* Bomb */
typedef struct {
    int    x, y;
    int    active;
    time_t spawn_time;
} Bomb;

Bomb   bombs[MAX_BOMBS];
int    bomb_count;

/* Score & state */
int score;
int best_score;
int delay_ms;
int game_over;
int mode;

/* Player */
char player_name[NAME_LEN];

/* Inferno obstacle timer */
time_t last_obstacle_time;

/* Direction deltas */
int dx[4] = {1, -1,  0,  0};
int dy[4] = {0,  0, -1,  1};

/* Previous map state for diff rendering */
int prev_map[HEIGHT][WIDTH];

/* =====================================================================
 *                       CONSOLE UTILITIES
 * ===================================================================== */
void set_color(int color) {
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), color);
}

void gotoxy(int x, int y) {
    COORD pos;
    pos.X = x;
    pos.Y = y;
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), pos);
}

void hide_cursor(void) {
    CONSOLE_CURSOR_INFO ci;
    ci.dwSize   = 1;
    ci.bVisible = FALSE;
    SetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &ci);
}

void show_cursor(void) {
    CONSOLE_CURSOR_INFO ci;
    ci.dwSize   = 1;
    ci.bVisible = TRUE;
    SetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &ci);
}

void clear_screen(void) {
    system("cls");
}

/* =====================================================================
 *            DATE / TIME  (provided code + extension)
 * ===================================================================== */
void show_current_date_and_weekday(void) {
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    char date_str[20];
    strftime(date_str, sizeof(date_str), "%Y-%m-%d", tm);
    const char *weekdays[] = {"Sunday","Monday","Tuesday","Wednesday",
                               "Thursday","Friday","Saturday"};
    set_color(COL_CYAN);
    printf("  %s, %s", date_str, weekdays[tm->tm_wday]);
    set_color(COL_DEFAULT);
}

void show_greeting(void) {
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    int hour = tm->tm_hour;
    set_color(COL_YELLOW);
    if (hour >= 5 && hour < 12)
        printf("  Good morning!");
    else if (hour >= 12 && hour < 18)
        printf("  Good afternoon!");
    else if (hour >= 18 && hour < 22)
        printf("  Good evening!");
    else
        printf("  Good night!");
    set_color(COL_DEFAULT);
}

/* =====================================================================
 *                     SCOREBOARD FILE I/O
 * ===================================================================== */
void get_filename(char *buf, int game_mode) {
    if (game_mode == CLASSIC)
        strcpy(buf, "classic_best.txt");
    else
        strcpy(buf, "inferno_best.txt");
}

/* Load top 10 from file into board[], returns count */
int load_scores(ScoreEntry board[MAX_SCORES], int game_mode) {
    char fname[32];
    int  count = 0;
    FILE *fp;

    get_filename(fname, game_mode);
    fp = fopen(fname, "r");
    if (fp == NULL) return 0;

    while (count < MAX_SCORES &&
           fscanf(fp, "%16s %d", board[count].name, &board[count].score) == 2)
        count++;

    fclose(fp);
    return count;
}

/* Simple insertion sort descending by score */
void sort_scores(ScoreEntry board[], int count) {
    int i, j;
    ScoreEntry tmp;
    for (i = 1; i < count; i++) {
        tmp = board[i];
        j = i - 1;
        while (j >= 0 && board[j].score < tmp.score) {
            board[j + 1] = board[j];
            j--;
        }
        board[j + 1] = tmp;
    }
}

/* Save new entry — keeps top 10 */
void save_score(int game_mode) {
    ScoreEntry board[MAX_SCORES + 1];
    int count;
    char fname[32];
    FILE *fp;
    int i;

    count = load_scores(board, game_mode);

    /* Add new entry */
    strncpy(board[count].name, player_name, NAME_LEN - 1);
    board[count].name[NAME_LEN - 1] = '\0';
    board[count].score = score;
    count++;

    sort_scores(board, count);
    if (count > MAX_SCORES) count = MAX_SCORES;

    get_filename(fname, game_mode);
    fp = fopen(fname, "w");
    if (fp == NULL) return;

    for (i = 0; i < count; i++)
        fprintf(fp, "%s %d\n", board[i].name, board[i].score);

    fclose(fp);
}

void display_scoreboard(int game_mode) {
    ScoreEntry board[MAX_SCORES];
    int count, i;

    count = load_scores(board, game_mode);

    set_color(COL_YELLOW);
    printf("\n  +----- TOP 10 : %s -----+\n",
           game_mode == CLASSIC ? "CLASSIC" : "INFERNO");
    set_color(COL_DEFAULT);

    if (count == 0) {
        printf("  |  No scores yet. Be the first!    |\n");
    } else {
        for (i = 0; i < count; i++) {
            if (i == 0) set_color(COL_YELLOW);
            else if (i == 1) set_color(COL_WHITE);
            else if (i == 2) set_color(COL_CYAN);
            else set_color(COL_DEFAULT);
            printf("  |  %2d.  %-12s  %6d pts  |\n",
                   i + 1, board[i].name, board[i].score);
        }
    }
    set_color(COL_YELLOW);
    printf("  +----------------------------------+\n");
    set_color(COL_DEFAULT);
}

/* =====================================================================
 *                         GAME INIT
 * ===================================================================== */
void spawn_food(int type) {
    int x, y;
    /* Find a random empty cell */
    do {
        x = rand() % (WIDTH  - 2) + 1;
        y = rand() % (HEIGHT - 2) + 1;
    } while (map[y][x] != EMPTY);

    map[y][x] = type;

    if (type == RED_APPLE) {
        apple_x = x;
        apple_y = y;
    } else if (type == GOLD_APPLE) {
        gold_x         = x;
        gold_y         = y;
        gold_active    = 1;
        gold_spawn_time = time(NULL);
    }
}

void init_game(int game_mode) {
    int i;
    mode = game_mode;

    /* Clear map */
    memset(map, EMPTY, sizeof(map));

    /* Reset state */
    score        = 0;
    game_over    = 0;
    memset(bombs, 0, sizeof(bombs));
    bomb_count   = 0;
    gold_active  = 0;
    dir          = RIGHT;

    delay_ms = (mode == CLASSIC) ? CLASSIC_START_DELAY : INFERNO_START_DELAY;

    /* Load best score */
    ScoreEntry board[MAX_SCORES];
    int count = load_scores(board, mode);
    best_score = (count > 0) ? board[0].score : 0;

    /* Place snake at center, length 3, horizontal */
    length = 3;
    for (i = 0; i < length; i++) {
        body_x[i] = WIDTH / 2 - i;
        body_y[i] = HEIGHT / 2;
        map[body_y[i]][body_x[i]] = SNAKE_BODY;
    }

    /* Spawn first red apple */
    spawn_food(RED_APPLE);

    /* Inferno: add some starting obstacles */
    if (mode == INFERNO) {
        int obs, ox, oy;
        last_obstacle_time = time(NULL);
        for (obs = 0; obs < 5; obs++) {
            do {
                ox = rand() % (WIDTH  - 2) + 1;
                oy = rand() % (HEIGHT - 2) + 1;
            } while (map[oy][ox] != EMPTY);
            map[oy][ox] = OBSTACLE;
        }
    }
}

/* =====================================================================
 *                              DRAW
 * ===================================================================== */
void draw_cell(int x, int y) {
    int cell = map[y][x];

    gotoxy(OX + 1 + x * 2, OY + 1 + y);

    switch (cell) {
        case SNAKE_BODY:
            /* Check if head */
            if (x == body_x[0] && y == body_y[0]) {
                set_color(COL_GREEN);
                printf("O ");
            } else {
                set_color(COL_GREEN);
                printf("o ");
            }
            break;
        case RED_APPLE:
            set_color(COL_RED);
            printf("@ ");
            break;
        case GOLD_APPLE:
            set_color(COL_YELLOW);
            printf("@ ");
            break;
        case BOMB:
            set_color(COL_MAGENTA);
            printf("x ");
            break;
        case OBSTACLE:
            set_color(COL_DARK);
            printf("| ");
            break;
        default:
            set_color(COL_DEFAULT);
            printf("  ");
            break;
    }
    set_color(COL_DEFAULT);
}

void draw_border(void) {
    int x, y;
    set_color(COL_CYAN);

    /* Top border */
    gotoxy(OX, OY);
    printf("+");
    for (x = 0; x < WIDTH; x++) printf("--");
    printf("+");

    /* Bottom border */
    gotoxy(OX, OY + HEIGHT + 1);
    printf("+");
    for (x = 0; x < WIDTH; x++) printf("--");
    printf("+");

    /* Side borders */
    for (y = 1; y <= HEIGHT; y++) {
        gotoxy(OX, OY + y);
        printf("|");
        gotoxy(OX + WIDTH * 2 + 1, OY + y);
        printf("|");
    }
    set_color(COL_DEFAULT);
}

void draw_status(void) {
    gotoxy(OX, OY + HEIGHT + 2);
    set_color(COL_WHITE);
    printf("  Player: ");
    set_color(COL_GREEN);
    printf("%-12s", player_name);
    set_color(COL_WHITE);
    printf("  Score: ");
    set_color(COL_YELLOW);
    printf("%5d", score);
    set_color(COL_WHITE);
    printf("  Best: ");
    set_color(COL_CYAN);
    printf("%5d", best_score);
    set_color(COL_WHITE);
    printf("  Speed: ");
    set_color(COL_RED);
    printf("%3dms", delay_ms);
    set_color(COL_WHITE);
    printf("  Mode: ");
    if (mode == INFERNO) {
        set_color(COL_RED);
        printf("INFERNO");
    } else {
        set_color(COL_GREEN);
        printf("CLASSIC");
    }
    set_color(COL_DEFAULT);

    /* Legend */
    gotoxy(OX, OY + HEIGHT + 3);
    set_color(COL_DEFAULT);
    printf("  ");
    set_color(COL_RED);    printf("@ Red+10  ");
    set_color(COL_YELLOW); printf("@ Gold+50  ");
    set_color(COL_MAGENTA);printf("x Bomb  ");
    if (mode == INFERNO) { set_color(COL_DARK); printf("| Wall  "); }
    set_color(COL_DEFAULT);
    printf("  WASD/Arrows | SPACE=Pause | Q=Quit");
}

void redraw(void) {
    int x, y;
    /* Only redraw cells that changed since last frame */
    for (y = 0; y < HEIGHT; y++) {
        for (x = 0; x < WIDTH; x++) {
            if (map[y][x] != prev_map[y][x]) {
                draw_cell(x, y);
                prev_map[y][x] = map[y][x];
            }
        }
    }
    draw_status();
}

/* =====================================================================
 *                        PAUSE OVERLAY
 * ===================================================================== */
void draw_pause_overlay(void) {
    const char *msg = "PAUSED - press SPACE to resume";
    int len   = (int)strlen(msg);
    int box_w = WIDTH * 2;                 /* interior width of the box */
    int x     = OX + 1 + (box_w - len) / 2;
    int y     = OY + 1 + HEIGHT / 2;

    gotoxy(x, y);
    set_color(COL_YELLOW);
    printf("%s", msg);
    set_color(COL_DEFAULT);
}

void clear_pause_overlay(void) {
    /* Force every cell to be considered "changed" so the next redraw()
       repaints the snake/apples/empty cells that were hidden under the
       pause message. */
    memset(prev_map, -1, sizeof(prev_map));
    redraw();
}

/* =====================================================================
 *                           INPUT
 * ===================================================================== */
int paused = 0;

void check_input(void) {
    int key, key2;

    if (!_kbhit()) return;
    key = _getch();

    /* Arrow keys return 0 or 224 then a second code */
    if (key == 0 || key == 224) {
        key2 = _getch();
        switch (key2) {
            case 72: if (dir != DOWN)  dir = UP;    break; /* up    */
            case 80: if (dir != UP)    dir = DOWN;  break; /* down  */
            case 75: if (dir != RIGHT) dir = LEFT;  break; /* left  */
            case 77: if (dir != LEFT)  dir = RIGHT; break; /* right */
        }
        return;
    }

    /* WASD */
    switch (key) {
        case 'w': case 'W': if (dir != DOWN)  dir = UP;    break;
        case 's': case 'S': if (dir != UP)    dir = DOWN;  break;
        case 'a': case 'A': if (dir != RIGHT) dir = LEFT;  break;
        case 'd': case 'D': if (dir != LEFT)  dir = RIGHT; break;
        case ' ':
            if (mode == CLASSIC) {
                paused = !paused;
                if (paused) {
                    draw_pause_overlay();
                } else {
                    clear_pause_overlay();
                }
            }
            break;
        case 'q': case 'Q':
            game_over = 1;
            break;
    }
}

/* =====================================================================
 *                        SNAKE MOVEMENT
 * ===================================================================== */
void move_snake(int grew) {
    int i;
    int tail_x = body_x[length - 1];
    int tail_y = body_y[length - 1];

    /* Shift body */
    for (i = length - 1; i > 0; i--) {
        body_x[i] = body_x[i - 1];
        body_y[i] = body_y[i - 1];
    }

    /* New head */
    body_x[0] += dx[dir];
    body_y[0] += dy[dir];

    /* Update map */
    map[body_y[0]][body_x[0]] = SNAKE_BODY;

    /* Remove tail from map only if didn't eat */
    if (!grew)
        map[tail_y][tail_x] = EMPTY;
}

/* =====================================================================
 *                            BOMB LOGIC
 * ===================================================================== */
void try_spawn_bomb(void) {
    int i, base_chance, chance, max_active, slot;
    int bx, by;
    time_t now = time(NULL);

    /* Expirer les bombes apres 8 secondes */
    for (i = 0; i < MAX_BOMBS; i++) {
        if (bombs[i].active && now - bombs[i].spawn_time >= 8) {
            map[bombs[i].y][bombs[i].x] = EMPTY;
            bombs[i].active = 0;
            bomb_count--;
        }
    }

    /* Classic: max 1 bombe. Inferno: 1 bombe de plus par 5 segments */
    max_active = (mode == INFERNO) ? 1 + length / 5 : 1;
    if (max_active > MAX_BOMBS) max_active = MAX_BOMBS;
    if (bomb_count >= max_active) return;

    /* Chance augmente avec la taille */
    base_chance = (mode == INFERNO) ? INFERNO_BOMB_CHANCE : CLASSIC_BOMB_CHANCE;
    chance = base_chance / length;
    if (chance < 20) chance = 20;
    if (rand() % chance != 0) return;

    /* Slot libre */
    slot = -1;
    for (i = 0; i < MAX_BOMBS; i++) {
        if (!bombs[i].active) { slot = i; break; }
    }
    if (slot < 0) return;

    /* 3 cases devant la tete */
    bx = body_x[0] + dx[dir] * 3;
    by = body_y[0] + dy[dir] * 3;

    if (bx < 0 || bx >= WIDTH || by < 0 || by >= HEIGHT) return;
    if (map[by][bx] != EMPTY) return;

    map[by][bx]            = BOMB;
    bombs[slot].x          = bx;
    bombs[slot].y          = by;
    bombs[slot].active     = 1;
    bombs[slot].spawn_time = now;
    bomb_count++;
}

void handle_bomb(int slot) {
    int i;

    map[bombs[slot].y][bombs[slot].x] = EMPTY;
    bombs[slot].active = 0;
    bomb_count--;

    if (mode == INFERNO) {
        game_over = 1;
        return;
    }

    /* Classic: -50% score et longueur */
    score  /= 2;
    length /= 2;
    if (length < 1) length = 1;

    memset(map, EMPTY, sizeof(map));
    map[apple_y][apple_x] = RED_APPLE;
    if (gold_active) map[gold_y][gold_x] = GOLD_APPLE;
    for (i = 0; i < MAX_BOMBS; i++)
        if (bombs[i].active) map[bombs[i].y][bombs[i].x] = BOMB;
    for (i = 0; i < length; i++)
        map[body_y[i]][body_x[i]] = SNAKE_BODY;
}

/* =====================================================================
 *                        GOLDEN APPLE TIMER
 * ===================================================================== */
void check_golden_timer(void) {
    if (!gold_active) {
        /* Random chance to spawn golden apple (roughly every 30s) */
        if (rand() % 500 == 0) {
            spawn_food(GOLD_APPLE);
        }
        return;
    }
    /* Remove if 5 seconds elapsed */
    if (time(NULL) - gold_spawn_time >= GOLD_DURATION) {
        map[gold_y][gold_x] = EMPTY;
        gold_active = 0;
    }
}

/* =====================================================================
 *                   INFERNO: OBSTACLE SPAWNER
 * ===================================================================== */
void try_spawn_obstacle(void) {
    int ox, oy;
    if (time(NULL) - last_obstacle_time < OBSTACLE_INTERVAL) return;
    last_obstacle_time = time(NULL);

    do {
        ox = rand() % (WIDTH  - 2) + 1;
        oy = rand() % (HEIGHT - 2) + 1;
    } while (map[oy][ox] != EMPTY);

    map[oy][ox] = OBSTACLE;
}

/* =====================================================================
 *                           SPEED UPDATE
 * ===================================================================== */
void update_speed(void) {
    int threshold  = (mode == CLASSIC) ? 50  : 30;
    int step       = 20;
    int min_delay  = (mode == CLASSIC) ? CLASSIC_MIN_DELAY : INFERNO_MIN_DELAY;

    if (score > 0 && score % threshold == 0) {
        if (delay_ms - step >= min_delay)
            delay_ms -= step;
        else
            delay_ms = min_delay;
    }
}

/* =====================================================================
 *                     DEATH ANIMATION
 * ===================================================================== */
void death_animation(void) {
    int i, blink;
    for (blink = 0; blink < 3; blink++) {
        /* Hide snake */
        for (i = 0; i < length; i++) {
            gotoxy(OX + 1 + body_x[i] * 2, OY + 1 + body_y[i]);
            set_color(COL_DEFAULT);
            printf("  ");
        }
        Sleep(200);
        /* Show snake in red */
        for (i = 0; i < length; i++) {
            gotoxy(OX + 1 + body_x[i] * 2, OY + 1 + body_y[i]);
            set_color(COL_RED);
            printf("o ");
        }
        Sleep(200);
    }
    set_color(COL_DEFAULT);
}

/* =====================================================================
 *                           GAME LOOP
 * ===================================================================== */
void game_loop(void) {
    int new_x, new_y;
    int grew;
    int cell;

    hide_cursor();
    clear_screen();

    /* Draw border ONCE — never redrawn to avoid flicker */
    draw_border();

    /* Force full first draw by invalidating prev_map */
    memset(prev_map, -1, sizeof(prev_map));
    redraw();

    paused = 0;

    while (!game_over) {
        check_input();

        if (paused) {
            Sleep(50);
            continue;
        }

        grew   = 0;
        new_x  = body_x[0] + dx[dir];
        new_y  = body_y[0] + dy[dir];

        /* Wall collision */
        if (new_x < 0 || new_x >= WIDTH ||
            new_y < 0 || new_y >= HEIGHT) {
            game_over = 1;
            break;
        }

        cell = map[new_y][new_x];

        /* Self collision */
        if (cell == SNAKE_BODY) { game_over = 1; break; }

        /* Obstacle collision */
        if (cell == OBSTACLE)   { game_over = 1; break; }

        /* Bomb : trouver le slot */
        if (cell == BOMB) {
            int bi;
            for (bi = 0; bi < MAX_BOMBS; bi++) {
                if (bombs[bi].active &&
                    bombs[bi].x == new_x && bombs[bi].y == new_y) {
                    handle_bomb(bi);
                    break;
                }
            }
            if (game_over) break;
            redraw();
            Sleep(delay_ms);
            continue;
        }

        /* Red apple */
        if (cell == RED_APPLE) {
            score += 10;
            if (score > best_score) best_score = score;
            grew = 1;
            length++;
            /* Effacer toutes les bombes actives quand on mange */
            {
                int bi;
                for (bi = 0; bi < MAX_BOMBS; bi++) {
                    if (bombs[bi].active) {
                        map[bombs[bi].y][bombs[bi].x] = EMPTY;
                        bombs[bi].active = 0;
                    }
                }
                bomb_count = 0;
            }
            move_snake(grew);
            spawn_food(RED_APPLE);
            update_speed();
            redraw();
            Sleep(delay_ms);
            continue;
        }

        /* Golden apple */
        if (cell == GOLD_APPLE) {
            score += 50;
            if (score > best_score) best_score = score;
            grew   = 1;
            length += 2;
            gold_active = 0;
            /* Effacer toutes les bombes actives quand on mange */
            {
                int bi;
                for (bi = 0; bi < MAX_BOMBS; bi++) {
                    if (bombs[bi].active) {
                        map[bombs[bi].y][bombs[bi].x] = EMPTY;
                        bombs[bi].active = 0;
                    }
                }
                bomb_count = 0;
            }
            move_snake(grew);
            update_speed();
            redraw();
            Sleep(delay_ms);
            continue;
        }

        /* Normal move */
        move_snake(grew);

        /* Timers */
        check_golden_timer();
        try_spawn_bomb();
        if (mode == INFERNO) try_spawn_obstacle();

        redraw();
        Sleep(delay_ms);
    }

    /* Death */
    death_animation();

    /* Save score if it's in top 10 */
    ScoreEntry board[MAX_SCORES];
    int count = load_scores(board, mode);
    if (count < MAX_SCORES || score > board[count - 1].score)
        save_score(mode);

    /* Game over screen */
    show_cursor();
    gotoxy(0, HEIGHT + 5);
    set_color(COL_RED);
    printf("\n  GAME OVER!\n");
    set_color(COL_WHITE);
    printf("  Final score : %d\n", score);
    printf("  Best score  : %d\n\n", best_score);
    set_color(COL_DEFAULT);
}

/* =====================================================================
 *                            MENUS
 * ===================================================================== */
void print_logo(void) {
    set_color(COL_GREEN);
    printf("\n");
    printf("   _____ _   _          _  _______ \n");
    printf("  / ____| \\ | |   /\\   | |/ /  ___|\n");
    printf(" | (___ |  \\| |  /  \\  | ' /| |__  \n");
    printf("  \\___ \\| . ` | / /\\ \\ |  < |  __| \n");
    printf("  ____) | |\\  |/ ____ \\| . \\| |___ \n");
    printf(" |_____/|_| \\_/_/    \\_\\_|\\_\\\\____/ \n");
    set_color(COL_DEFAULT);
    printf("\n");
    // i make like the first assigmnent we have before haha
}

void how_to_play(void) {
    clear_screen();
    set_color(COL_CYAN);
    printf("\n  ===== HOW TO PLAY =====\n\n");
    set_color(COL_DEFAULT);
    printf("  Move      : WASD or Arrow keys\n");
    printf("  Pause     : SPACE (Classic only)\n");
    printf("  Quit      : Q\n\n");
    set_color(COL_RED);    printf("  @");
    set_color(COL_DEFAULT);printf(" Red apple   : +10 pts, +1 length\n");
    set_color(COL_YELLOW); printf("  @");
    set_color(COL_DEFAULT);printf(" Golden apple: +50 pts, +2 length (Spawn 5 sec only!)\n");
    set_color(COL_MAGENTA);printf("  x");
    set_color(COL_DEFAULT);printf(" Bomb        : Classic = -50%% | Inferno = instant death\n");
    set_color(COL_DARK);   printf("  |");
    set_color(COL_DEFAULT);printf(" Obstacle    : Inferno mode only\n\n");
    set_color(COL_CYAN);
    printf("  Press any key to go back...\n");
    set_color(COL_DEFAULT);
    _getch();
}

void mode_menu(int game_mode) {
    char input[8];
    int  choice;

    while (1) {
        clear_screen();
        print_logo();

        if (game_mode == CLASSIC) {
            set_color(COL_GREEN);
            printf("  ===== CLASSIC MODE =====\n");
        } else {
            set_color(COL_RED);
            printf("  ===== INFERNO MODE =====\n");
        }
        set_color(COL_DEFAULT);
        printf("\n  Player: ");
        set_color(COL_YELLOW);
        printf("%s\n", player_name);
        set_color(COL_DEFAULT);

        display_scoreboard(game_mode);

        printf("\n  [1] Play\n");
        printf("  [0] Back\n\n");
        printf("  Choice: ");

        fgets(input, sizeof(input), stdin);
        if (sscanf(input, "%d", &choice) != 1) {
            printf("  Invalid input.\n");
            Sleep(800);
            continue;
        }

        if (choice == 1) {
            init_game(game_mode);
            game_loop();

            /* After game: play again or back */
            printf("  [1] Play again  [0] Main menu\n");
            printf("  Choice: ");
            fgets(input, sizeof(input), stdin);
            sscanf(input, "%d", &choice);
            if (choice == 1) continue;
            else return;
        } else if (choice == 0) {
            return;
        } else {
            printf("  Invalid choice.\n");
            Sleep(800);
        }
    }
}

void main_menu(void) {
    char input[8];
    int  choice;

    while (1) {
        clear_screen();
        print_logo();

        show_current_date_and_weekday();
        printf("\n");
        show_greeting();
        printf(" Welcome, ");
        set_color(COL_YELLOW);
        printf("%s", player_name);
        set_color(COL_DEFAULT);
        printf("!\n\n");

        /* Mini scoreboard in menu */
        printf("  --- Top 3 Classic ---\n");
        ScoreEntry board[MAX_SCORES];
        int count = load_scores(board, CLASSIC);
        int i;
        for (i = 0; i < count && i < 3; i++) {
            set_color(i == 0 ? COL_YELLOW : COL_DEFAULT);
            printf("  %d. %-12s %d\n", i+1, board[i].name, board[i].score);
        }
        if (count == 0) { set_color(COL_DARK); printf("  No scores yet.\n"); }
        set_color(COL_DEFAULT);

        printf("\n");
        set_color(COL_GREEN);
        printf("  [1] Classic Mode\n");
        set_color(COL_RED);
        printf("  [2] Inferno Mode\n");
        set_color(COL_CYAN);
        printf("  [3] How to play\n");
        set_color(COL_DEFAULT);
        printf("  [0] Exit\n\n");
        printf("  Choice: ");

        fgets(input, sizeof(input), stdin);
        if (sscanf(input, "%d", &choice) != 1) {
            printf("  Invalid input.\n");
            Sleep(800);
            continue;
        }

        switch (choice) {
            case 1: mode_menu(CLASSIC); break;
            case 2: mode_menu(INFERNO); break;
            case 3: how_to_play();      break;
            case 0:
                clear_screen();
                set_color(COL_GREEN);
                printf("\n  Thanks for playing! See you next time.\n\n");
                set_color(COL_DEFAULT);
                return;
            default:
                printf("  Invalid choice.\n");
                Sleep(800);
                break;
        }
    }
}

/* =====================================================================
 *                              MAIN
 * ===================================================================== */
int main(void) {
    char input[NAME_LEN + 8];

    srand((unsigned int)time(NULL));
    show_cursor();

    /* Get player name */
    clear_screen();
    print_logo();
    set_color(COL_CYAN);
    printf("  Enter your name (max 16 chars): ");
    set_color(COL_DEFAULT);
    fgets(input, sizeof(input), stdin);
    /* Remove newline */
    input[strcspn(input, "\n")] = '\0';
    if (strlen(input) == 0) strcpy(input, "Player");
    strncpy(player_name, input, NAME_LEN - 1);
    player_name[NAME_LEN - 1] = '\0';

    main_menu();

    return 0;
}
