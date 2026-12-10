---
group: Use Paddy
order: 105
type: reference
audience: user
---
# Materials guide

Which door, plate, nozzle and drying each filament likes, in plain words. <span class="tag untested">Untested</span> This page is a short version of Bambu Lab's own guidance, taken from their wiki on 6 December 2026, with a link under every material. Paddy is unofficial and is not endorsed by Bambu Lab. If a Bambu Lab page and this page differ, trust the Bambu Lab page. We have not checked these tips against each printer.

Paddy shows the same advice on the screen as **Print tips**: a card when you start a print, a door tip on the front page and a button under each spool on the Filaments page. You can turn them off. See [Settings](settings.md#print-tips). The words below are the words on the screens.

![Tab5: PRINTING with the door tip Open door a little, PLA likes cool air, in the top left cell of the instruction grid, and Pause, Hold to stop and More](../img/tab5-print-tips.png)

*The door tip follows the filament in use.*

![Tab5: the PLA tips sheet with a headline, three short lines, then plate, nozzle, drying and AMS notes, a source line and a Close button](../img/tab5-print-tips-sheet.png)

*The tips sheet says where its advice comes from.*

## How to read this page

- Paddy picks the material from the spool the printer says is in use (the active AMS slot, or the external spool), then from the filament list in the job's file (for example PLA, PETG-CF or TPU 95A), then from the job's own temperatures. When these disagree, the stricter material wins. Carbon and glass fiber types (CF, GF) win over the base material, so PETG-CF follows the carbon fiber section. The tip holds steady for 60 seconds and never disappears while the active slot is briefly unknown. **Details** on the front page says where the tip came from.
- The front page shows two short lines for the filament in use: **Open door a little** for PLA and PETG, **Keep door closed** for ABS, ASA, PC, PA and the carbon-fiber PET and nylon types, and **Ventilate the room** for ABS, ASA, PC and PA. The longer advice below is on the tips sheet.
- With more than one filament in a print, Paddy shows the tip for the most demanding one: a closed door first, then fresh air.
- A material with no section here shows no tip.
- The advice for your printer comes first. The last part of each section lists what changes by printer model.
- A line that depends on the bed says so. The door line for PLA changes with the bed temperature, and the door tip on the front page follows it.

## PLA

**PLA: crack the door open.**

- **Door or lid:** Open the door a little, or take off the top lid, when the bed is over 45 C.
- **Chamber:** Keep the chamber cool. A hot chamber softens PLA early and can clog the hotend.
- **Fresh air:** Print in a room with fresh air.
- **Plate:** Cool Plate is best at 35 to 45 C. PEI plates use 45 to 65 C.
- **Nozzle:** A standard nozzle is fine. No hardened steel needed.
- **Drying:** Basic PLA is often fine from the bag. Dry it if it strings.
- **AMS:** PLA works with the AMS and the AMS lite.
- **First layer:** If the first layer will not stick, turn the part fan off for the first 3 layers.
- **Cooling down:** Let the plate and print cool down before you take it off.

### Types that differ

- **Silk** (names with `silk`): Drying: Dry Silk PLA before use to stop stringing.
- **Wood** (names with `wood`): Fresh air: Wood PLA smells a little. Open a window. Nozzle: No 0.2 mm nozzle: the wood powder can clog it. Drying: Wood PLA must be dried well before printing.
- **Glow** (names with `glow`): Nozzle: Hardened steel nozzle needed. The glow powder wears steel. AMS: Do not use the AMS lite. The filament is rough and hard to feed.

### By printer

- **P1S:** Open the front door, or take off the top lid. PEI plates need a 55 C bed. Chamber: The P1S chamber fan turns on above a 50 C bed, but a warm room can still clog it.
- **P1P:** Open frame. There is no door or lid to manage. Chamber: The heat does not build up, so PLA needs no changes.
- **A1 and A1 mini:** Open frame. There is no door or lid to manage. Chamber: Do not enclose it. PLA needs no changes.
- **X1 Carbon:** Open the front door, or take off the top lid, unless you use the Cool Plate.
- **X1E:** If the bed is at or above the softening point, open the door and take off the lid. Chamber: Keep chamber heating off (0 C) for PLA. High heat can clog the nozzle.
- **H2D:** Its vents open on their own. Open the door too if the bed is over 45 C or it warns of heat. Chamber: With chamber heating off, the H2D runs in cooling mode and opens its vents.

### Sources

- [wiki.bambulab.com/en/general/filament-guide-material-table](https://wiki.bambulab.com/en/general/filament-guide-material-table), read 6 December 2026 (door or lid, chamber, plate, nozzle, ams, cooling down)
- [wiki.bambulab.com/en/filament-acc/filament/heat-creep](https://wiki.bambulab.com/en/filament-acc/filament/heat-creep), read 6 December 2026 (door or lid, chamber, plate)
- [wiki.bambulab.com/en/filament/pla](https://wiki.bambulab.com/en/filament/pla), read 6 December 2026 (door or lid, chamber, fresh air, nozzle, drying, ams, cooling down)
- [wiki.bambulab.com/en/filament/beginner](https://wiki.bambulab.com/en/filament/beginner), read 6 December 2026 (drying)
- [wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing](https://wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing), read 6 December 2026 (first layer)
- [wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide](https://wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide), read 6 December 2026 (door or lid, chamber)
- [wiki.bambulab.com/en/h2/manual/h2d-intro](https://wiki.bambulab.com/en/h2/manual/h2d-intro), read 6 December 2026 (door or lid, chamber)
- [wiki.bambulab.com/en/h2/troubleshooting/hmscode/0300_A100_0001_0001](https://wiki.bambulab.com/en/h2/troubleshooting/hmscode/0300_A100_0001_0001), read 6 December 2026 (door or lid)
- [wiki.bambulab.com/en/a1/manual/faq](https://wiki.bambulab.com/en/a1/manual/faq), read 6 December 2026 (door or lid, chamber)
- [wiki.bambulab.com/en/a1-mini/manual/faq](https://wiki.bambulab.com/en/a1-mini/manual/faq), read 6 December 2026 (door or lid, chamber)

## PETG

**PETG: door shut, hot room open.**

- **Door or lid:** Door shut is fine. If the bed is over 70 C or the room is hot, open the door or lift the lid.
- **Chamber:** PETG softens at about 60 to 80 C, so a very hot chamber can clog it.
- **Fresh air:** Print in a room with fresh air.
- **Plate:** Not on the Cool Plate. Bed is 60 to 80 C. Glue stick helps if corners lift.
- **Nozzle:** A standard nozzle is fine. No hardened steel needed.
- **Drying:** PETG soaks up water fast. Dry it for clean prints.
- **AMS:** PETG works with the AMS and the AMS lite.
- **First layer:** If the first layer will not stick, turn the part fan off for the first 3 layers.
- **Cooling down:** Let the plate and print cool down before you take it off.

### By printer

- **P1P, A1 and A1 mini:** Open frame. There is no door or lid to manage. Chamber: Bambu says an enclosed printer is better for PETG. Avoid drafts.
- **X1E:** Chamber: Keep chamber heating off (0 C) for PETG. High heat can clog the nozzle.
- **H2D:** Chamber: With chamber heating off, the H2D runs in cooling mode and opens its vents.

### Sources

- [wiki.bambulab.com/en/general/filament-guide-material-table](https://wiki.bambulab.com/en/general/filament-guide-material-table), read 6 December 2026 (door or lid, chamber, plate, nozzle, ams, cooling down)
- [wiki.bambulab.com/en/filament/petg](https://wiki.bambulab.com/en/filament/petg), read 6 December 2026 (fresh air, plate, nozzle, drying, ams)
- [wiki.bambulab.com/en/filament/beginner](https://wiki.bambulab.com/en/filament/beginner), read 6 December 2026 (drying)
- [wiki.bambulab.com/en/filament-acc/filament/heat-creep](https://wiki.bambulab.com/en/filament-acc/filament/heat-creep), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/knowledge-sharing/common-print-quality-problem](https://wiki.bambulab.com/en/knowledge-sharing/common-print-quality-problem), read 6 December 2026 (door or lid)
- [wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing](https://wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing), read 6 December 2026 (first layer)
- [wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide](https://wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/h2/manual/h2d-intro](https://wiki.bambulab.com/en/h2/manual/h2d-intro), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/a1/manual/faq](https://wiki.bambulab.com/en/a1/manual/faq), read 6 December 2026 (door or lid)
- [wiki.bambulab.com/en/a1-mini/manual/faq](https://wiki.bambulab.com/en/a1-mini/manual/faq), read 6 December 2026 (door or lid)

## TPU

**TPU: lid off, keep default speed.**

- **Door or lid:** Take off the top lid, or open the door. Bambu lists TPU as a lid-off material.
- **Chamber:** TPU softens with only a little heat, so keep the chamber cool.
- **Fresh air:** Print in a room with fresh air.
- **Plate:** Not on the Cool Plate SuperTack. Bed is 30 to 45 C.
- **Nozzle:** Standard nozzle, 0.4 mm or larger. TPU 85A needs 0.6 mm or larger.
- **Drying:** TPU must be dry. Wet TPU strings, bubbles and fails.
- **AMS:** Only Bambu TPU for AMS goes in the AMS. Other TPU feeds from outside it.
- **First layer:** If the first layer will not stick, turn the part fan off for the first 3 layers.
- **Cooling down:** Let the plate and print cool down before you take it off.

### Types that differ

- **TPU for AMS** (names with `ams`): AMS: TPU for AMS feeds fine through the AMS and the AMS lite.

### By printer

- **P1P, A1 and A1 mini:** Open frame. There is no door or lid to manage.
- **X1E:** Chamber: Keep chamber heating off (0 C) for TPU. High heat can clog the nozzle.
- **H2D:** Chamber: With chamber heating off, the H2D runs in cooling mode and opens its vents.

### Sources

- [wiki.bambulab.com/en/general/filament-guide-material-table](https://wiki.bambulab.com/en/general/filament-guide-material-table), read 6 December 2026 (door or lid, chamber, plate, nozzle, ams, cooling down)
- [wiki.bambulab.com/en/filament-acc/filament/heat-creep](https://wiki.bambulab.com/en/filament-acc/filament/heat-creep), read 6 December 2026 (door or lid, chamber, plate)
- [wiki.bambulab.com/en/knowledge-sharing/tpu-printing-guide](https://wiki.bambulab.com/en/knowledge-sharing/tpu-printing-guide), read 6 December 2026 (fresh air, plate, nozzle, drying, ams)
- [wiki.bambulab.com/en/filament-acc/filament/tpu-85a-90a-printing-guide-for-p-series](https://wiki.bambulab.com/en/filament-acc/filament/tpu-85a-90a-printing-guide-for-p-series), read 6 December 2026 (plate, nozzle, drying, door or lid)
- [wiki.bambulab.com/en/filament/beginner](https://wiki.bambulab.com/en/filament/beginner), read 6 December 2026 (drying)
- [wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing](https://wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing), read 6 December 2026 (first layer)
- [wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide](https://wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/h2/manual/h2d-intro](https://wiki.bambulab.com/en/h2/manual/h2d-intro), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/a1/manual/faq](https://wiki.bambulab.com/en/a1/manual/faq), read 6 December 2026 (door or lid)
- [wiki.bambulab.com/en/a1-mini/manual/faq](https://wiki.bambulab.com/en/a1-mini/manual/faq), read 6 December 2026 (door or lid)

## ABS

**ABS: keep the door closed.**

- **Door or lid:** Keep the door shut and the top lid on to hold the heat in.
- **Chamber:** A warm chamber stops warping. On a cold room, preheat the bed for 15 minutes.
- **Fresh air:** ABS gives off fumes. Use fresh air, a filter, and a mask for long jobs.
- **Plate:** Use glue stick on the plate. Bed is 90 to 100 C.
- **Nozzle:** A standard nozzle is fine. No hardened steel needed.
- **Drying:** ABS soaks up water. Dry it before printing.
- **AMS:** Works with the AMS. Not recommended on the AMS lite.
- **First layer:** If the first layer will not stick, turn the part fan off for the first 3 layers.
- **Cooling down:** Let the plate and print cool down before you take it off.

### By printer

- **P1P, A1 and A1 mini:** No door or lid. Bambu says ABS needs an enclosed printer.
- **X1E:** Chamber: Chamber heating is off by default for ABS. Keep the door and lid on.
- **H2D:** Chamber: The H2D heats its own chamber, which cuts warping. Keep it closed.

### Sources

- [wiki.bambulab.com/en/general/filament-guide-material-table](https://wiki.bambulab.com/en/general/filament-guide-material-table), read 6 December 2026 (door or lid, chamber, plate, nozzle, ams, cooling down)
- [wiki.bambulab.com/en/filament/abs_asa_pc](https://wiki.bambulab.com/en/filament/abs_asa_pc), read 6 December 2026 (door or lid, chamber, fresh air, plate, nozzle, drying, ams)
- [wiki.bambulab.com/en/filament-acc/filament/heat-creep](https://wiki.bambulab.com/en/filament-acc/filament/heat-creep), read 6 December 2026 (door or lid, plate)
- [wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing](https://wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing), read 6 December 2026 (door or lid, first layer)
- [wiki.bambulab.com/en/filament/beginner](https://wiki.bambulab.com/en/filament/beginner), read 6 December 2026 (drying)
- [wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide](https://wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/h2/manual/h2d-intro](https://wiki.bambulab.com/en/h2/manual/h2d-intro), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/a1/manual/faq](https://wiki.bambulab.com/en/a1/manual/faq), read 6 December 2026 (door or lid)
- [wiki.bambulab.com/en/a1-mini/manual/faq](https://wiki.bambulab.com/en/a1-mini/manual/faq), read 6 December 2026 (door or lid)

## ASA

**ASA: keep the door closed.**

- **Door or lid:** Keep the door shut and the top lid on to hold the heat in.
- **Chamber:** A warm chamber stops warping. On a cold room, preheat the bed for 15 minutes.
- **Fresh air:** ASA gives off fumes. Use fresh air, a filter, and a mask for long jobs.
- **Plate:** Use glue stick on the plate. Bed is 90 to 100 C.
- **Nozzle:** A standard nozzle is fine. No hardened steel needed.
- **Drying:** ASA soaks up water. Dry it before printing.
- **AMS:** Works with the AMS. The Bambu pages disagree about the AMS lite.
- **First layer:** If the first layer will not stick, turn the part fan off for the first 3 layers.
- **Cooling down:** Let the plate and print cool down before you take it off.

### By printer

- **P1P, A1 and A1 mini:** No door or lid. Bambu says ASA needs an enclosed printer.
- **X1E:** Chamber: Chamber heating is off by default for ASA. Keep the door and lid on.
- **H2D:** Chamber: The H2D heats its own chamber, which cuts warping. Keep it closed.

### Sources

- [wiki.bambulab.com/en/general/filament-guide-material-table](https://wiki.bambulab.com/en/general/filament-guide-material-table), read 6 December 2026 (door or lid, chamber, plate, nozzle, ams, cooling down)
- [wiki.bambulab.com/en/filament/abs_asa_pc](https://wiki.bambulab.com/en/filament/abs_asa_pc), read 6 December 2026 (door or lid, chamber, fresh air, plate, nozzle, drying, ams)
- [wiki.bambulab.com/en/filament-acc/filament/heat-creep](https://wiki.bambulab.com/en/filament-acc/filament/heat-creep), read 6 December 2026 (door or lid, plate)
- [wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing](https://wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing), read 6 December 2026 (door or lid, first layer)
- [wiki.bambulab.com/en/filament/beginner](https://wiki.bambulab.com/en/filament/beginner), read 6 December 2026 (drying)
- [wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide](https://wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/h2/manual/h2d-intro](https://wiki.bambulab.com/en/h2/manual/h2d-intro), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/a1/manual/faq](https://wiki.bambulab.com/en/a1/manual/faq), read 6 December 2026 (door or lid)
- [wiki.bambulab.com/en/a1-mini/manual/faq](https://wiki.bambulab.com/en/a1-mini/manual/faq), read 6 December 2026 (door or lid)

## PC

**PC: door closed, glue stick on.**

- **Door or lid:** Keep the door shut and the top lid on to hold the heat in.
- **Chamber:** A warm chamber stops warping. On a cold room, preheat the bed for 15 minutes.
- **Fresh air:** Print in a room with fresh air. Change the carbon filter on time.
- **Plate:** Use glue stick, not liquid glue. Bed is 100 to 120 C.
- **Nozzle:** A standard nozzle is fine. Skip the 0.2 mm nozzle.
- **Drying:** PC soaks up water fast. Dry it well before printing.
- **AMS:** Works with the AMS. Not on the AMS lite.
- **First layer:** If the first layer will not stick, turn the part fan off for the first 3 layers.
- **Cooling down:** Let the plate and print cool down before you take it off.

### By printer

- **P1P, A1 and A1 mini:** No door or lid. Bambu says PC needs an enclosed printer.
- **X1E:** Chamber: Chamber heating is on by default (60 C) for PC. Keep the door and lid on.
- **H2D:** Chamber: The H2D heats its own chamber, which cuts warping. Keep it closed.

### Sources

- [wiki.bambulab.com/en/general/filament-guide-material-table](https://wiki.bambulab.com/en/general/filament-guide-material-table), read 6 December 2026 (door or lid, chamber, plate, nozzle, ams, cooling down)
- [wiki.bambulab.com/en/filament/abs_asa_pc](https://wiki.bambulab.com/en/filament/abs_asa_pc), read 6 December 2026 (door or lid, chamber, fresh air, plate, nozzle, drying, ams)
- [wiki.bambulab.com/en/filament-acc/filament/heat-creep](https://wiki.bambulab.com/en/filament-acc/filament/heat-creep), read 6 December 2026 (door or lid, plate)
- [wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing](https://wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing), read 6 December 2026 (door or lid, first layer)
- [wiki.bambulab.com/en/filament/beginner](https://wiki.bambulab.com/en/filament/beginner), read 6 December 2026 (drying)
- [wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide](https://wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/h2/manual/h2d-intro](https://wiki.bambulab.com/en/h2/manual/h2d-intro), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/a1/manual/faq](https://wiki.bambulab.com/en/a1/manual/faq), read 6 December 2026 (door or lid)
- [wiki.bambulab.com/en/a1-mini/manual/faq](https://wiki.bambulab.com/en/a1-mini/manual/faq), read 6 December 2026 (door or lid)

## PA / Nylon

**PA: door closed, dry it first.**

- **Door or lid:** Keep the door shut and the top lid on to hold the heat in.
- **Chamber:** A warm chamber stops warping. On a cold room, preheat the bed for 15 minutes.
- **Fresh air:** Print in a room with fresh air.
- **Plate:** Use glue stick, not liquid glue. Bed is 90 to 120 C.
- **Drying:** Nylon soaks up water fast. Dry it well before printing.
- **First layer:** If the first layer will not stick, turn the part fan off for the first 3 layers.
- **Cooling down:** Let the plate and print cool down before you take it off.

### By printer

- **P1P, A1 and A1 mini:** No door or lid. Bambu does not recommend nylon on open frame printers.
- **X1E:** Chamber: Chamber heating is on by default (60 C) for PA. Keep the door and lid on.
- **H2D:** Chamber: The H2D heats its own chamber, which cuts warping. Keep it closed.

### Sources

- [wiki.bambulab.com/en/general/filament-guide-material-table](https://wiki.bambulab.com/en/general/filament-guide-material-table), read 6 December 2026 (door or lid, chamber, plate, cooling down)
- [wiki.bambulab.com/en/filament/beginner](https://wiki.bambulab.com/en/filament/beginner), read 6 December 2026 (drying)
- [wiki.bambulab.com/en/filament-acc/filament/heat-creep](https://wiki.bambulab.com/en/filament-acc/filament/heat-creep), read 6 December 2026 (door or lid, plate)
- [wiki.bambulab.com/en/filament/absgf_pa6gf](https://wiki.bambulab.com/en/filament/absgf_pa6gf), read 6 December 2026 (chamber, plate, fresh air)
- [wiki.bambulab.com/en/filament/asacf_pahtcf](https://wiki.bambulab.com/en/filament/asacf_pahtcf), read 6 December 2026 (chamber, plate, fresh air)
- [wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing](https://wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing), read 6 December 2026 (door or lid, first layer)
- [wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide](https://wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/h2/manual/h2d-intro](https://wiki.bambulab.com/en/h2/manual/h2d-intro), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/a1/manual/faq](https://wiki.bambulab.com/en/a1/manual/faq), read 6 December 2026 (door or lid)
- [wiki.bambulab.com/en/a1-mini/manual/faq](https://wiki.bambulab.com/en/a1-mini/manual/faq), read 6 December 2026 (door or lid)

## Carbon or glass fiber (CF/GF)

**CF/GF: hard nozzle, door closed.**

- **Door or lid:** Keep the door shut and the top lid on. Preheat the bed 15 minutes on a cold room.
- **Chamber:** A warm chamber stops warping. The H2D and X1E can heat the chamber themselves.
- **Fresh air:** Print in a room with fresh air. Wear gloves when you handle the parts.
- **Plate:** Use glue stick (liquid glue for ABS-GF). Bed is 80 to 120 C.
- **Nozzle:** Hardened steel nozzle only. 0.6 mm is first choice. No 0.2 mm nozzle.
- **Drying:** These soak up water. Dry them well before printing.
- **AMS:** Rough fibers wear the AMS path. Only Bambu PA-CF and PAHT-CF are listed as OK.
- **First layer:** If the first layer will not stick, turn the part fan off for the first 3 layers.
- **Cooling down:** Let the plate and print cool down before you take it off.

### Types that differ

- **PLA-CF** (names with `pla`): Door or lid: Treat it like PLA: open the door a little, or lid off, when the bed is over 45 C. Chamber: Keep the chamber cool. A hot chamber softens PLA early. Plate: Bed is 45 to 65 C. Glue stick is optional. Drying: Dry PLA-CF before use for clean prints. AMS: Only Bambu PLA-CF is listed as OK in the AMS series.
- **PETG-CF** (names with `petg`): Door or lid: Door shut is fine. If the bed is over 70 C or the room is hot, open the door or lift the lid. Chamber: PETG softens at about 60 to 80 C, so a very hot chamber can clog it. Plate: Not on the Cool Plate. Bed is 60 to 80 C. Drying: Dry PETG-CF before use for clean prints. AMS: Works with the AMS. Not recommended on the AMS lite.
- **ABS-GF** (names with `abs` or `asa`): Plate: Use Bambu liquid glue for ABS-GF. Bed is 90 to 100 C. Drying: ABS-GF and ASA-CF need dry filament.

### By printer

- **P1P, A1 and A1 mini:** No door or lid. Bambu says this filament is not recommended on open frame printers.
- **X1E:** Chamber: Chamber heating is on by default (60 C). Keep the door and lid on.
- **H2D:** Chamber: The H2D heats its own chamber, which cuts warping. Keep it closed.

### Sources

- [wiki.bambulab.com/en/general/filament-guide-material-table](https://wiki.bambulab.com/en/general/filament-guide-material-table), read 6 December 2026 (door or lid, chamber, plate, nozzle, ams, cooling down)
- [wiki.bambulab.com/en/filament/petcf_ppacf](https://wiki.bambulab.com/en/filament/petcf_ppacf), read 6 December 2026 (chamber, fresh air, plate, nozzle, drying)
- [wiki.bambulab.com/en/filament/absgf_pa6gf](https://wiki.bambulab.com/en/filament/absgf_pa6gf), read 6 December 2026 (plate, nozzle, drying, ams)
- [wiki.bambulab.com/en/filament/asacf_pahtcf](https://wiki.bambulab.com/en/filament/asacf_pahtcf), read 6 December 2026 (plate, nozzle, drying, ams, fresh air)
- [wiki.bambulab.com/en/filament/pla](https://wiki.bambulab.com/en/filament/pla), read 6 December 2026 (fresh air, nozzle, drying, ams)
- [wiki.bambulab.com/en/filament/beginner](https://wiki.bambulab.com/en/filament/beginner), read 6 December 2026 (drying)
- [wiki.bambulab.com/en/filament-acc/filament/heat-creep](https://wiki.bambulab.com/en/filament-acc/filament/heat-creep), read 6 December 2026 (door or lid, plate)
- [wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing](https://wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing), read 6 December 2026 (first layer)
- [wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide](https://wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/h2/manual/h2d-intro](https://wiki.bambulab.com/en/h2/manual/h2d-intro), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/a1/manual/faq](https://wiki.bambulab.com/en/a1/manual/faq), read 6 December 2026 (door or lid, nozzle)
- [wiki.bambulab.com/en/a1-mini/manual/faq](https://wiki.bambulab.com/en/a1-mini/manual/faq), read 6 December 2026 (door or lid, nozzle)

## PVA / support

**PVA: lid off, keep it bone dry.**

- **Door or lid:** Take off the top lid, or open the door, when the bed is over 45 C.
- **Chamber:** PVA is soft with heat, so keep the chamber cool.
- **Fresh air:** Print in a room with fresh air.
- **Plate:** Cool Plate is 35 to 45 C. PEI plates use 45 to 65 C.
- **Nozzle:** A standard nozzle is fine. No 0.2 mm nozzle.
- **Drying:** PVA must be bone dry before printing. Dry it at 80 C.
- **AMS:** Dry PVA works in the AMS. Keep it sealed with desiccant, under 20 percent humidity.
- **First layer:** If the first layer will not stick, turn the part fan off for the first 3 layers.
- **Cooling down:** Let the plate and print cool down before you take it off.

### Types that differ

- **Support PA PET** (names with `pa` or `pet`): Door or lid: Print it like PA: door shut and lid on. Drying: Support for PA/PET must be dried well. AMS: Not on the AMS lite. Use the AMS, or an external spool.
- **Support PLA PETG** (names with `petg`): Drying: Support for PLA/PETG must be dried before use. AMS: Fully compatible with all AMS types.
- **Support PLA** (names with `pla`): Drying: Support for PLA needs little drying. Store it dry. AMS: Fully compatible with all AMS types.
- **Support ABS** (names with `abs`): Door or lid: Print it like ABS: door shut and lid on. Drying: Dry Support for ABS before use. AMS: Not on the AMS lite. Use the AMS, or an external spool.

### By printer

- **P1P:** Open frame. There is no door or lid to manage.
- **A1 and A1 mini:** Open frame. There is no door or lid to manage. AMS: Bambu does not recommend PVA on the A series. The AMS lite lets it get damp.
- **X1E:** Chamber: Keep chamber heating off (0 C) for PVA. High heat can clog the nozzle.
- **H2D:** Chamber: With chamber heating off, the H2D runs in cooling mode and opens its vents.

### Sources

- [wiki.bambulab.com/en/general/filament-guide-material-table](https://wiki.bambulab.com/en/general/filament-guide-material-table), read 6 December 2026 (door or lid, chamber, plate, nozzle, ams, cooling down)
- [wiki.bambulab.com/en/filament-acc/filament/heat-creep](https://wiki.bambulab.com/en/filament-acc/filament/heat-creep), read 6 December 2026 (door or lid, plate)
- [wiki.bambulab.com/en/filament-acc/filament/pva-printing-guide](https://wiki.bambulab.com/en/filament-acc/filament/pva-printing-guide), read 6 December 2026 (ams, drying, plate)
- [wiki.bambulab.com/en/filament/support](https://wiki.bambulab.com/en/filament/support), read 6 December 2026 (fresh air, drying, ams, nozzle)
- [wiki.bambulab.com/en/filament/beginner](https://wiki.bambulab.com/en/filament/beginner), read 6 December 2026 (drying)
- [wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing](https://wiki.bambulab.com/en/filament-acc/filament/print-quality/warping-falling-off-collapsing), read 6 December 2026 (first layer)
- [wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide](https://wiki.bambulab.com/en/x1/manual/X1E-chamber-temp-guide), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/h2/manual/h2d-intro](https://wiki.bambulab.com/en/h2/manual/h2d-intro), read 6 December 2026 (chamber)
- [wiki.bambulab.com/en/a1/manual/faq](https://wiki.bambulab.com/en/a1/manual/faq), read 6 December 2026 (door or lid)
- [wiki.bambulab.com/en/a1-mini/manual/faq](https://wiki.bambulab.com/en/a1-mini/manual/faq), read 6 December 2026 (door or lid)

## Still need help?

If a tip looks wrong for your printer, check it against the Bambu Lab page linked under that material, then [open an issue](https://github.com/JesseWebDotCom/paddy/issues) and tell us the material, your printer model and the line you doubt.
