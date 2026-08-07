#include <signal.h>
#include <iostream>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <cstdlib>
#include <pthread.h>
#include "../shared.h"
#include "renderer.h"
#include "inventory.h"
#include "deadlock.h"

GameState* global_gs = nullptr;



void log_action(GameState* gs, const char* msg) {
    for (int i = 4; i > 0; i--)
        strncpy(gs->action_log[i], gs->action_log[i-1], 128);
    strncpy(gs->action_log[0], msg, 128);
    if (gs->log_count < 5) gs->log_count++;
}

void sigterm_handler(int sig) {
    (void)sig;
    if (global_gs)
        global_gs->game_over = true;
}
void resume_asp(int sig) {
    (void)sig;

    if (global_gs && global_gs->asp_pid > 0) {

        kill(global_gs->asp_pid, SIGCONT);

        // clear stun state
        for (int i = 0; i < global_gs->enemy_count; i++) {
            global_gs->enemies[i].stunned = false;
        }

        // release artifacts
        for (int i = 0; i < 3; i++) {
            global_gs->artifacts[i].locked = false;
            global_gs->artifacts[i].owner  = -1;
        }

        log_action(global_gs,
            "Enemies resumed! Artifacts released.");
    }
}

int main() {
    srand(221310);

    shm_unlink("/chrono_rift");
    int fd = shm_open("/chrono_rift", O_CREAT | O_RDWR, 0666);
    if (fd == -1) { std::cerr << "Failed to create shared memory\n"; return 1; }
    ftruncate(fd, sizeof(GameState));
    GameState* gs = (GameState*) mmap(NULL, sizeof(GameState),
        PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (gs == MAP_FAILED) { std::cerr << "Failed to map shared memory\n"; return 1; }
    memset(gs, 0, sizeof(GameState));

    global_gs       = gs;
    signal(SIGALRM, resume_asp);
    gs->arbiter_pid = getpid();
    gs->log_count   = 0;
    signal(SIGTERM, sigterm_handler);
    signal(SIGINT,  sigterm_handler);

    std::cout << "=== CHRONO RIFT ===\n";
    std::cout << "Choose party size (1-4): ";
    std::cin >> gs->player_count;
    if (gs->player_count < 1) gs->player_count = 1;
    if (gs->player_count > 4) gs->player_count = 4;

    gs->enemy_count = (rand() % 8) + 2;

    for (int i = 0; i < gs->player_count; i++) {
        gs->players[i].alive       = true;
        gs->players[i].hp          = 221310 + (rand() % 901 + 100);
        gs->players[i].max_hp      = gs->players[i].hp;
        gs->players[i].damage      = 0 + 10;
        gs->players[i].speed       = 50;
        gs->players[i].stamina     = 0;
        gs->players[i].max_stamina = 100;
        gs->players[i].stunned     = false;
    }

    for (int i = 0; i < gs->enemy_count; i++) {
        gs->enemies[i].alive       = true;
        gs->enemies[i].hp          = 10 + (rand() % 151 + 50);
        gs->enemies[i].max_hp      = gs->enemies[i].hp;
        gs->enemies[i].damage      = 1 + 10;
        gs->enemies[i].speed = rand() % 15 + 8;
        gs->enemies[i].stamina     = 0;
        gs->enemies[i].max_stamina = 150;
        gs->enemies[i].stunned     = false;
    }

    strcpy(gs->artifacts[0].name, "Solar Core");
    gs->artifacts[0].in_game = true;
    gs->artifacts[0].locked  = false;
    gs->artifacts[0].owner   = -1;
    strcpy(gs->artifacts[1].name, "Lunar Blade");
    gs->artifacts[1].in_game = true;
    gs->artifacts[1].locked  = false;
    gs->artifacts[1].owner   = -1;
    strcpy(gs->artifacts[2].name, "Eclipse Relic");
    gs->artifacts[2].in_game = false;
    gs->artifacts[2].locked  = false;
    gs->artifacts[2].owner   = -1;

    gs->game_over      = false;
    gs->enemies_killed = 0;

    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
    pthread_mutex_init(&gs->mutex, &attr);
    pthread_mutex_init(&gs->artifact_mutex, &attr);
    pthread_mutexattr_destroy(&attr);

    add_weapon(gs->players[0], 0, "Splinter Stick", 2, 12);
    add_weapon(gs->players[0], 0, "Venom Dagger", 4, 30);
    if (gs->player_count > 1)
        add_weapon(gs->players[1], 1, "Splinter Stick", 2, 12);

    std::cout << "\n=== GAME INITIALIZED ===\n";
    std::cout << "Players: " << gs->player_count << "\n";
    std::cout << "Enemies: " << gs->enemy_count << "\n";
    for (int i = 0; i < gs->player_count; i++)
        std::cout << "Player " << i+1 << " HP: " << gs->players[i].hp
                  << "  Speed: " << gs->players[i].speed << "\n";
    for (int i = 0; i < gs->enemy_count; i++)
        std::cout << "Enemy  " << i+1 << " HP: " << gs->enemies[i].hp
                  << "  Speed: " << gs->enemies[i].speed << "\n";

    pthread_t deadlock_thread;
    pthread_create(&deadlock_thread, NULL, deadlock_detector, gs);

    pthread_t render_thread;
    pthread_create(&render_thread, NULL, render_loop, gs);

    sleep(1);

    while (!gs->game_over) {
        sleep(1);

        // fill stamina
        pthread_mutex_lock(&gs->mutex);
        for (int i = 0; i < gs->player_count; i++) {
            if (!gs->players[i].alive || gs->players[i].stunned) continue;
            gs->players[i].stamina += gs->players[i].speed;
            if (gs->players[i].stamina > gs->players[i].max_stamina)
                gs->players[i].stamina = gs->players[i].max_stamina;
        }
        for (int i = 0; i < gs->enemy_count; i++) {
            if (!gs->enemies[i].alive || gs->enemies[i].stunned) continue;
            gs->enemies[i].stamina += gs->enemies[i].speed;
            if (gs->enemies[i].stamina > gs->enemies[i].max_stamina)
                gs->enemies[i].stamina = gs->enemies[i].max_stamina;
        }
        pthread_mutex_unlock(&gs->mutex);

        bool player_turn = false;
        int selected_id = -1;

        // player turns
        for (int i = 0; i < gs->player_count; i++) {

            if (!gs->players[i].alive)
                continue;

            if (gs->players[i].stamina >=
                gs->players[i].max_stamina) {

                player_turn = true;
                selected_id = i;
                break;
            }
        }
        if (!player_turn) {

                for (int i = 0; i < gs->enemy_count; i++) {

                    if (!gs->enemies[i].alive)
                        continue;

                    if (gs->enemies[i].stamina >=
                        gs->enemies[i].max_stamina) {

                        selected_id = i;
                        break;
                    }
                }
            }
            if (player_turn && selected_id != -1) {

                int i = selected_id;

                pthread_mutex_lock(&gs->mutex);

                gs->active_player = i;
                gs->awaiting_input = true;

                pthread_mutex_unlock(&gs->mutex);
            int waited = 0;
            
           while (!gs->player_action.ready && waited < 10) {
                    sleep(1);
                    waited++;
                }
            
            if (!gs->player_action.ready) {
                pthread_mutex_lock(&gs->mutex);
                gs->player_action.type  = 5;
                gs->player_action.ready = true;
                gs->awaiting_input      = false;
                pthread_mutex_unlock(&gs->mutex);
            }
        
            pthread_mutex_lock(&gs->mutex);
            
            int action = gs->player_action.type;
            char buf[128];

            if (action == 0) { // strike
                int target = gs->player_action.target;
                if (target < 0 || target >= gs->enemy_count
                    || !gs->enemies[target].alive) target = 0;
                gs->enemies[target].hp -= gs->players[i].damage;
                gs->players[i].stamina  = 0;
                snprintf(buf, 128, "P%d strikes E%d for %d dmg! HP:%d",
                    i+1, target+1, gs->players[i].damage, gs->enemies[target].hp);
                log_action(gs, buf);
                if (gs->enemies[target].hp <= 0) {
                    gs->enemies[target].alive = false;
                    gs->enemies_killed++;
                    if (gs->enemies_killed == 1 && !gs->artifacts[2].in_game) {
                        gs->artifacts[2].in_game = true;
                        log_action(gs, "*** ECLIPSE RELIC appeared! ***");
                    }
                    snprintf(buf, 128, "E%d DEFEATED! (%d/10)", target+1, gs->enemies_killed);
                    log_action(gs, buf);
                    if (rand() % 2 == 0) {
                        int drop_idx = rand() % WEAPON_COUNT;
                        pthread_mutex_unlock(&gs->mutex);
                        std::cout << "\nEnemy dropped: " << WEAPONS[drop_idx].name
                                  << " (dmg:" << WEAPONS[drop_idx].damage << ")!\n";
                        std::cout << "Pick it up? (1=Yes, 0=No): ";
                        int choice; std::cin >> choice;
                        if (choice == 1) {
                            add_weapon(gs->players[i], i,
                                      WEAPONS[drop_idx].name,
                                      WEAPONS[drop_idx].slot_size,
                                      WEAPONS[drop_idx].damage);
                            log_action(gs, "Player picked up dropped weapon!");
                        } else {
                            log_action(gs, "Enemy picked up the weapon!");
                        }
                        pthread_mutex_lock(&gs->mutex);
                    }
                }

            } else if (action == 1) { // stun
                int target = gs->player_action.target;
                if (target < 0 || target >= gs->enemy_count
                    || !gs->enemies[target].alive) target = 0;
                gs->players[i].stamina      = 0;
                gs->enemies[target].stunned = true;
                kill(gs->asp_pid, SIGSTOP);
                alarm(3);
                snprintf(buf, 128, "P%d STUNS E%d! Frozen 3 sec!", i+1, target+1);
                log_action(gs, buf);

            } else if (action == 2) { // use weapon
                int target     = gs->player_action.target;
                int weapon_idx = gs->player_action.weapon_idx;
                if (target < 0 || target >= gs->enemy_count
                    || !gs->enemies[target].alive) target = 0;
                int dmg = 0;
                if (weapon_idx >= 0 && weapon_idx < 20
                    && gs->players[i].inventory[weapon_idx].occupied)
                    dmg = gs->players[i].inventory[weapon_idx].damage;
                if (dmg > 0) {
                    gs->enemies[target].hp -= dmg;
                    gs->players[i].stamina  = 0;
                    snprintf(buf, 128, "P%d uses weapon on E%d for %d dmg! HP:%d",
                        i+1, target+1, dmg, gs->enemies[target].hp);
                    log_action(gs, buf);
                    if (gs->enemies[target].hp <= 0) {
                        gs->enemies[target].alive = false;
                        gs->enemies_killed++;
                        if (gs->enemies_killed == 1 && !gs->artifacts[2].in_game) {
                            gs->artifacts[2].in_game = true;
                            log_action(gs, "*** ECLIPSE RELIC appeared! ***");
                        }
                        snprintf(buf, 128, "E%d DEFEATED! (%d/10)", target+1, gs->enemies_killed);
                        log_action(gs, buf);
                        if (rand() % 2 == 0) {
                            int drop_idx = rand() % WEAPON_COUNT;
                            pthread_mutex_unlock(&gs->mutex);
                            std::cout << "\nEnemy dropped: " << WEAPONS[drop_idx].name
                                      << " (dmg:" << WEAPONS[drop_idx].damage << ")!\n";
                            std::cout << "Pick it up? (1=Yes, 0=No): ";
                            int choice; std::cin >> choice;
                            if (choice == 1) {
                                add_weapon(gs->players[i], i,
                                          WEAPONS[drop_idx].name,
                                          WEAPONS[drop_idx].slot_size,
                                          WEAPONS[drop_idx].damage);
                                log_action(gs, "Player picked up dropped weapon!");
                            } else {
                                log_action(gs, "Enemy picked up the weapon!");
                            }
                            pthread_mutex_lock(&gs->mutex);
                        }
                    }
                } else {
                    gs->players[i].stamina = gs->players[i].max_stamina / 2;
                    log_action(gs, "Invalid weapon slot!");
                }

            } else if (action == 3) { // exhaust
                int target = gs->player_action.target;
                if (target < 0 || target >= gs->enemy_count
                    || !gs->enemies[target].alive) target = 0;
                gs->enemies[target].stamina -= 40;
                if (gs->enemies[target].stamina < 0)
                    gs->enemies[target].stamina = 0;
                gs->players[i].stamina = 0;
                snprintf(buf, 128, "P%d EXHAUSTS E%d! SP drained by %d",
                   i+1, target+1, 40);
                log_action(gs, buf);

            } else if (action == 4) { // heal
                int heal = gs->players[i].max_hp / 10;
                gs->players[i].hp += heal;
                if (gs->players[i].hp > gs->players[i].max_hp)
                    gs->players[i].hp = gs->players[i].max_hp;
                gs->players[i].stamina = 0;
                snprintf(buf, 128, "P%d heals for %d! HP:%d", i+1, heal, gs->players[i].hp);
                log_action(gs, buf);

            }else if (action == 6) { // ultimate ability

                pthread_mutex_lock(&gs->artifact_mutex);

                bool solar_free =
                    gs->artifacts[0].in_game &&
                    !gs->artifacts[0].locked;

                bool lunar_free =
                    gs->artifacts[1].in_game &&
                    !gs->artifacts[1].locked;

                if (solar_free && lunar_free) {

                    gs->artifacts[0].locked = true;
                    gs->artifacts[0].owner  = i;
                    gs->artifacts[0].waiting_for = -1;

                    gs->artifacts[1].locked = true;
                    gs->artifacts[1].owner  = i;
                    gs->artifacts[1].waiting_for = -1;

                    pthread_mutex_unlock(&gs->artifact_mutex);

                    gs->players[i].stamina = 0;

                    log_action(gs,
                        "ULTIMATE ABILITY! Enemies frozen 10 sec!");

                    if (gs->asp_pid > 0)
                        kill(gs->asp_pid, SIGSTOP);

                    alarm(10);

                } else {

                    gs->artifacts[0].waiting_for = i;
                    gs->artifacts[1].waiting_for = i;

                    pthread_mutex_unlock(&gs->artifact_mutex);

                    log_action(gs,
                        "Artifacts locked by another entity!");

                    gs->players[i].stamina =
                        gs->players[i].max_stamina / 2;
                    }     
                }

        else if (action == 7) { // swap in
                int slot = gs->player_action.weapon_idx;
                swap_in_weapon(gs->players[i], i, slot);
                gs->players[i].stamina = 0;
                snprintf(buf, 128, "P%d swapped in weapon from storage!", i+1);
                log_action(gs, buf);

            } else { // skip
                gs->players[i].stamina = gs->players[i].max_stamina / 2;
                snprintf(buf, 128, "P%d skips turn.", i+1);
                log_action(gs, buf);
            }

            gs->player_action.ready = false;
            pthread_mutex_unlock(&gs->mutex);
        }
        
// check if all enemies dead — spawn new wave
        bool all_enemies_dead = true;
        for (int i = 0; i < gs->enemy_count; i++)
            if (gs->enemies[i].alive) { all_enemies_dead = false; break; }
        
        if (all_enemies_dead && gs->enemies_killed < 10) {
            gs->enemy_count = (rand() % 8) + 2;
            for (int i = 0; i < gs->enemy_count; i++) {
                gs->enemies[i].alive       = true;
                gs->enemies[i].hp          = 10 + (rand() % 151 + 50);
                gs->enemies[i].max_hp      = gs->enemies[i].hp;
                gs->enemies[i].damage      = 1 + 10;
                gs->enemies[i].speed       = rand() % 15+ 8;
                gs->enemies[i].stamina     = 0;
                gs->enemies[i].max_stamina = 150;
                gs->enemies[i].stunned     = false;
            }
            log_action(gs, "New wave of enemies appeared!");
            sleep(1);
        }

        // check win/lose
        if (gs->enemies_killed >= 10) {
            log_action(gs, "=== YOU WIN! 10 enemies defeated! ===");
            gs->game_over = true;
        }
        bool all_players_dead = true;
        for (int i = 0; i < gs->player_count; i++)
            if (gs->players[i].alive) { all_players_dead = false; break; }
        if (all_players_dead) {
            log_action(gs, "=== GAME OVER! All players dead! ===");
            gs->game_over = true;
        }
    }

    sleep(2);
    pthread_join(deadlock_thread, NULL);
    pthread_join(render_thread, NULL);
    pthread_mutex_destroy(&gs->mutex);
    pthread_mutex_destroy(&gs->artifact_mutex);
    munmap(gs, sizeof(GameState));
    shm_unlink("/chrono_rift");

    return 0;
}