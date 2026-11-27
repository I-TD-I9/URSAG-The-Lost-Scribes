#include "battle.h"
#include <cstdlib>

// Sets up a new battle with the hero and two enemies on random tiles
Battle start_battle () {
    Battle battle;

    spawn_unit(battle.units, SIDE_HERO, 400, 150, 200);     // Hero
    spawn_unit(battle.units, SIDE_ENEMY, 250, 150, 120);    // Enemy 1
    spawn_unit(battle.units, SIDE_ENEMY, 150, 150, 120);    // Enemy 2

    battle.units[0].spells = hero_spells();
    

    return battle;
}


// Number of steps between two tiles on the same grid
int grid_distance (int row_a, int column_a, int row_b, int column_b) {
    return std::abs(row_a - row_b) + std::abs(column_a - column_b);
}


// AP the planned move will cost, counted from where the hero stands now
int move_cost (const Battle &battle) {
    const Unit &hero = battle.units[0];

    return grid_distance(hero.row, hero.column, battle.ghost_row, battle.ghost_column) * ap_per_tile;
}


// Checks whether hero's ghost may move onto tile
bool can_ghost_move_to (const Battle &battle, int row, int column) {
    const Unit &hero = battle.units[0];

    // Must stay on hero's own grid
    if (!is_on_grid(row, column)) {
        return false;
    }

    // Can't end on another unit
    bool is_hero_tile = (row == hero.row && column == hero.column);
    if (!is_hero_tile && is_tile_taken(battle.units, SIDE_HERO, row, column)) {
        return false;
    }

    // Must be able to afford it
    int cost = grid_distance(hero.row, hero.column, row, column) * ap_per_tile;
    return cost <= hero.ap;
}


// Damages unit on a tile (HP never goes below 0)
void damage_tile (Battle &battle, Side side, int row, int column, int damage) {
    for (Unit &unit : battle.units) {
        if (is_alive(unit) && unit.side == side && unit.row == row && unit.column == column) {
            unit.hp = unit.hp - damage;

            if (unit.hp < 0) {
                unit.hp = 0;
            }
        }
    }
}


// Restores HP to a unit on one tile (HP never goes above max)
void heal_tile (Battle &battle, Side side, int row, int column, int amount) {
    for (Unit &unit : battle.units) {
        if (is_alive(unit) && unit.side == side && unit.row == row && unit.column == column) {
            unit.hp = unit.hp + amount;

            if (unit.hp > unit.max_hp) {
                unit.hp = unit.max_hp;
            }
        }
    }
}


// Hits/heals every tile in a list
void affect_tiles (Battle &battle, Side side, const std::vector<Tile> &tiles, int power, bool heals) {
    for (const Tile &tile : tiles) {
        if (heals) {
            heal_tile(battle, side, tile.row, tile.column, power);
        }
        else {
            damage_tile(battle, side, tile.row, tile.column, power);
        }
    }
}

// Lands every wind-up spell cast (spells whose caster is defeated fizzles) 
void land_spells (Battle &battle, Side caster_side) {
    std::vector<PendingSpell> still_waiting;

    for (const PendingSpell &pending : battle.pending_spells) {
        const Unit &caster = battle.units[pending.caster];

        if (caster.side != caster_side) {
            still_waiting.push_back(pending);
        }
        else if (is_alive(caster)) {
            affect_tiles(battle, pending.side, pending.tiles, pending.power, pending.heals);
        }
    }

    battle.pending_spells = still_waiting;
}


// Checks whether every enemy has been defeated
bool all_enemies_defeated (const Battle &battle) {
    for (const Unit &unit : battle.units) {
        if (unit.side == SIDE_ENEMY && is_alive(unit)) {
            return false;
        }
    }

    return true;
}


// Moves next_enemy past enemies that been defeated
void skip_defeated_enemies (Battle &battle) {
    int unit_count = battle.units.size();

    while (battle.next_enemy < unit_count && !is_alive(battle.units[battle.next_enemy])) {
        battle.next_enemy = battle.next_enemy + 1;
    }
}


// Checks whether enemy is waiting to act this turn
bool enemy_waiting (const Battle &battle) {
    int unit_count = battle.units.size();

    return battle.next_enemy < unit_count;
}


// Lets one enemy act
void enemy_act (Battle &battle, Unit &enemy) {
    const Unit &hero = battle.units[0];

    if (enemy.ap >= attack_ap_cost) {
        enemy.ap = enemy.ap - attack_ap_cost;
        damage_tile(battle, SIDE_HERO, hero.row, hero.column, attack_damage);
    }
}


// Ends hero turn and hands it to the enemies
void end_hero_turn (Battle &battle) {
    battle.mode = MODE_ENEMY_TURN;

    // Enemy wind-up spells from last turn land first
    land_spells(battle, SIDE_ENEMY);

    // Enemy's AP refills at the start of their turn
    for (Unit &unit : battle.units) {
        if (unit.side == SIDE_ENEMY) {
            unit.ap = unit.max_ap;
        }
    }

    // Enemies act one at a time
    battle.next_enemy = 1;
    skip_defeated_enemies(battle);
    battle.enemy_turn_timer = enemy_action_seconds;
}

// Starts hero next turn: a new round, full AP, and the menu back on attack
void start_hero_turn (Battle &battle) {
    // Hero's wind-up spell from last turn lands first
    land_spells(battle, SIDE_HERO);

    Unit &hero = battle.units[0];
    hero.ap = hero.max_ap;

    battle.round = battle.round + 1;
    battle.selected_option = MENU_ATTACK;
    battle.mode = MODE_MENU;
}


// Reacts to key press while battle menu is open
void handle_menu_key (Battle &battle, SDL_Keycode key) {
    if (key == SDLK_UP) {
        battle.selected_option = battle.selected_option - 1;
        if (battle.selected_option < 0) {
            battle.selected_option = MENU_OPTION_COUNT - 1;
        }
    }

    // Move the selection down, wrapping around to the top
    else if (key == SDLK_DOWN) {
        battle.selected_option = battle.selected_option + 1;
        if (battle.selected_option >= MENU_OPTION_COUNT) {
            battle.selected_option = 0;
        }
    }

    // Choose highlighted option
    else if (key == SDLK_RETURN) {
                    if (battle.selected_option == MENU_ATTACK) {
            const Unit &hero = battle.units[0];

            if (hero.ap >= attack_ap_cost) {
                battle.target_row = hero.row;
                battle.target_column = 0;

                for (const Unit &unit : battle.units) {
                    if (unit.side == SIDE_ENEMY && is_alive(unit)) {
                        battle.target_row = unit.row;
                        battle.target_column = unit.column;
                        break;
                    }
                }

                battle.mode = MODE_ATTACK;
            }
        }
        else if (battle.selected_option == MENU_MOVE) {
            battle.ghost_row = battle.units[0].row;
            battle.ghost_column = battle.units[0].column;
            battle.mode = MODE_MOVE;
        }
        else if (battle.selected_option == MENU_SPELLS) {

            // Opens Spells list
            battle.selected_spell = 0;
            battle.mode = MODE_SPELL_MENU;
        }
        else if (battle.selected_option == MENU_ITEMS) {

            // Opens Items list
            battle.mode = MODE_ITEM_MENU;
        }
        else if (battle.selected_option == MENU_PASS) {
            
            // End turn without doing anything
            end_hero_turn(battle);
        }
        else if (battle.selected_option == MENU_FLEE) {
            battle.finished = true;
        }
    }
}


// Reacts to a key press while the player is planning a move
void handle_move_key (Battle &battle, SDL_Keycode key) {
    int row = battle.ghost_row;
    int column = battle.ghost_column;

    // Hero grid counts columns from the center line, which is on its right,
    // so Right means a lower column number and Left a higher one
    if (key == SDLK_UP) {
        row = row - 1;
    }
    else if (key == SDLK_DOWN) {
        row = row + 1;
    }
    else if (key == SDLK_LEFT) {
        column = column + 1;
    }
    else if (key == SDLK_RIGHT) {
        column = column - 1;
    }
    else if (key == SDLK_RETURN) {

        // Lock in the move. Pay first: the cost is measured from the hero's current tile
        Unit &hero = battle.units[0];
        hero.ap = hero.ap - move_cost(battle);
        hero.row = battle.ghost_row;
        hero.column = battle.ghost_column;

        battle.mode = MODE_MENU;

        // Running out of AP ends the turn
        if (hero.ap <= 0) {
            end_hero_turn(battle);
        }
        return;
    }
    else if (key == SDLK_ESCAPE) {

        // Cancel (go back to menu)
        battle.mode = MODE_MENU;
        return;
    }

    if (can_ghost_move_to(battle, row, column)) {
        battle.ghost_row = row;
        battle.ghost_column = column;
    }
}


// Reacts to key press while the player is aiming an attack
void handle_attack_key (Battle &battle, SDL_Keycode key) {
    int row = battle.target_row;
    int column = battle.target_column;

    // The enemy grid counts columns from center line
    if (key == SDLK_UP) {
        row = row - 1;
    }
    else if (key == SDLK_DOWN) {
        row = row + 1;
    }
    else if (key == SDLK_LEFT) {
        column = column - 1;
    }
    else if (key == SDLK_RIGHT) {
        column = column + 1;
    }
    else if (key == SDLK_RETURN) {
        damage_tile(battle, SIDE_ENEMY, battle.target_row, battle.target_column, attack_damage);

        Unit &hero = battle.units[0];
        hero.ap = hero.ap - attack_ap_cost;
        end_hero_turn(battle);
        return;
    }
    else if (key == SDLK_ESCAPE) {
        battle.mode = MODE_MENU;
        return;
    }

    if (is_on_grid(row, column)) {
        battle.target_row = row;
        battle.target_column = column;
    }
}


// Reacts to key press once the battle is won/lost
void handle_end_key (Battle &battle, SDL_Keycode key) {
    if (key == SDLK_RETURN) {
        battle = start_battle();
    }
    else if (key == SDLK_ESCAPE) {
        battle.finished = true;
    }
}

// The grid a spell lands on
Side spell_target_side (const Unit &caster, const Spell &spell) {
    if (spell.heals) {
        return caster.side;
    }
    if (caster.side == SIDE_HERO) {
        return SIDE_ENEMY;
    }
    return SIDE_HERO;
}


// Casts spell right away that hits/heals every tile it covers
void cast_spell_now (Battle &battle, Unit &caster, const Spell &spell, int anchor_column) {
    caster.sp = caster.sp - spell.sp_cost;

    Side side = spell_target_side(caster, spell);
    affect_tiles(battle, side, spell_tiles(spell, caster.row, anchor_column), spell.power, spell.heals);
}


// Wind-up spells pays its SP and marks its danger tiles
void start_wind_up (Battle &battle, int caster_index, const Spell &spell, int anchor_column) {
    Unit &caster = battle.units[caster_index];
    caster.sp = caster.sp - spell.sp_cost;

    PendingSpell pending;
    pending.caster = caster_index;
    pending.side = spell_target_side(caster, spell);
    pending.tiles = spell_tiles(spell, caster.row, anchor_column);
    pending.power = spell.power;
    pending.heals = spell.heals;

    battle.pending_spells.push_back(pending);
}


// Reacts to a key press while spells list is open
void handle_spell_menu_key (Battle &battle, SDL_Keycode key) {
    int spell_count = battle.units[0].spells.size();

    if (key == SDLK_UP) {
        battle.selected_spell = battle.selected_spell - 1;
        if (battle.selected_spell < 0) {
            battle.selected_spell = spell_count - 1;
        }
    }
    else if (key == SDLK_DOWN) {
        battle.selected_spell = battle.selected_spell + 1;
        if (battle.selected_spell >= spell_count) {
            battle.selected_spell = 0;
        }
    }
    else if (key == SDLK_RETURN) {
        const Unit &hero = battle.units[0];
        const Spell &spell = hero.spells[battle.selected_spell];

        if (hero.sp >= spell.sp_cost) {
            // Healing starts on hero's grid, everything else at enemy grid
            if (spell.heals) {
                battle.spell_column = hero.column;
            }
            else {
                battle.spell_column = 0;
            }
            battle.mode = MODE_SPELL_AIM;
        }
    }
    // Back to the battle menu
    else if (key == SDLK_ESCAPE) {
        battle.mode = MODE_MENU;
    }
}


// Reacts to a key press while player is aiming a spell
void handle_spell_aim_key (Battle &battle, SDL_Keycode key) {
    const Unit &hero = battle.units[0];
    const Spell &spell = hero.spells[battle.selected_spell];
    Side side = spell_target_side(hero, spell);

    int column = battle.spell_column;

    // Columns run in opposite directions on the two grids
    if (key == SDLK_RIGHT) {
        if (side == SIDE_ENEMY) {
            column = column + 1;
        }
        else {
            column = column - 1;
        }
    }
    else if (key == SDLK_LEFT) {
        if (side == SIDE_ENEMY) {
            column = column - 1;
        }
        else {
            column = column + 1;
        }
    }
        else if (key == SDLK_RETURN) {
        if (spell.speed == SPEED_INSTANT) {
            cast_spell_now(battle, battle.units[0], spell, battle.spell_column);
        }
        else {
            start_wind_up(battle, 0, spell, battle.spell_column);
        }
        end_hero_turn(battle);
        return;
    }
    else if (key == SDLK_ESCAPE) {
        battle.mode = MODE_SPELL_MENU;
        return;
    }

    if (is_on_grid(hero.row, column)) {
        battle.spell_column = column;
    }
}


// SP a tonic would restore
int tonic_gain (const Battle &battle) {
    const Unit &hero = battle.units[0];
    int gain = tonic_sp;

    if (hero.sp + gain > hero.max_sp) {
        gain = hero.max_sp - hero.sp;
    }

    return gain;
}


// Checks whether hero has a tonic, can afford cost, and isn't already at full SP
bool can_use_tonic (const Battle &battle) {
    const Unit &hero = battle.units[0];

    return battle.hero_tonics > 0 && hero.ap >= item_ap_cost && tonic_gain(battle) > 0;
}


// Reacts to a key press while Items list is open
void handle_item_menu_key (Battle &battle, SDL_Keycode key) {
    if (key == SDLK_RETURN) {
        if (can_use_tonic(battle)) {
            Unit &hero = battle.units[0];
            int gain = tonic_gain(battle);

            hero.sp = hero.sp + gain;
            hero.ap = hero.ap - item_ap_cost;
            battle.hero_tonics = battle.hero_tonics - 1;

            // Using an item ends the turn
            end_hero_turn(battle);
        }
    }
    // Back to battle menu
    else if (key == SDLK_ESCAPE) {
        battle.mode = MODE_MENU;
    }
}


// Reacts to one key press during battle
void handle_key (Battle &battle, SDL_Keycode key) {
    if (battle.mode == MODE_MENU) {
        handle_menu_key(battle, key);
    }
    else if (battle.mode == MODE_MOVE) {
        handle_move_key(battle, key);
    }
    else if (battle.mode == MODE_ATTACK) {
        handle_attack_key(battle, key);
    }
    else if (battle.mode == MODE_SPELL_MENU) {
        handle_spell_menu_key(battle, key);
    }
    else if (battle.mode == MODE_SPELL_AIM) {
        handle_spell_aim_key(battle, key);
    }
    else if (battle.mode == MODE_ITEM_MENU) {
        handle_item_menu_key(battle, key);
    }
    else if (battle.mode == MODE_VICTORY || battle.mode == MODE_DEFEAT) {
        handle_end_key(battle, key);
    }
}


// Moves battle forward in time once every frame
void update_battle (Battle &battle, float delta_seconds) {
    if (battle.mode == MODE_VICTORY || battle.mode == MODE_DEFEAT) {
        return;
    }

    // Check every frame whether one side has been wiped out
    if (!is_alive(battle.units[0])) {
        battle.mode = MODE_DEFEAT;
        return;
    }

    if (all_enemies_defeated(battle)) {
        battle.mode = MODE_VICTORY;
        return;
    }

    if (battle.mode == MODE_ENEMY_TURN) {
        battle.enemy_turn_timer = battle.enemy_turn_timer - delta_seconds;

        if (battle.enemy_turn_timer <= 0.0f) {
            if (enemy_waiting(battle)) {
                // Enemy acts then the next one gets a turn after pause
                enemy_act(battle, battle.units[battle.next_enemy]);

                battle.next_enemy = battle.next_enemy + 1;
                skip_defeated_enemies(battle);
                battle.enemy_turn_timer = enemy_action_seconds;
            }
            else {
                // All enemies acted
                start_hero_turn(battle);
            }
        }
    }
}


// Draws the board, the units and the HUD
void draw_battle (SDL_Renderer *renderer, const Battle &battle) {
    draw_board(renderer);

    // Danger tiles for wind-up spells
    for (const PendingSpell &pending : battle.pending_spells) {
        SDL_Color color {240, 70, 60, 90};
        if (battle.units[pending.caster].side == SIDE_HERO) {
            color = SDL_Color {80, 160, 255, 80};
        }
        if (pending.heals) {
            color = SDL_Color {90, 220, 120, 90};
        }

        for (const Tile &tile : pending.tiles) {
            draw_tile_tint(renderer, pending.side, tile.row, tile.column, color);
        }
    }

    // Tint tiles a spell covers
    if (battle.mode == MODE_SPELL_AIM) {
        const Unit &hero = battle.units[0];
        const Spell &spell = hero.spells[battle.selected_spell];
        Side side = spell_target_side(hero, spell);

        // Healing green, everything else orange
        SDL_Color color {255, 150, 60, 90};
        if (spell.heals) {
            color = SDL_Color {90, 220, 120, 90};
        }

        for (const Tile &tile : spell_tiles(spell, hero.row, battle.spell_column)) {
            draw_tile_tint(renderer, side, tile.row, tile.column, color);
        }
    }

    for (const Unit &unit : battle.units) {
        if (is_alive(unit)) {
            draw_unit(renderer, unit);
            draw_hp_bar(renderer, unit);
        }
    }

    // Outline enemy's turn
    if (battle.mode == MODE_ENEMY_TURN && enemy_waiting(battle)) {
        const Unit &enemy = battle.units[battle.next_enemy];
        draw_tile_outline(renderer, enemy.side, enemy.row, enemy.column, SDL_Color {240, 90, 80, 255});
    }

    int planned_cost = 0;
    int planned_sp = 0;

    if (battle.mode == MODE_MENU) {
        draw_hint(renderer, "Up/Down: choose   Enter: select");
    }
    else if (battle.mode == MODE_MOVE) {
        Unit ghost = battle.units[0];       // Shows where hero would end up
        ghost.row = battle.ghost_row;
        ghost.column = battle.ghost_column;
        draw_ghost(renderer, ghost);

        planned_cost = move_cost(battle);
        draw_hint(renderer, "Arrows: plan move   Enter: confirm   Esc: cancel");
    }
    else if (battle.mode == MODE_SPELL_AIM) {
        const Unit &hero = battle.units[0];
        const Spell &spell = hero.spells[battle.selected_spell];

        // Outline anchor
        draw_tile_outline(renderer, spell_target_side(hero, spell), hero.row, battle.spell_column, SDL_Color {255, 220, 100, 255});

        planned_sp = -spell.sp_cost;
        draw_hint(renderer, spell.name + ":  Left/Right: aim   Enter: cast   Esc: back");
    }
    else if (battle.mode == MODE_SPELL_MENU) {
        const Unit &hero = battle.units[0];
        draw_spell_menu(renderer, hero.spells, battle.selected_spell, hero.sp);
        draw_hint(renderer, "Enter: select   Esc: back");
    }
    else if (battle.mode == MODE_ITEM_MENU) {
        draw_item_menu(renderer, battle.hero_tonics, can_use_tonic(battle));

        if (can_use_tonic(battle)) {
            planned_cost = item_ap_cost;
            planned_sp = tonic_gain(battle);
        }
        draw_hint(renderer, "Enter: use   Esc: back");
    }
    else if (battle.mode == MODE_ATTACK) {
        draw_tile_outline(renderer, SIDE_ENEMY, battle.target_row, battle.target_column, SDL_Color {255, 220, 100, 255});

        planned_cost = attack_ap_cost;
        draw_hint(renderer, "Arrows: aim   Enter: attack   Esc: cancel");
    }

    bool menu_locked = (battle.mode == MODE_ENEMY_TURN || battle.mode == MODE_VICTORY || battle.mode == MODE_DEFEAT);

    int highlighted_option = battle.selected_option;

    if (menu_locked) {
        highlighted_option = -1;
    }

    draw_round(renderer, battle.round);
    draw_menu(renderer, highlighted_option);
    draw_hero_stats(renderer, battle.units[0], planned_cost, planned_sp);

    if (battle.mode == MODE_ENEMY_TURN) {
        draw_banner(renderer, "ENEMY TURN");
    }
    else if (battle.mode == MODE_VICTORY) {
        draw_banner(renderer, "VICTORY");
        draw_hint(renderer, "Enter: new battle   Esc: quit");
    }
    else if (battle.mode == MODE_DEFEAT) {
        draw_banner(renderer, "DEFEAT");
        draw_hint(renderer, "Enter: new battle   Esc: quit");
    }
}
