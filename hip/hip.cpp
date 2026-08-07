#include <iostream>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <pthread.h>
#include <signal.h>
#include "../shared.h"

GameState* gs;
pthread_mutex_t input_mutex = PTHREAD_MUTEX_INITIALIZER;

void* player_thread(void* arg) {
    int pid = *(int*)arg;
    delete (int*)arg;

    std::cout << "Player " << pid+1 << " thread started!\n";

    while (!gs->game_over) {
        // only act when it's this player's turn
        if (!gs->awaiting_input || gs->active_player != pid) {
            usleep(100000);
            continue;
        }

        pthread_mutex_lock(&input_mutex);

        // double check after acquiring lock
        if (!gs->awaiting_input || gs->active_player != pid) {
            pthread_mutex_unlock(&input_mutex);
            continue;
        }

        std::cout << "\n=== Player " << pid+1 << "'s Turn ===\n";
        std::cout << "Your HP:      " << gs->players[pid].hp << "\n";
        std::cout << "Your Stamina: " << gs->players[pid].stamina << "\n";

        // show inventory
        std::cout << "Inventory: ";
        bool has_any = false;
        for (int s = 0; s < 20; s++) {
            if (gs->players[pid].inventory[s].occupied) {
                std::cout << "[" << s << "="
                          << gs->players[pid].inventory[s].name
                          << " dmg:" << gs->players[pid].inventory[s].damage << "] ";
                has_any = true;
            }
        }
        if (!has_any) std::cout << "(empty)";
        std::cout << "\n";

        std::cout << "\nChoose action:\n";
        std::cout << "  0 = Attack (Strike)\n";
        std::cout << "  1 = Attack (Stun) — freezes enemy 3 seconds\n";
        std::cout << "  3 = Attack (Exhaust) — drains enemy stamina\n";
        std::cout << "  2 = Use Weapon from inventory\n";
        std::cout << "  7 = Swap In — retrieve weapon from long-term storage\n";
        std::cout << "  4 = Heal — restores 10% HP\n";
        std::cout << "  5 = Skip\n";
        std::cout << "  6 = Ultimate Ability (need Solar Core + Lunar Blade)\n";
        std::cout << "  9 = Quit game\n";
        std::cout << "Action: ";

        int action;
        std::cin >> action;

        // quit
        if (action == 9) {
            std::cout << "Quitting — sending SIGTERM to arbiter...\n";
            kill(gs->arbiter_pid, SIGTERM);
            pthread_mutex_unlock(&input_mutex);
            break;
        }

        // use weapon
        if (action == 2) {
            bool has_weapon = false;
            std::cout << "Your weapons:\n";
            for (int s = 0; s < 20; s++) {
                if (gs->players[pid].inventory[s].occupied) {
                    std::cout << "  slot " << s << " = "
                              << gs->players[pid].inventory[s].name
                              << " (dmg: " << gs->players[pid].inventory[s].damage << ")\n";
                    has_weapon = true;
                }
            }
            if (!has_weapon) {
                std::cout << "No weapons in inventory!\n";
                pthread_mutex_unlock(&input_mutex);
                continue;
            }
            std::cout << "Choose weapon slot: ";
            int slot; std::cin >> slot;
            std::cout << "Choose enemy (";
            for (int i = 0; i < gs->enemy_count; i++)
                if (gs->enemies[i].alive) std::cout << i+1 << " ";
            std::cout << "): ";
            int target; std::cin >> target; target--;
            if (target < 0) target = 0;
            if (target >= gs->enemy_count) target = 0;
            pthread_mutex_lock(&gs->mutex);
            gs->player_action.type       = 2;
            gs->player_action.target     = target;
            gs->player_action.weapon_idx = slot;
            gs->player_action.source     = pid;
            gs->player_action.ready      = true;
            gs->awaiting_input           = false;
            pthread_mutex_unlock(&gs->mutex);
            std::cout << "Action submitted!\n";
            pthread_mutex_unlock(&input_mutex);
            continue;
        }

        // swap in
        if (action == 7) {
            std::cout << "Enter storage slot (0, 1, 2...): ";
            int slot; std::cin >> slot;
            pthread_mutex_lock(&gs->mutex);
            gs->player_action.type       = 7;
            gs->player_action.weapon_idx = slot;
            gs->player_action.source     = pid;
            gs->player_action.ready      = true;
            gs->awaiting_input           = false;
            pthread_mutex_unlock(&gs->mutex);
            std::cout << "Action submitted!\n";
            pthread_mutex_unlock(&input_mutex);
            continue;
        }

        // ultimate ability
        if (action == 6) {
            bool has_solar = false, has_lunar = false;
            for (int s = 0; s < 20; s++) {
                if (gs->players[pid].inventory[s].occupied) {
                    if (strcmp(gs->players[pid].inventory[s].name, "Solar Core") == 0)
                        has_solar = true;
                    if (strcmp(gs->players[pid].inventory[s].name, "Lunar Blade") == 0)
                        has_lunar = true;
                }
            }
            if (!has_solar || !has_lunar) {
                std::cout << "You need both Solar Core AND Lunar Blade!\n";
                pthread_mutex_unlock(&input_mutex);
                continue;
            }
            pthread_mutex_lock(&gs->mutex);
            gs->player_action.type   = 6;
            gs->player_action.source = pid;
            gs->player_action.ready  = true;
            gs->awaiting_input       = false;
            pthread_mutex_unlock(&gs->mutex);
            std::cout << "ULTIMATE ABILITY triggered!\n";
            pthread_mutex_unlock(&input_mutex);
            continue;
        }

        // actions that need a target
        int target = 0;
        if (action == 0 || action == 1 || action == 3) {
            std::cout << "Choose enemy (";
            for (int i = 0; i < gs->enemy_count; i++)
                if (gs->enemies[i].alive) std::cout << i+1 << " ";
            std::cout << "): ";
            std::cin >> target; target--;
            if (target < 0) target = 0;
            if (target >= gs->enemy_count) target = 0;
        }

        pthread_mutex_lock(&gs->mutex);
        gs->player_action.type   = action;
        gs->player_action.target = target;
        gs->player_action.source = pid;
        gs->player_action.ready  = true;
        gs->awaiting_input       = false;
        pthread_mutex_unlock(&gs->mutex);
        std::cout << "Action submitted!\n";
        pthread_mutex_unlock(&input_mutex);
    }

    std::cout << "Player " << pid+1 << " thread ending.\n";
    return NULL;
}

int main() {
    int fd = shm_open("/chrono_rift", O_RDWR, 0666);
    if (fd == -1) {
        std::cerr << "HIP: Cannot find shared memory. Start arbiter first!\n";
        return 1;
    }
    gs = (GameState*) mmap(NULL, sizeof(GameState),
        PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (gs == MAP_FAILED) {
        std::cerr << "HIP: Failed to map shared memory\n";
        return 1;
    }

    gs->hip_pid = getpid();
    std::cout << "HIP connected! PID: " << gs->hip_pid << "\n";

    // spawn one thread per player
    pthread_t threads[4];
    for (int i = 0; i < gs->player_count; i++) {
        int* id = new int(i);
        pthread_create(&threads[i], NULL, player_thread, id);
        std::cout << "Spawned thread for Player " << i+1 << "\n";
    }

    // wait until game over
    while (!gs->game_over) {
        usleep(500000);
    }

    std::cout << "\nGame over! HIP shutting down.\n";
    for (int i = 0; i < gs->player_count; i++)
        pthread_join(threads[i], NULL);

    munmap(gs, sizeof(GameState));
    return 0;
}