#include <iostream>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstdlib>
#include <pthread.h>
#include <signal.h>
#include "../shared.h"

GameState* gs;

void* enemy_thread(void* arg) {
    int id = *(int*)arg;
    delete (int*)arg;

    std::cout << "Enemy " << id+1 << " thread started!\n";

    while (!gs->game_over && gs->enemies[id].alive) {

        // wait until it's this enemy's turn
        if (gs->active_enemy != id || !gs->awaiting_enemy_input) {
            usleep(100000);
            continue;
        }

        usleep(100000);

        // find alive players
        int alive_players[4];
        int count = 0;
        for (int i = 0; i < gs->player_count; i++)
            if (gs->players[i].alive)
                alive_players[count++] = i;

        int action, target = -1;
        if (count == 0 || rand() % 10 < 3) {
            action = 5;
        } else {
            action = 0;
            target = alive_players[rand() % count];
        }

        pthread_mutex_lock(&gs->mutex);
        gs->enemy_actions[id].type   = action;
        gs->enemy_actions[id].target = target;
        gs->enemy_actions[id].source = id;
        gs->enemy_actions[id].ready  = true;
        gs->awaiting_enemy_input     = false;
        pthread_mutex_unlock(&gs->mutex);

        if (action == 0)
            std::cout << "Enemy " << id+1 << " chose to attack Player "
                      << target+1 << "!\n";
        else
            std::cout << "Enemy " << id+1 << " skips turn.\n";
    }

    std::cout << "Enemy " << id+1 << " thread ending.\n";
    return NULL;
}

int main() {
    srand(221310 + 1);

    int fd = shm_open("/chrono_rift", O_RDWR, 0666);
    if (fd == -1) {
        std::cerr << "ASP: Cannot find shared memory. Start arbiter first!\n";
        return 1;
    }
    gs = (GameState*) mmap(NULL, sizeof(GameState),
        PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (gs == MAP_FAILED) {
        std::cerr << "ASP: Failed to map shared memory\n";
        return 1;
    }
    gs->asp_pid = getpid();
    std::cout << "ASP connected! PID: " << gs->asp_pid
              << " Managing " << gs->enemy_count << " enemies.\n";

    // track threads and which wave they belong to
    pthread_t threads[9];
    int last_spawned_count = 0;
    int current_wave = 0;

    // spawn initial enemy threads
    for (int i = 0; i < gs->enemy_count; i++) {
        int* id = new int(i);
        pthread_create(&threads[i], NULL, enemy_thread, id);
        std::cout << "Spawned thread for Enemy " << i+1 << "\n";
        last_spawned_count = gs->enemy_count;
    }

    // main ASP loop — watch for new waves
    while (!gs->game_over) {
        usleep(500000);

        // check if new wave spawned
        // detect: all previous enemies dead but new ones alive
        bool any_alive = false;
        for (int i = 0; i < last_spawned_count; i++)
            if (gs->enemies[i].alive) { any_alive = true; break; }

        if (!any_alive && gs->enemy_count > 0 && !gs->game_over) {
            // wait for old threads to finish
            for (int i = 0; i < last_spawned_count; i++)
                pthread_join(threads[i], NULL);

            // check if new wave appeared
            bool new_wave = false;
            for (int i = 0; i < gs->enemy_count; i++) {
                if (gs->enemies[i].alive) { new_wave = true; break; }
            }

            if (new_wave) {
                current_wave++;
                std::cout << "ASP: Spawning threads for wave "
                          << current_wave+1 << "!\n";
                for (int i = 0; i < gs->enemy_count; i++) {
                    int* id = new int(i);
                    pthread_create(&threads[i], NULL, enemy_thread, id);
                    std::cout << "Spawned thread for Enemy " << i+1 << "\n";
                }
                last_spawned_count = gs->enemy_count;
            }
        }
    }

    std::cout << "\nGame over! ASP shutting down.\n";

    for (int i = 0; i < last_spawned_count; i++)
        pthread_join(threads[i], NULL);

    munmap(gs, sizeof(GameState));
    return 0;
}