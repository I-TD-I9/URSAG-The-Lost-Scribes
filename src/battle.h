#pragma once

#include <SDL3/SDL.h>
#include <vector>
#include "unit.h"
#include "hud.h"

// AP cost to move one tile
const int ap_per_tile {50};

// AP cost to attack
const int attack_ap_cost {25};

// Damage an attack deals
const int attack_damage {30};

// AP cost to use an item
const int item_ap_cost {25};

// SP an SP Tonic restores
const int tonic_sp {50};

// Pause before each enemy acts so player can follow action
const float enemy_action_seconds {0.6f};

// Order
enum BattleMode {
    MODE_MENU,          // choosing from the battle menu
    MODE_MOVE,          // planning a move
    MODE_ATTACK,        // aiming an attack
    MODE_SPELL_MENU,    // choosing from Spells list
    MODE_SPELL_AIM,     // sliding a spell along row
    MODE_ITEM_MENU,     // choosing from the Items list
    MODE_ENEMY_TURN,    // enemy turn
    MODE_VICTORY,       // all enemies defeated
    MODE_DEFEAT         // the hero is defeated
};


// Wind-up spells (land at the start of caster's next turn()
struct PendingSpell {
    int caster {0};             // index in units of the unit that cast it
    Side side {SIDE_ENEMY};     // grid it lands on
    std::vector<Tile> tiles;    // danger tiles, fixed when it was cast
    int power {0};
    bool heals {false};
};


// Everything about the battle
struct Battle {
    std::vector<Unit> units;                // every unit
    int selected_option {MENU_ATTACK};      // highlighted battle menu option
    bool finished {false};                  // true once the battle is over

    BattleMode mode {MODE_MENU};            // what the player is doing
    int ghost_row {0};                      // where a planned move ends
    int ghost_column {0};
    int target_row {0};                     // the tile attack is aimed at
    int target_column {0};
    int selected_spell {0};                 // highlighted spell in the Spells list
    int spell_column {0};                   // where the spell's anchor is

    int round {1};                          // goes up each time hero turn starts
    float enemy_turn_timer {0.0f};          // seconds until the next enemy acts
    int next_enemy {1};                     // index in units of the enemy that acts next

    std::vector<PendingSpell> pending_spells;   // wind-up spells waiting to land

    int hero_tonics {2};                    // SP Tonics hero is carrying
};


Battle start_battle ();
void handle_key (Battle &battle, SDL_Keycode key);
void update_battle (Battle &battle, float delta_seconds);
void draw_battle (SDL_Renderer *renderer, const Battle &battle);
