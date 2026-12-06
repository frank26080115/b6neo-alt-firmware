/* Host regression checks for the Anarch B6neo engine options. */

#include "../b6neo_game_config.h"

static unsigned fire_blocked;
#define SFG_AUTO_FIRE_ALLOWED() (!fire_blocked)
#include "../game.h"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

static SFG_Level fixture = {
    .tileDictionary = {SFG_TD(0, 31, 0, 0), SFG_TD(20, 0, 0, 0)},
    .playerStart = {3, 3, 0},
};
static unsigned save_calls;
static unsigned out_of_bounds_pixels;

static int check_menu(void);
static int check_targeting(void);
static int check_barrel_shot(void);
static int check_health_and_ammo(void);
static int check_door_interaction(void);
static void use_test_level(void);

int main(void)
{
    int error = check_menu();
    if (error != 0)
        return error;
    error = check_targeting();
    if (error != 0)
        return error;
    error = check_barrel_shot();
    if (error != 0)
        return error;
    error = check_door_interaction();
    return error != 0 ? error : check_health_and_ammo();
}

static int check_menu(void)
{
    SFG_init();
    CHECK(SFG_game.saved == SFG_CANT_SAVE);
    CHECK((SFG_game.save[0] & 0x0f) == SFG_NUMBER_OF_LEVELS - 1);
    CHECK(SFG_getMenuItem(0) == SFG_MENU_ITEM_PLAY);
    CHECK(SFG_getMenuItem(1) == SFG_MENU_ITEM_EXIT);

    SFG_setGameState(SFG_GAME_STATE_MENU);
    SFG_game.keyStates[SFG_KEY_B] = 1;
    SFG_gameStepMenu();
    CHECK(SFG_game.state == SFG_GAME_STATE_LEVEL_SELECT);
    SFG_draw();
    CHECK(out_of_bounds_pixels == 0);
    SFG_game.keyStates[SFG_KEY_B] = 0;
    SFG_game.keyStates[SFG_KEY_DOWN] = 1;
    for (unsigned i = 1; i < SFG_NUMBER_OF_LEVELS; ++i)
    {
        SFG_gameStepLevelSelect();
        CHECK(SFG_game.selectedLevel == i);
    }
    SFG_gameStepLevelSelect();
    CHECK(SFG_game.selectedLevel == SFG_NUMBER_OF_LEVELS - 1);
    SFG_game.keyStates[SFG_KEY_DOWN] = 0;
    SFG_game.keyStates[SFG_KEY_B] = 1;
    SFG_gameStepLevelSelect();
    CHECK(SFG_game.state == SFG_GAME_STATE_MENU);
    SFG_gameStepMenu();
    SFG_game.keyStates[SFG_KEY_B] = 0;
    SFG_game.keyStates[SFG_KEY_A] = 1;
    SFG_gameStepLevelSelect();
    CHECK(SFG_currentLevel.levelNumber == SFG_NUMBER_OF_LEVELS - 1);
    CHECK(SFG_game.state == SFG_GAME_STATE_LEVEL_START);

    SFG_setGameState(SFG_GAME_STATE_MENU);
    unsigned exit_index = 0;
    while (SFG_getMenuItem(exit_index) != SFG_MENU_ITEM_EXIT)
    {
        CHECK(SFG_getMenuItem(exit_index) != SFG_MENU_ITEM_NONE);
        ++exit_index;
    }
    SFG_game.selectedMenuItem = exit_index;
    SFG_gameStepMenu();
    CHECK(SFG_game.state == SFG_GAME_STATE_MENU && SFG_game.continues);
    CHECK(SFG_currentLevel.levelPointer == 0 && SFG_game.selectedMenuItem == 0);
    SFG_draw();
    CHECK(out_of_bounds_pixels == 0);
    CHECK(save_calls == 0);
    return 0;
}

static int check_targeting(void)
{
    use_test_level();
    SFG_player.camera.position.y = SFG_MONSTER_COORD_TO_RCL_UNITS(13);
    SFG_currentLevel.monsterRecordCount = 2;
    SFG_MonsterRecord *far = &SFG_currentLevel.monsterRecords[0];
    SFG_MonsterRecord *near = &SFG_currentLevel.monsterRecords[1];
    *far = (SFG_MonsterRecord){SFG_MONSTER_STATE_IDLE, {32, 13}, 100};
    *near = (SFG_MonsterRecord){SFG_MONSTER_STATE_IDLE, {24, 13}, 100};

    SFG_player.weapon = SFG_WEAPON_MACHINE_GUN;
    RCL_Unit slope;
    CHECK(SFG_autoFireTarget(1, &slope) == 1);
    near->health = 0;
    CHECK(SFG_autoFireTarget(1, &slope) == 0);
    far->coords[1] = 20;
    CHECK(SFG_autoFireTarget(1, &slope) == -1);
    far->coords[1] = 13;
    fixture.mapArray[3 * SFG_MAP_SIZE + 5] = 1;
    CHECK(SFG_autoFireTarget(1, &slope) == -1);
    fixture.mapArray[3 * SFG_MAP_SIZE + 5] = 0;
    SFG_player.weapon = SFG_WEAPON_KNIFE;
    CHECK(SFG_autoFireTarget(1, &slope) == -1);
    far->coords[0] = 16;
    CHECK(SFG_autoFireTarget(1, &slope) == 0);

    SFG_player.weapon = SFG_WEAPON_MACHINE_GUN;
    SFG_player.ammo[SFG_AMMO_BULLETS] = 4;
    SFG_game.frame = 1;
    SFG_currentLevel.frameStart = 0;
    SFG_setGameState(SFG_GAME_STATE_PLAYING);
    SFG_game.stateTime = 500;
    fire_blocked = 1;
    SFG_gameStepPlaying();
    CHECK(SFG_currentLevel.projectileRecordCount == 0);
    fire_blocked = 0;
    SFG_gameStepPlaying();
    CHECK(SFG_currentLevel.projectileRecordCount == 1);
    return 0;
}

static int check_barrel_shot(void)
{
    use_test_level();
    SFG_player.weapon = SFG_WEAPON_MACHINE_GUN;
    SFG_player.ammo[SFG_AMMO_BULLETS] = 4;
    SFG_player.camera.position.y = SFG_ELEMENT_COORD_TO_RCL_UNITS(3);
    SFG_setGameState(SFG_GAME_STATE_PLAYING);
    SFG_game.stateTime = 500;
    fixture.elements[0] = (SFG_LevelElement){SFG_LEVEL_ELEMENT_BARREL, {6, 3}};
    SFG_currentLevel.itemRecords[0] = SFG_ITEM_RECORD_ACTIVE_MASK;
    SFG_currentLevel.itemRecordCount = 1;
    SFG_gameStepPlaying();
    CHECK(SFG_currentLevel.projectileRecordCount == 0);

    SFG_game.keyStates[SFG_KEY_SHOOT_BARREL] = 1;
    fixture.mapArray[3 * SFG_MAP_SIZE + 5] = 1;
    SFG_gameStepPlaying();
    CHECK(SFG_currentLevel.projectileRecordCount == 0);
    fixture.mapArray[3 * SFG_MAP_SIZE + 5] = 0;
    fixture.elements[0].coords[1] = 5;
    SFG_gameStepPlaying();
    CHECK(SFG_currentLevel.projectileRecordCount == 0);
    fixture.elements[0].coords[1] = 3;
    fixture.elements[0].coords[0] = 22;
    SFG_gameStepPlaying();
    CHECK(SFG_currentLevel.projectileRecordCount == 0);
    fixture.elements[0].coords[0] = 6;
    /* Real level setup marks barrels as solid tiles for player movement. */
    SFG_setItemCollisionMapBit(6,3,1);
    SFG_gameStepPlaying();
    CHECK(SFG_currentLevel.projectileRecordCount == 1 && SFG_player.weaponCooldownFrames != 0);
    for (unsigned frame = 0; frame < 30 && SFG_currentLevel.itemRecordCount != 0; ++frame)
    {
        ++SFG_game.frame;
        SFG_updateLevel();
    }
    CHECK(SFG_currentLevel.itemRecordCount == 0);
    return 0;
}

static int check_health_and_ammo(void)
{
    use_test_level();
    SFG_setGameState(SFG_GAME_STATE_PLAYING);
    SFG_game.stateTime = 500;
    const uint8_t health = SFG_player.health;
    SFG_playerChangeHealth(-1);
#if SFG_INFINITE_HEALTH
    CHECK(SFG_player.health == health);
#else
    CHECK(SFG_player.health < health);
#endif
#if SFG_INFINITE_AMMO
    CHECK(SFG_player.ammo[SFG_AMMO_BULLETS] != 0 && SFG_player.weapon == SFG_WEAPON_MACHINE_GUN);
#else
    CHECK(SFG_player.ammo[SFG_AMMO_BULLETS] == 0 && SFG_player.weapon == SFG_WEAPON_KNIFE);
#endif
    SFG_player.weapon = SFG_WEAPON_MACHINE_GUN;
    SFG_player.ammo[SFG_AMMO_BULLETS] = 4;
    const uint8_t bullets = SFG_player.ammo[SFG_AMMO_BULLETS];
    SFG_game.keyStates[SFG_KEY_A] = 1;
    SFG_gameStepPlaying();
    CHECK(SFG_currentLevel.projectileRecordCount == 1);
    CHECK(SFG_player.weaponCooldownFrames != 0);
    CHECK(SFG_player.ammo[SFG_AMMO_BULLETS] ==
          bullets - (SFG_INFINITE_AMMO ? 0 : SFG_GET_WEAPON_PROJECTILE_COUNT(SFG_WEAPON_MACHINE_GUN)));

    SFG_game.keyStates[SFG_KEY_A] = 0;
    SFG_game.keyStates[SFG_KEY_NEXT_WEAPON] = 1;
    SFG_gameStepPlaying();
    CHECK(SFG_player.weapon == SFG_WEAPON_MACHINE_GUN);
    SFG_game.keyStates[SFG_KEY_NEXT_WEAPON] = 0;
    SFG_player.weaponCooldownFrames = 1;
    SFG_gameStepPlaying();
    CHECK(SFG_player.weapon == SFG_WEAPON_KNIFE);
    CHECK(SFG_game.pendingWeaponSwitch == 0);

    uint8_t ammo_type, projectile_count, can_shoot;
    SFG_player.weapon = SFG_WEAPON_ROCKET_LAUNCHER;
    SFG_getPlayerWeaponInfo(&ammo_type, &projectile_count, &can_shoot);
    CHECK(!can_shoot);
    fixture.elements[0] = (SFG_LevelElement){SFG_LEVEL_ELEMENT_ROCKETS, {3, 3}};
    SFG_currentLevel.itemRecords[0] = SFG_ITEM_RECORD_ACTIVE_MASK;
    SFG_currentLevel.itemRecordCount = 1;
    SFG_gameStepPlaying();
    SFG_getPlayerWeaponInfo(&ammo_type, &projectile_count, &can_shoot);
    CHECK(can_shoot && ammo_type == SFG_AMMO_ROCKETS);
    CHECK(save_calls == 0);
    return 0;
}

static int check_door_interaction(void)
{
    use_test_level();
    SFG_currentLevel.doorRecordCount = 1;
    SFG_DoorRecord *door = &SFG_currentLevel.doorRecords[0];
    *door = (SFG_DoorRecord){{4, 3}, 1u << 6};
    SFG_player.cards = 0;
    SFG_interactWithFrontDoor();
    CHECK((door->state & SFG_DOOR_UP_DOWN_MASK) == 0);
    SFG_player.cards |= 1;
    SFG_interactWithFrontDoor();
    CHECK((door->state & SFG_DOOR_UP_DOWN_MASK) != 0);
    return 0;
}

static void use_test_level(void)
{
    SFG_currentLevel.levelPointer = &fixture;
    SFG_currentLevel.monsterRecordCount = 0;
    SFG_currentLevel.itemRecordCount = 0;
    SFG_currentLevel.doorRecordCount = 0;
    SFG_currentLevel.projectileRecordCount = 0;
    SFG_game.settings = 0;
    for (unsigned key = 0; key < SFG_KEY_COUNT; ++key)
        SFG_game.keyStates[key] = 0;
    SFG_initPlayer();
}

int8_t SFG_keyPressed(uint8_t key) { (void)key; return 0; }
void SFG_getMouseOffset(int16_t *x, int16_t *y) { *x = 0; *y = 0; }
uint32_t SFG_getTimeMs(void) { return 0; }
void SFG_sleepMs(uint16_t time) { (void)time; }
static inline void SFG_setPixel(uint16_t x, uint16_t y, uint8_t color)
{
    (void)color;
    if (x >= SFG_GAME_RESOLUTION_X || y >= SFG_GAME_RESOLUTION_Y)
        ++out_of_bounds_pixels;
}
void SFG_playSound(uint8_t sound, uint8_t volume) { (void)sound; (void)volume; }
void SFG_setMusic(uint8_t action) { (void)action; }
void SFG_processEvent(uint8_t event, uint8_t value) { (void)event; (void)value; }
void SFG_save(uint8_t data[SFG_SAVE_SIZE]) { (void)data; ++save_calls; }
uint8_t SFG_load(uint8_t data[SFG_SAVE_SIZE]) { (void)data; return 0; }
