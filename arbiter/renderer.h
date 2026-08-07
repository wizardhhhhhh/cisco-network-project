#pragma once
#include <ncurses.h>
#include <locale.h>
#include <cstring>
#include "../shared.h"

void draw_bar(int y, int x, int val, int max, int width, int color) {
    int filled = (max > 0) ? (val * width / max) : 0;
    if (filled > width) filled = width;
    attron(COLOR_PAIR(color));
    for (int i = 0; i < filled; i++)
        mvaddch(y, x + i, '#');
    attroff(COLOR_PAIR(color));
    for (int i = filled; i < width; i++)
        mvaddch(y, x + i, '-');
}

void draw_screen(GameState* gs) {
    clear();

    // title
    attron(COLOR_PAIR(2) | A_BOLD);
    mvprintw(0, 0, "  CHRONO RIFT - OPERATING SYSTEMS  ");
    mvprintw(1, 0, "  CS2006 | Roll: 22i-1310          ");
    attroff(COLOR_PAIR(2) | A_BOLD);

    // players section
    attron(COLOR_PAIR(2) | A_BOLD);
    mvprintw(4, 0, "[ PLAYERS ]");
    attroff(COLOR_PAIR(2) | A_BOLD);

    for (int i = 0; i < gs->player_count; i++) {
        int row = 5 + (i * 3);
        Entity& p = gs->players[i];

        if (!p.alive) {
            attron(COLOR_PAIR(3));
            mvprintw(row, 0, "Player %d  [DEAD]", i+1);
            attroff(COLOR_PAIR(3));
            continue;
        }

        attron(A_BOLD);
        mvprintw(row, 0, "Player %d", i+1);
        attroff(A_BOLD);
        mvprintw(row, 10, "HP: %d/%d", p.hp, p.max_hp);
        draw_bar(row, 35, p.hp, p.max_hp, 20, 2);

        mvprintw(row+1, 10, "SP: %d/%d", p.stamina, p.max_stamina);
        draw_bar(row+1, 35, p.stamina, p.max_stamina, 20, 4);

        if (p.stunned) {
            attron(COLOR_PAIR(3));
            mvprintw(row, 57, "[STUNNED]");
            attroff(COLOR_PAIR(3));
        }

        if (gs->active_player == i && gs->awaiting_input) {
            attron(COLOR_PAIR(4) | A_BOLD);
            mvprintw(row, 58, "<<< YOUR TURN");
            attroff(COLOR_PAIR(4) | A_BOLD);
        }
    }

    // enemies section
    int enemy_start = 5 + (gs->player_count * 3) + 1;
    attron(COLOR_PAIR(3) | A_BOLD);
    mvprintw(enemy_start, 0, "[ ENEMIES ]");
    attroff(COLOR_PAIR(3) | A_BOLD);

    for (int i = 0; i < gs->enemy_count; i++) {
        int row = enemy_start + 1 + (i * 3);
        Entity& e = gs->enemies[i];

        if (!e.alive) {
            attron(COLOR_PAIR(3));
            mvprintw(row, 0, "Enemy %d   [DEFEATED]", i+1);
            attroff(COLOR_PAIR(3));
            continue;
        }

        attron(A_BOLD);
        mvprintw(row, 0, "Enemy  %d", i+1);
        attroff(A_BOLD);
        mvprintw(row, 10, "HP: %d/%d", e.hp, e.max_hp);
        draw_bar(row, 35, e.hp, e.max_hp, 20, 3);

        mvprintw(row+1, 10, "SP: %d/%d", e.stamina, e.max_stamina);
        draw_bar(row+1, 35, e.stamina, e.max_stamina, 20, 4);

        if (e.stunned) {
            attron(COLOR_PAIR(3));
            mvprintw(row, 57, "[STUNNED]");
            attroff(COLOR_PAIR(3));
        }
    }

    // stats
    int stats_row = enemy_start + 1 + (gs->enemy_count * 3) + 1;
    mvprintw(stats_row, 0,
        "Enemies Killed: %d/10    Game Over: %s",
        gs->enemies_killed,
        gs->game_over ? "YES" : "NO");

    // inventory display
    int inv_row = stats_row + 2;
    attron(COLOR_PAIR(4) | A_BOLD);
    mvprintw(inv_row, 0, "[ INVENTORY ]");
    attroff(COLOR_PAIR(4) | A_BOLD);

    for (int p = 0; p < gs->player_count; p++) {
        inv_row++;
        mvprintw(inv_row, 0, "P%d: ", p+1);
        int col = 4;
        for (int s = 0; s < 20; s++) {
            if (gs->players[p].inventory[s].occupied) {
                attron(COLOR_PAIR(2));
                mvprintw(inv_row, col, "[%s]",
                    gs->players[p].inventory[s].name);
                attroff(COLOR_PAIR(2));
                col += strlen(gs->players[p].inventory[s].name) + 2;
            } else if (!gs->players[p].inventory[s].is_part) {
                mvprintw(inv_row, col, "[ ]");
                col += 3;
            }
        }
    }
   // action log
        mvprintw(inv_row + 2, 0, "[ ACTION LOG ]");
        for (int i = 0; i < gs->log_count && i < 5; i++)
            mvprintw(inv_row + 3 + i, 0, "> %s", gs->action_log[i]);
    refresh();
}

void* render_loop(void* arg) {
    GameState* gs = (GameState*) arg;

    setlocale(LC_ALL, "");
    initscr();
    cbreak();
    noecho();
    curs_set(0);
    nodelay(stdscr, TRUE);

    start_color();
    init_pair(1, COLOR_WHITE,  COLOR_BLACK);
    init_pair(2, COLOR_GREEN,  COLOR_BLACK);
    init_pair(3, COLOR_RED,    COLOR_BLACK);
    init_pair(4, COLOR_YELLOW, COLOR_BLACK);

    while (!gs->game_over) {
        pthread_mutex_lock(&gs->mutex);
        draw_screen(gs);
        pthread_mutex_unlock(&gs->mutex);
        usleep(100000);
    }

    draw_screen(gs);
    usleep(2000000);

    endwin();
    return NULL;
}