#ifndef BONUS_CUSTOMIZATION_H
#define BONUS_CUSTOMIZATION_H

// Configuration shared by the bonus menu and the race simulation.
#define BONUS_CFG_GIANT_BANANA CVAR_GIANT_BANANA_BURST, GIANT_BANANA_BURST_MIN, GIANT_BANANA_BURST_MAX, GIANT_BANANA_BURST_DEFAULT
#define BONUS_CFG_SHELL_SIZE "gItemPower.ShellSize", 4, 12, 8
#define BONUS_CFG_SHELL_HITS "gItemPower.ShellHits", 1, 15, 5
#define BONUS_CFG_SCATTER_COUNT "gItemPower.ScatterCount", 2, 200, 10
#define BONUS_CFG_SCATTER_ARC "gItemPower.ScatterArc", 30, 360, 360
#define BONUS_CFG_BURST_COUNT "gItemPower.BurstCount", 2, 200, 10
#define BONUS_CFG_BURST_INTERVAL "gItemPower.BurstInterval", 1, 20, 4
#define BONUS_CFG_BURST_CONE "gItemPower.BurstConeDegrees", 0, 180, 30
#define BONUS_CFG_KAME_CHARGE "gItemPower.KameCharge", 25, 200, 50
#define BONUS_CFG_KAME_DURATION "gItemPower.KameDuration", 25, 500, 100
#define BONUS_CFG_KAME_RANGE "gItemPower.KameRange", 300, 3000, 1000
#define BONUS_CFG_KAME_WIDTH "gItemPower.KameWidth", 50, 250, 150
#define BONUS_CFG_TRAIN_ACTIVE "gItemPower.TrainMaxActive", 1, 10, 2
#define BONUS_CFG_TRAIN_SPEED "gItemPower.TrainSpeed", 4, 28, 12
#define BONUS_CFG_TRAIN_SWAY "gItemPower.TrainSway", 0, 30, 11
#define BONUS_CFG_TRAIN_BOMBS "gItemPower.TrainBombs", 0, 1, 1
#define BONUS_CFG_TRAIN_INTERVAL "gItemPower.TrainInterval", 30, 300, 60
#define BONUS_CFG_THWOMP_FOLLOW "gItemPower.ThwompFollow", 10, 120, 36
#define BONUS_CFG_THWOMP_HOLD "gItemPower.ThwompHold", 5, 90, 18
#define BONUS_CFG_BOMB_FUSE "gItemPower.BombFuse", 30, 360, 80
#define BONUS_CFG_BOMB_THROW "gItemPower.BombThrowPower", 50, 400, 200
#define BONUS_CFG_BOMB_RADIUS CVAR_BONUS_BOMB_RADIUS, BONUS_BOMB_RADIUS_MIN, BONUS_BOMB_RADIUS_MAX, BONUS_BOMB_RADIUS_DEFAULT
#define BONUS_CFG_BOMB_VISUAL "gItemPower.BombVisual", 50, 250, 150

#define BONUS_CFG_KAME_IMPACT "gItemPower.KameImpact", 25, 300, 100
#define BONUS_CFG_STAR_SPEED "gItemPower.StarSpeedPercent", 50, 250, 100
#define BONUS_CFG_LIGHTNING_TIME "gItemPower.LightningTimePercent", 25, 500, 100
#define BONUS_CFG_LIGHTNING_PROPULSION "gItemPower.LightningPropulsionPercent", 10, 100, 60
#define BONUS_CFG_FAKE_SIZE "gItemPower.FakeBoxSizePercent", 50, 300, 100
#define BONUS_CFG_FAKE_LIFE "gItemPower.FakeBoxLifeSeconds", 0, 300, 0
#define BONUS_CFG_FAKE_IMPACT "gItemPower.FakeBoxImpactPercent", 25, 300, 100

#endif
