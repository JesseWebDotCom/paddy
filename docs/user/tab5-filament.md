---
group: Use the Tab5
order: 152
type: how-to
audience: user
---
# Check filament and humidity

The Filament page shows each spool in your AMS as a bar, how much is left, and how dry the air inside the AMS is. Use it before a long print to see whether the spool will last and whether the filament is dry enough.

![Tab5: the Filament page with spool bars for orange PLA, green PETG, blue PLA and an empty slot, and a card showing about 30 percent humidity, Dry.](../img/tab5-v7-filament.png)

*Filament: each bar is a spool, and the card shows the humidity inside the AMS.*

## Read the Filament page

1. Tap **Filament** on the left rail.
2. Look at the bars. Each bar is one slot. It is filled in the color of the filament, with the type and the percent left under it.
3. Tap a bar to see that slot on the card at the right: the type, the color name, whether it is in the nozzle, and the humidity.

The slot that feeds the nozzle has an outline, and the page says which one it is, such as "Slot 1 is in the nozzle".

## Read the humidity

The card shows a percent with a **~** in front, such as ~30%, and a word. The AMS does not report a true percent. It reports a dryness level from one to five, and Paddy turns that into a rounded percent. Treat it as a guide.

| Word | Percent | Color |
|---|---|---|
| Dry | 40 or less | normal |
| Good | 41 to 60 | normal |
| Humid | 61 to 75 | amber |
| Too humid | over 75 | red |

The right column on every page shows the same humidity. The four dots above it are your filament colors, one for each slot.

## Load and Unload

The **Load** and **Unload** buttons are dimmed. The card says "Not on the printer yet": Paddy shows them but does not send the command yet. Load and unload filament on the printer itself.

## See also

- [Read the Tab5 Home screen](tab5-home.md)
- [Materials](materials.md)

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) if a slot shows the wrong type or color.
