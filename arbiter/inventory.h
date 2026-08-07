#pragma once
#include "../shared.h"
#include <cstring>
#include <iostream>

StoredWeapon long_term_storage[4][20];
int storage_count[4] = {0, 0, 0, 0};

struct WeaponDef {
    const char* name;
    int slot_size;
    int damage;
};

WeaponDef WEAPONS[] = {
    {"Solar Core",    10, 95},
    {"Lunar Blade",   10, 90},
    {"Iron Halberd",   7, 55},
    {"Thunderstaff",   6, 50},
    {"Frostbow",       6, 48},
    {"Obsidian Axe",   5, 45},
    {"Venom Dagger",   4, 30},
    {"Splinter Stick",  2, 12},
};
int WEAPON_COUNT = 8;

int free_slots_at(Entity& player, int pos, int needed) {
    if (pos + needed > 20) return 0;
    for (int i = pos; i < pos + needed; i++)
        if (player.inventory[i].occupied || player.inventory[i].is_part)
            return 0;
    return 1;
}

int find_free_block(Entity& player, int needed) {
    for (int i = 0; i <= 20 - needed; i++)
        if (free_slots_at(player, i, needed))
            return i;
    return -1;
}

void place_weapon(Entity& player, int pos, const char* name,
                  int slot_size, int damage) {
    for (int i = pos; i < pos + slot_size; i++) {
        strcpy(player.inventory[i].name, name);
        player.inventory[i].slot_size = slot_size;
        player.inventory[i].damage    = damage;
        player.inventory[i].occupied  = (i == pos);
        player.inventory[i].is_part   = (i != pos);
    }
    std::cout << "Placed " << name << " at slot " << pos << "\n";
}

void remove_weapon(Entity& player, int pos) {
    int size = player.inventory[pos].slot_size;
    for (int i = pos; i < pos + size && i < 20; i++) {
        player.inventory[i].name[0]   = '\0';
        player.inventory[i].slot_size = 0;
        player.inventory[i].damage    = 0;
        player.inventory[i].occupied  = false;
        player.inventory[i].is_part   = false;
    }
}

void move_to_storage(Entity& player, int pos, int player_id) {
    if (storage_count[player_id] >= 20) return;
    StoredWeapon& sw = long_term_storage[player_id][storage_count[player_id]++];
    strcpy(sw.name,  player.inventory[pos].name);
    sw.slot_size = player.inventory[pos].slot_size;
    sw.damage    = player.inventory[pos].damage;
    sw.valid     = true;
    std::cout << "Moved " << sw.name << " to long term storage.\n";
    remove_weapon(player, pos);
}

void add_weapon(Entity& player, int player_id,
                const char* name, int slot_size, int damage) {
    std::cout << "Adding " << name << " (size " << slot_size
              << ") to Player " << player_id+1 << "...\n";

    int pos = find_free_block(player, slot_size);

    if (pos == -1) {
        std::cout << "Not enough space! Swapping minimum to storage...\n";
        // first try: find ONE weapon large enough to free sufficient space
        for (int i = 0; i < 20 && pos == -1; i++) {
            if (player.inventory[i].occupied &&
                player.inventory[i].slot_size >= slot_size) {
                move_to_storage(player, i, player_id);
                pos = find_free_block(player, slot_size);
            }
        }
        // second try: swap minimum one-by-one until space found
        for (int i = 0; i < 20 && pos == -1; i++) {
            if (player.inventory[i].occupied) {
                move_to_storage(player, i, player_id);
                pos = find_free_block(player, slot_size);
            }
        }
    }

    if (pos != -1)
        place_weapon(player, pos, name, slot_size, damage);
    else
        std::cout << "Could not add weapon — inventory full!\n";
}

void print_inventory(Entity& player, int player_id) {
    std::cout << "\n=== Player " << player_id+1 << " Inventory ===\n";
    for (int i = 0; i < 20; i++) {
        if (player.inventory[i].occupied)
            std::cout << "[" << player.inventory[i].name << "]";
        else if (player.inventory[i].is_part)
            std::cout << "[...]";
        else
            std::cout << "[ ]";
    }
    std::cout << "\nLong term storage (" << storage_count[player_id] << "):\n";
    for (int i = 0; i < storage_count[player_id]; i++)
        if (long_term_storage[player_id][i].valid)
            std::cout << "  - " << long_term_storage[player_id][i].name
                      << " (dmg:" << long_term_storage[player_id][i].damage << ")\n";
}
void swap_in_weapon(Entity& player, int player_id, int storage_slot) {
    if (storage_slot < 0 || storage_slot >= storage_count[player_id]) {
        std::cout << "Invalid storage slot!\n";
        return;
    }
    StoredWeapon& sw = long_term_storage[player_id][storage_slot];
    if (!sw.valid) {
        std::cout << "Nothing in that storage slot!\n";
        return;
    }
    char name[32]; int sz = sw.slot_size; int dmg = sw.damage;
    strcpy(name, sw.name);
    sw.valid = false;
    for (int i = storage_slot; i < storage_count[player_id]-1; i++)
        long_term_storage[player_id][i] = long_term_storage[player_id][i+1];
    storage_count[player_id]--;
    add_weapon(player, player_id, name, sz, dmg);
    std::cout << "Swapped in " << name << " from storage!\n";
}
