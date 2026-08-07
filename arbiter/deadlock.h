#pragma once
#include "../shared.h"
#include <iostream>

int detect_deadlock(GameState* gs) {
    // for each pair of locked artifacts
    for (int a = 0; a < 3; a++) {
        if (!gs->artifacts[a].in_game || !gs->artifacts[a].locked) continue;
        int holder_a = gs->artifacts[a].owner;
        if (holder_a < 0) continue;

        for (int b = 0; b < 3; b++) {
            if (a == b) continue;
            if (!gs->artifacts[b].in_game || !gs->artifacts[b].locked) continue;
            int holder_b = gs->artifacts[b].owner;
            if (holder_b < 0) continue;
            if (holder_a == holder_b) continue;

            // true circular wait:
            // holder_a holds artifact[a] AND is waiting for artifact[b]
            // holder_b holds artifact[b] AND is waiting for artifact[a]
            bool a_wants_b = (gs->artifacts[b].waiting_for == holder_a);
            bool b_wants_a = (gs->artifacts[a].waiting_for == holder_b);

            if (a_wants_b && b_wants_a) {
                std::cout << "[DEADLOCK] Entity " << holder_a
                          << " holds " << gs->artifacts[a].name
                          << " waiting for " << gs->artifacts[b].name
                          << " and Entity " << holder_b
                          << " holds " << gs->artifacts[b].name
                          << " waiting for " << gs->artifacts[a].name << "\n";
                return holder_a;
            }
        }
    }
    return -1;
}

void resolve_deadlock(GameState* gs, int entity_id) {
    pthread_mutex_lock(&gs->artifact_mutex);
    for (int i = 0; i < 3; i++) {
        if (gs->artifacts[i].owner == entity_id) {
            std::cout << "[DEADLOCK RESOLVED] Releasing "
                      << gs->artifacts[i].name << "\n";
            gs->artifacts[i].locked     = false;
            gs->artifacts[i].owner      = -1;
            gs->artifacts[i].waiting_for = -1;
        }
    }
    pthread_mutex_unlock(&gs->artifact_mutex);
}

void* deadlock_detector(void* arg) {
    GameState* gs = (GameState*) arg;
    while (!gs->game_over) {
        sleep(1);
        pthread_mutex_lock(&gs->artifact_mutex);
        int victim = detect_deadlock(gs);
        pthread_mutex_unlock(&gs->artifact_mutex);
        if (victim >= 0)
            resolve_deadlock(gs, victim);
    }
    return NULL;
}