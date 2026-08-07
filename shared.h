#pragma once
#include <pthread.h>

struct Weapon {
    char name[32];
    int  slot_size;
    int  damage;
    bool occupied;
    bool is_part;
};

struct StoredWeapon {
    char name[32];
    int  slot_size;
    int  damage;
    bool valid;
};

struct Entity {
    int  hp;
    int  max_hp;
    int  stamina;
    int  max_stamina;
    int  speed;
    int  damage;
    bool alive;
    bool stunned;
    Weapon inventory[20];
};

struct Artifact {
    char name[32];
    bool in_game;
    bool locked;
    int  owner;
    int  waiting_for;
};

struct Action {
    int  type;
    int  source;
    int  target;
    int  weapon_idx;
    bool ready;
};

struct GameState {
    Entity   players[4];
    Entity   enemies[9];
    int      player_count;
    int      enemy_count;
    int      enemies_killed;
    int      active_player;
    int      active_enemy;
    bool     awaiting_input;
    bool     awaiting_enemy_input;
    Action   player_action;
    Action   enemy_actions[9];
    Artifact artifacts[3];
    pthread_mutex_t mutex;
    pthread_mutex_t artifact_mutex;
    bool     game_over;
    bool     asp_paused;
    pid_t    hip_pid;
    pid_t    asp_pid;
    pid_t    arbiter_pid;
    char action_log[5][128];  // last 5 actions
    int  log_count;
};