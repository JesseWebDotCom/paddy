/* Made by tools/genmaterials.py from help/materials.json (verified advice only). Do not edit. */
/* Print tips: 73 records, 6003 bytes of text. Records are the layered advice (default, variant, model) worked out once. */
#define TIP_MODELS "P1S P1P A1 A1M X1C X1E H2D"
/* door: 0 unspecified, 1 open, 2 crack, 3 closed, 4 off (the PADDY_TIP_DOOR_ values in paddy_core.h). Index 7 of a variant's row is "no model". */
typedef struct { uint16_t head, det[3], plate, nozzle, dry, ams; uint8_t door, bed_over, vent; } tip_rec_t;
static const char TIP_TXT[] =
    "\0" /* 0 */
    "CF/GF: hard nozzle, door closed\0" /* 1 */
    "Hardened steel nozzle only. 0.6 mm is best.\0" /* 33 */
    "Door shut and lid on. Glue stick on the plate.\0" /* 77 */
    "Dry it first. Wear gloves for the parts.\0" /* 124 */
    "Use glue stick (liquid glue for ABS-GF). Bed is 80 to 120 C.\0" /* 165 */
    "Hardened steel nozzle only. 0.6 mm is first choice. No 0.2 mm nozzle.\0" /* 226 */
    "These soak up water. Dry them well before printing.\0" /* 296 */
    "Rough fibers wear the AMS path. Only Bambu PA-CF and PAHT-CF are listed as OK.\0" /* 348 */
    "CF/GF: needs an enclosed printer\0" /* 427 */
    "Open frame printer: not a good fit.\0" /* 460 */
    "Needs a hot chamber and a hardened nozzle.\0" /* 496 */
    "Bambu does not recommend it here.\0" /* 539 */
    "PLA-CF: hard nozzle, door cracked\0" /* 573 */
    "Hardened steel nozzle needed. 0.4 mm high flow: no.\0" /* 607 */
    "Bed over 45 C: door open a bit or lid off.\0" /* 659 */
    "Wear gloves when you handle the parts.\0" /* 702 */
    "Bed is 45 to 65 C. Glue stick is optional.\0" /* 741 */
    "Dry PLA-CF before use for clean prints.\0" /* 784 */
    "Only Bambu PLA-CF is listed as OK in the AMS series.\0" /* 824 */
    "PETG-CF: hard nozzle, dry it\0" /* 877 */
    "Hardened steel nozzle needed.\0" /* 906 */
    "Bed over 70 C: crack the door or lid off.\0" /* 936 */
    "Not on the Cool Plate. Bed is 60 to 80 C.\0" /* 978 */
    "Dry PETG-CF before use for clean prints.\0" /* 1020 */
    "Works with the AMS. Not recommended on the AMS lite.\0" /* 1061 */
    "Hardened steel nozzle. Door shut and lid on.\0" /* 1114 */
    "ABS-GF: liquid glue. ASA-CF: glue stick.\0" /* 1159 */
    "Dry it at 80 C for 8 hours first.\0" /* 1200 */
    "Use Bambu liquid glue for ABS-GF. Bed is 90 to 100 C.\0" /* 1234 */
    "ABS-GF and ASA-CF need dry filament.\0" /* 1288 */
    "PVA: lid off, keep it bone dry\0" /* 1325 */
    "Dry it at 80 C for 8 to 12 hours first.\0" /* 1356 */
    "Damp PVA turns soft and sticky.\0" /* 1396 */
    "Keep humidity under 20 percent while printing.\0" /* 1428 */
    "Cool Plate is 35 to 45 C. PEI plates use 45 to 65 C.\0" /* 1475 */
    "A standard nozzle is fine. No 0.2 mm nozzle.\0" /* 1528 */
    "PVA must be bone dry before printing. Dry it at 80 C.\0" /* 1573 */
    "Dry PVA works in the AMS. Keep it sealed with desiccant, under 20 percent humidity.\0" /* 1627 */
    "PVA: not ideal on the A1\0" /* 1711 */
    "Bambu does not recommend PVA on the A series.\0" /* 1736 */
    "The AMS lite lets PVA soak up water.\0" /* 1782 */
    "Dry it first. Keep humidity under 20 percent.\0" /* 1819 */
    "Bambu does not recommend PVA on the A series. The AMS lite lets it get damp.\0" /* 1865 */
    "PVA: not ideal on the A1 mini\0" /* 1942 */
    "PA/PET support: door closed\0" /* 1972 */
    "Door shut and lid on.\0" /* 2000 */
    "Dry it at 75 C for 8 hours first.\0" /* 2022 */
    "Not for the A1 series or P1P.\0" /* 2056 */
    "Support for PA/PET must be dried well.\0" /* 2086 */
    "Not on the AMS lite. Use the AMS, or an external spool.\0" /* 2125 */
    "PLA/PETG support: dry it\0" /* 2181 */
    "Match it to your model filament.\0" /* 2206 */
    "Seal it with desiccant during the print.\0" /* 2239 */
    "Support for PLA/PETG must be dried before use.\0" /* 2280 */
    "Fully compatible with all AMS types.\0" /* 2327 */
    "PLA support: little drying\0" /* 2364 */
    "Low moisture risk. Little drying needed.\0" /* 2391 */
    "Use it only with PLA, not PLA Aero.\0" /* 2432 */
    "Match the support to your model filament.\0" /* 2468 */
    "Support for PLA needs little drying. Store it dry.\0" /* 2510 */
    "ABS support: door closed\0" /* 2561 */
    "Dry it at 80 C for 4 hours first.\0" /* 2586 */
    "It dissolves in limonene, not water.\0" /* 2620 */
    "Dry Support for ABS before use.\0" /* 2657 */
    "PC: door closed, glue stick on\0" /* 2689 */
    "Door shut and lid on. Preheat the bed 15 min.\0" /* 2720 */
    "Glue stick on the plate. Bed is 100 to 120 C.\0" /* 2766 */
    "Dry it well. PC soaks up water fast.\0" /* 2812 */
    "Use glue stick, not liquid glue. Bed is 100 to 120 C.\0" /* 2849 */
    "A standard nozzle is fine. Skip the 0.2 mm nozzle.\0" /* 2903 */
    "PC soaks up water fast. Dry it well before printing.\0" /* 2954 */
    "Works with the AMS. Not on the AMS lite.\0" /* 3007 */
    "PC: needs an enclosed printer\0" /* 3048 */
    "It needs a hot chamber to avoid warping.\0" /* 3078 */
    "PA: door closed, dry it first\0" /* 3119 */
    "Glue stick on the plate.\0" /* 3149 */
    "Dry 8 to 12 hours. Nylon soaks up water fast.\0" /* 3174 */
    "Use glue stick, not liquid glue. Bed is 90 to 120 C.\0" /* 3220 */
    "Nylon soaks up water fast. Dry it well before printing.\0" /* 3273 */
    "PA: needs an enclosed printer\0" /* 3329 */
    "ASA: keep the door closed\0" /* 3359 */
    "Glue stick on the plate. Bed is 90 to 100 C.\0" /* 3385 */
    "Fumes: use fresh air and change the filter.\0" /* 3430 */
    "Use glue stick on the plate. Bed is 90 to 100 C.\0" /* 3474 */
    "A standard nozzle is fine. No hardened steel needed.\0" /* 3523 */
    "ASA soaks up water. Dry it before printing.\0" /* 3576 */
    "Works with the AMS. The Bambu pages disagree about the AMS lite.\0" /* 3620 */
    "ASA: needs an enclosed printer\0" /* 3685 */
    "ABS: keep the door closed\0" /* 3716 */
    "ABS soaks up water. Dry it before printing.\0" /* 3742 */
    "ABS: needs an enclosed printer\0" /* 3786 */
    "TPU: lid off, keep default speed\0" /* 3817 */
    "Take the top lid off or open the door.\0" /* 3850 */
    "Dry it first. Do not raise the print speed.\0" /* 3889 */
    "Not on the Cool Plate SuperTack.\0" /* 3933 */
    "Not on the Cool Plate SuperTack. Bed is 30 to 45 C.\0" /* 3966 */
    "Standard nozzle, 0.4 mm or larger. TPU 85A needs 0.6 mm or larger.\0" /* 4018 */
    "TPU must be dry. Wet TPU strings, bubbles and fails.\0" /* 4085 */
    "Only Bambu TPU for AMS goes in the AMS. Other TPU feeds from outside it.\0" /* 4138 */
    "Open frame printer: nothing to open.\0" /* 4211 */
    "TPU 85A does not work on the A1 series.\0" /* 4248 */
    "Dry it first. Keep the default speed.\0" /* 4288 */
    "TPU for AMS: lid off\0" /* 4326 */
    "This grade feeds through the AMS.\0" /* 4347 */
    "TPU for AMS feeds fine through the AMS and the AMS lite.\0" /* 4381 */
    "PETG: door shut, hot room open\0" /* 4438 */
    "Bed over 70 C: crack the door or take off the lid.\0" /* 4469 */
    "Dry it first. Wet PETG strings and bubbles.\0" /* 4520 */
    "Not on the Cool Plate. Bed is 60 to 80 C. Glue stick helps if corners lift.\0" /* 4564 */
    "PETG soaks up water fast. Dry it for clean prints.\0" /* 4640 */
    "PETG works with the AMS and the AMS lite.\0" /* 4691 */
    "PETG: avoid drafts\0" /* 4733 */
    "Keep cold air and fans away from it.\0" /* 4752 */
    "PETG: heater off, door shut\0" /* 4789 */
    "PLA: door open or top lid off\0" /* 4817 */
    "PEI plate: door open or top lid off.\0" /* 4847 */
    "Cool Plate at 35 C: door and lid can stay on.\0" /* 4884 */
    "Hot room? Lower the bed by 5 to 10 C.\0" /* 4930 */
    "Cool Plate is best at 35 to 45 C. PEI plates use 45 to 65 C.\0" /* 4968 */
    "Basic PLA is often fine from the bag. Dry it if it strings.\0" /* 5029 */
    "PLA works with the AMS and the AMS lite.\0" /* 5089 */
    "PLA: no door or lid needed\0" /* 5130 */
    "PLA is a great fit for this printer.\0" /* 5157 */
    "Bambu says do not enclose this printer.\0" /* 5194 */
    "Cool Plate: door and lid can stay on.\0" /* 5234 */
    "PLA: heater off, door open\0" /* 5272 */
    "On the Cool Plate at 35 to 45 C, the door can stay shut.\0" /* 5299 */
    "PLA: H2D vents itself\0" /* 5356 */
    "Chamber heating off: it cools by itself.\0" /* 5378 */
    "Bed over 45 C or a heat warning: open the door.\0" /* 5419 */
    "Keep the chamber heater off for PLA.\0" /* 5467 */
    "PLA: crack the door open\0" /* 5504 */
    "Dry Silk PLA before use to stop stringing.\0" /* 5529 */
    "Dry it at 55 C for 8 hours first.\0" /* 5572 */
    "Parts are weaker between layers than basic PLA.\0" /* 5606 */
    "No 0.2 mm nozzle: the wood powder can clog it.\0" /* 5654 */
    "Wood PLA must be dried well before printing.\0" /* 5701 */
    "It smells a little. Use fresh air.\0" /* 5746 */
    "Skip the 0.2 mm nozzle.\0" /* 5781 */
    "Hardened steel nozzle needed. The glow powder wears steel.\0" /* 5805 */
    "Do not use the AMS lite. The filament is rough and hard to feed.\0" /* 5864 */
    "Use a hardened steel nozzle.\0" /* 5929 */
    "Skip the AMS lite.\0" /* 5958 */
    "PLA Glow: hardened nozzle\0" /* 5977 */;
static const tip_rec_t TIP_REC[] = {
    {1, {33, 77, 124}, 165, 226, 296, 348, 3, 0, 1},
    {427, {460, 496, 539}, 165, 226, 296, 348, 4, 0, 1},
    {573, {607, 659, 702}, 741, 226, 784, 824, 2, 45, 1},
    {427, {460, 496, 539}, 741, 226, 784, 824, 4, 0, 1},
    {877, {906, 936, 702}, 978, 226, 1020, 1061, 3, 70, 1},
    {427, {460, 496, 539}, 978, 226, 1020, 1061, 4, 0, 1},
    {1, {1114, 1159, 1200}, 1234, 226, 1288, 348, 3, 0, 1},
    {427, {460, 496, 539}, 1234, 226, 1288, 348, 4, 0, 1},
    {1325, {1356, 1396, 1428}, 1475, 1528, 1573, 1627, 2, 45, 1},
    {1325, {1356, 1396, 1428}, 1475, 1528, 1573, 1627, 4, 0, 1},
    {1711, {1736, 1782, 1819}, 1475, 1528, 1573, 1865, 4, 0, 1},
    {1942, {1736, 1782, 1819}, 1475, 1528, 1573, 1865, 4, 0, 1},
    {1972, {2000, 2022, 2056}, 1475, 1528, 2086, 2125, 3, 0, 1},
    {1972, {2000, 2022, 2056}, 1475, 1528, 2086, 2125, 4, 0, 1},
    {1711, {1736, 1782, 1819}, 1475, 1528, 2086, 1865, 4, 0, 1},
    {1942, {1736, 1782, 1819}, 1475, 1528, 2086, 1865, 4, 0, 1},
    {2181, {2022, 2206, 2239}, 1475, 1528, 2280, 2327, 2, 45, 1},
    {2181, {2022, 2206, 2239}, 1475, 1528, 2280, 2327, 4, 0, 1},
    {1711, {1736, 1782, 1819}, 1475, 1528, 2280, 1865, 4, 0, 1},
    {1942, {1736, 1782, 1819}, 1475, 1528, 2280, 1865, 4, 0, 1},
    {2364, {2391, 2432, 2468}, 1475, 1528, 2510, 2327, 2, 45, 1},
    {2364, {2391, 2432, 2468}, 1475, 1528, 2510, 2327, 4, 0, 1},
    {1711, {1736, 1782, 1819}, 1475, 1528, 2510, 1865, 4, 0, 1},
    {1942, {1736, 1782, 1819}, 1475, 1528, 2510, 1865, 4, 0, 1},
    {2561, {2000, 2586, 2620}, 1475, 1528, 2657, 2125, 3, 0, 1},
    {2561, {2000, 2586, 2620}, 1475, 1528, 2657, 2125, 4, 0, 1},
    {1711, {1736, 1782, 1819}, 1475, 1528, 2657, 1865, 4, 0, 1},
    {1942, {1736, 1782, 1819}, 1475, 1528, 2657, 1865, 4, 0, 1},
    {2689, {2720, 2766, 2812}, 2849, 2903, 2954, 3007, 3, 0, 1},
    {3048, {460, 3078, 539}, 2849, 2903, 2954, 3007, 4, 0, 1},
    {3119, {2720, 3149, 3174}, 3220, 0, 3273, 0, 3, 0, 1},
    {3329, {460, 3078, 539}, 3220, 0, 3273, 0, 4, 0, 1},
    {3359, {2720, 3385, 3430}, 3474, 3523, 3576, 3620, 3, 0, 1},
    {3685, {460, 3078, 539}, 3474, 3523, 3576, 3620, 4, 0, 1},
    {3716, {2720, 3385, 3430}, 3474, 3523, 3742, 1061, 3, 0, 1},
    {3786, {460, 3078, 539}, 3474, 3523, 3742, 1061, 4, 0, 1},
    {3817, {3850, 3889, 3933}, 3966, 4018, 4085, 4138, 2, 0, 1},
    {3817, {3850, 3889, 3933}, 3966, 4018, 4085, 4138, 4, 0, 1},
    {3817, {4211, 4248, 4288}, 3966, 4018, 4085, 4138, 4, 0, 1},
    {4326, {3850, 4347, 4288}, 3966, 4018, 4085, 4381, 2, 0, 1},
    {4326, {3850, 4347, 4288}, 3966, 4018, 4085, 4381, 4, 0, 1},
    {4326, {4211, 4248, 4288}, 3966, 4018, 4085, 4381, 4, 0, 1},
    {4438, {978, 4469, 4520}, 4564, 3523, 4640, 4691, 3, 70, 1},
    {4733, {4211, 4752, 4520}, 4564, 3523, 4640, 4691, 4, 0, 1},
    {4789, {978, 4469, 4520}, 4564, 3523, 4640, 4691, 3, 70, 1},
    {4817, {4847, 4884, 4930}, 4968, 3523, 5029, 5089, 2, 45, 1},
    {5130, {4211, 5157, 0}, 4968, 3523, 5029, 5089, 4, 0, 1},
    {5130, {4211, 5194, 0}, 4968, 3523, 5029, 5089, 4, 0, 1},
    {4817, {4847, 5234, 4930}, 4968, 3523, 5029, 5089, 2, 45, 1},
    {5272, {659, 5299, 4930}, 4968, 3523, 5029, 5089, 2, 45, 1},
    {5356, {5378, 5419, 5467}, 4968, 3523, 5029, 5089, 2, 45, 1},
    {5504, {659, 5299, 4930}, 4968, 3523, 5029, 5089, 2, 45, 1},
    {4817, {4847, 4884, 4930}, 4968, 3523, 5529, 5089, 2, 45, 1},
    {5130, {4211, 5157, 0}, 4968, 3523, 5529, 5089, 4, 0, 1},
    {5130, {4211, 5194, 0}, 4968, 3523, 5529, 5089, 4, 0, 1},
    {4817, {4847, 5234, 4930}, 4968, 3523, 5529, 5089, 2, 45, 1},
    {5272, {5572, 659, 5606}, 4968, 3523, 5529, 5089, 2, 45, 1},
    {5356, {5378, 5419, 5467}, 4968, 3523, 5529, 5089, 2, 45, 1},
    {5504, {5572, 659, 5606}, 4968, 3523, 5529, 5089, 2, 45, 1},
    {4817, {4847, 4884, 4930}, 4968, 5654, 5701, 5089, 2, 45, 1},
    {5130, {4211, 5157, 0}, 4968, 5654, 5701, 5089, 4, 0, 1},
    {5130, {4211, 5194, 0}, 4968, 5654, 5701, 5089, 4, 0, 1},
    {4817, {4847, 5234, 4930}, 4968, 5654, 5701, 5089, 2, 45, 1},
    {5272, {5572, 5746, 5781}, 4968, 5654, 5701, 5089, 2, 45, 1},
    {5356, {5378, 5419, 5467}, 4968, 5654, 5701, 5089, 2, 45, 1},
    {5504, {5572, 5746, 5781}, 4968, 5654, 5701, 5089, 2, 45, 1},
    {4817, {4847, 4884, 4930}, 4968, 5805, 5029, 5864, 2, 45, 1},
    {5130, {4211, 5157, 0}, 4968, 5805, 5029, 5864, 4, 0, 1},
    {5130, {4211, 5194, 0}, 4968, 5805, 5029, 5864, 4, 0, 1},
    {4817, {4847, 5234, 4930}, 4968, 5805, 5029, 5864, 2, 45, 1},
    {5272, {5929, 5958, 659}, 4968, 5805, 5029, 5864, 2, 45, 1},
    {5356, {5378, 5419, 5467}, 4968, 5805, 5029, 5864, 2, 45, 1},
    {5977, {5929, 5958, 659}, 4968, 5805, 5029, 5864, 2, 45, 1},
};
static const uint8_t TIP_IDX[] = {
    0, 1, 1, 1, 0, 0, 0, 0, 2, 3, 3, 3, 2, 2, 2, 2, 4, 5, 5, 5, 4, 4, 4, 4, 6, 7, 7, 7, 6, 6, 6, 6, 8, 9, 10, 11,
    8, 8, 8, 8, 12, 13, 14, 15, 12, 12, 12, 12, 16, 17, 18, 19, 16, 16, 16, 16, 20, 21, 22, 23, 20, 20, 20, 20,
    24, 25, 26, 27, 24, 24, 24, 24, 28, 29, 29, 29, 28, 28, 28, 28, 30, 31, 31, 31, 30, 30, 30, 30, 32, 33, 33,
    33, 32, 32, 32, 32, 34, 35, 35, 35, 34, 34, 34, 34, 36, 37, 38, 38, 36, 36, 36, 36, 39, 40, 41, 41, 39, 39,
    39, 39, 42, 43, 43, 43, 42, 44, 42, 42, 45, 46, 47, 47, 48, 49, 50, 51, 52, 53, 54, 54, 55, 56, 57, 58, 59,
    60, 61, 61, 62, 63, 64, 65, 66, 67, 68, 68, 69, 70, 71, 72,};
static const struct { const char *key, *name; const char *const *match; const char *const *vmatch[4]; uint8_t nvar; uint16_t idx; } TIP_MAT[] = {
    {"cf-gf", "Carbon or glass fiber (CF/GF)", (const char *const[]){"cf", "gf", "carbon", "glass", "fiber", "fibre", "ppa", "pps", 0}, {(const char *const[]){"pla", 0}, (const char *const[]){"petg", 0}, (const char *const[]){"abs", "asa", 0}}, 3, 0},
    {"pva-support", "PVA / support", (const char *const[]){"pva", "bvoh", "support", 0}, {(const char *const[]){"pa", "pet", 0}, (const char *const[]){"petg", 0}, (const char *const[]){"pla", 0}, (const char *const[]){"abs", 0}}, 4, 32},
    {"pc", "PC", (const char *const[]){"pc", "polycarbonate", 0}, {}, 0, 72},
    {"pa", "PA / Nylon", (const char *const[]){"pa", "pa6", "pa11", "pa12", "pa66", "nylon", "paht", "polyamide", 0}, {}, 0, 80},
    {"asa", "ASA", (const char *const[]){"asa", 0}, {}, 0, 88},
    {"abs", "ABS", (const char *const[]){"abs", 0}, {}, 0, 96},
    {"tpu", "TPU", (const char *const[]){"tpu", 0}, {(const char *const[]){"ams", 0}}, 1, 104},
    {"petg", "PETG", (const char *const[]){"petg", "pet g", 0}, {}, 0, 120},
    {"pla", "PLA", (const char *const[]){"pla", "basic", "matte", "silk", "tough", "aero", 0}, {(const char *const[]){"silk", 0}, (const char *const[]){"wood", 0}, (const char *const[]){"glow", 0}}, 3, 128},
};
