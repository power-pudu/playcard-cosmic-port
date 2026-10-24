# Resource map of `COSMIC.EXE`

Recovered from the loaders `FUN_00403BCE`, `FUN_0040FC59`, `FUN_00408D26`,
`FUN_0041155D`, `FUN_00409ADF` and the sound loaders. Ids are decimal. Every
id can be replaced with `mods/bitmaps/<id>.png` or `mods/sounds/<id>.wav`.

## Bitmaps

| Ids | Size | Use |
|---|---|---|
| 103 | 640×480 | Playcard splash (shown on exit) |
| 112 / 115 | 118×102 | EXIT / START highlight on the title |
| 113 | 231×55 | "loading" |
| 114 | 640×480 | title screen (no colour key) |
| 116 | 640×480 | sector map frame |
| 117–126 | 43×43 | planets (map) |
| 127–156 | 134×94 | rotating ship on the map (30 frames, 15 fps) |
| 157–166 | 17×14 | small digits 0–9 |
| 167–176 | 25×20 | large digits 0–9 |
| 177 | | map cursor |
| 178–181 | | weapon level indicators |
| 183–192 | 44×44 | wormhole (10 frames) |
| 193–200 | 640×480 | planet backgrounds (chosen per planet) |
| 207–215 | 45×45 | orbiting mine |
| 216–219 | 55×55 | player ship facing down / right / left / up |
| 244–250, 252–258 | 26×46 | exhaust flame up / down |
| 260–266, 268–274 | 46×26 | exhaust flame right / left |
| 275 | | station laser bolt |
| 276, 397–400 | | station homing missile (straight, up ×2, down ×2) |
| 277–286 | 157×360 | station opening sequence (277 = closed) |
| 287–293 | | alien type 0 |
| 294–301, 310–317, 318–325, 326–333, 334–341, 407–414 | | alien types 1–6 |
| 302–309 | | hunter, 8 headings |
| 342–353 | | player explosion |
| 354–362, 363–372, 373–382 | | explosions A/B/C |
| 384–392 | | wormhole key pickup |
| 394 / 395 / 396 | | shot horizontal / vertical / diagonal |
| 401 / 402, 405 / 406 | | lower / upper turret (normal / hit) |
| 403 / 404 | 91×212 | open station (normal / hit) |
| 415 | 380×360 | station arriving ("the eye") |
| 416–423 | | weapon pickup |
| 425–429 | 640×17 | boss energy beam |
| 430 / 431 / 432 | | boss gun pod normal / hit / destroyed |
| 433–435, 437–439 | | boss beam emitters normal / hit / destroyed |
| 436 | | boss hull |
| 440 | | pod plasma shot |
| 441–445 | | boss homing missile (straight, up ×2, down ×2) |
| 447–546 | 320×240 | landing-on-Earth animation (100 frames, 18 fps, drawn 2×) |
| 548 | | "aliens:" |
| 549 | | "landing on earth, congratulations!" |
| 550 | | "game over" |
| 551 | | "highscore:" |
| 552 / 553 / 554 | | "lives:" / "score:" / "your score:" |
| 575–581 | | electric arc |
| 582 | | "extra ship!" |
| 583 | 640×480 | final battle backdrop (Earth) |
| 584 / 585 | | boss core normal / hit |

## Sounds (slot = original DirectSound buffer index)

| Id | Slot | Format | Use |
|---|---|---|---|
| 107 | 0 | 22 kHz mono, 3.6 s | intro jingle |
| 105 | 2 | 22 kHz mono | title: move |
| 104 | 3 | 22 kHz mono | title: select |
| 571 | 4 | 44 kHz stereo, 8.6 s loop | title / map music |
| 560 | 5 | 44 kHz stereo | wormhole jump |
| 567 | 6 | 44 kHz stereo (gain 0.8) | entering a planet |
| 568 | 7 | 44 kHz stereo (gain 0.8) | map cursor |
| 556 | 8 | 22 kHz mono, 102 s loop | combat music |
| 566 | 9, 30–49 | 44 kHz stereo | alien explosion (20 duplicated buffers) |
| 570 | 10 | | station destroyed |
| 569 | 11 | (gain 0.8) | station laser |
| 572 | 12 | | key collected |
| 573 | 13 | | weapon collected |
| 562 | 14 | (gain 0.8) | missile launch |
| 563 | 15 | | player death |
| 564 | 16 | (gain 0.8) | fire |
| 565 | 17 | (gain 0.8) | hit / electric zap |
| 559 | 18 | (gain 0.65) | boss pod fire |
| 558 | 19 | | boss beam |
| 557 | 20 | 22 kHz mono | ending |
| 555 | — | 22 kHz mono, 6.8 s | unused in the shipped game |
