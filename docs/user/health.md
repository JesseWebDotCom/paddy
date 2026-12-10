---
group: Use Paddy
order: 137
type: how-to
audience: user
---
# Health

The Health page lists what Paddy can check about your printer, camera, filament and setup, with one line each on what is wrong and what to do. Open it from **Menu**, then **Health**. The small pulse icon in the top bar turns amber when something needs a look, and red when something should be fixed before the next print.

**Paddy is not a safety device.** Health finds ordinary problems early. Read [Safety](safety.md) for what it cannot do.

Each row has a dot. **Green** is fine. **Amber** needs a look. **Red** needs fixing before you print. **Gray** means there is nothing to check right now, or Paddy does not know.

## Camera and light

- **Camera.** Amber when no picture has arrived for 60 seconds, the same picture has been showing for 2 minutes, the picture is black, or it is very blurry. Paddy takes one picture a minute while a print runs and one every 10 minutes otherwise. It measures the picture with plain math. No AI is asked.
- **Light.** When the printer says its light is on, Paddy compares the camera picture with how bright the lit chamber looked before. Three dark checks in a row turn the row amber: "The printer says it is on but the camera sees dark." Check that the light works and nothing covers the lens.

## Your print

These rows come from [AI Watch](ai-watch.md), so they stay gray while it is off. Each is the AI's opinion from one picture.

- **First layer.** Looked at in layers 1 to 3: how well the filament sticks, gaps between lines, and blobs.
- **Plate clear.** Looked at before the print starts: is an object or debris already on the plate?
- **Build plate.** Looked at before the print starts: is a plate in, and does it look like the one the file was sliced for? Plates are hard to tell apart on a camera, so this is a low-confidence amber, "Check the build plate". It never says it is sure. The P1S has no plate sensor, so a camera is the only way Paddy can look at all, and the X1 and H2 models' own plate checks are the printer's, not Paddy's.
- **Part ready.** Looked at when the print ends: does the part look ready to take off? Let the plate cool first.

## Filament and printer

When a print is on its way, Paddy reads the file's filament list and compares it with what the AMS reports. Paddy assumes the file's filament 1 is AMS slot 1, filament 2 is slot 2, and so on.

- **Filament type.** Amber when a slot holds a different material than the job wants, such as "Slot 1 has PETG, the job wants PLA".
- **Filament color.** Amber only when both colors are known and far apart, such as "Slot 2 is blue, the job wants red".
- **Spools loaded.** Red when a slot the job needs is empty or missing.
- **Filament left.** Amber when the grams still needed are more than the spool has, from its remaining percent and its tag's weight. Spools without a tag report no weight, so Paddy says "unknown remaining" and leaves the row gray.
- **AMS humidity.** Amber when the AMS reports a dryness of 1 or 2 out of 5, where 5 is driest: "Dryness 2 of 5, filament may bubble".
- **Printer faults.** The printer's own fault codes in plain words, from the same list as [Safety](safety.md).

Paddy does not show whether the AMS is drying, because the printer's reports Paddy reads do not include it.

## Housekeeping

Printer offline, weak Wi-Fi (at or below -75 dBm), a Tab5 that has not checked in for 3 minutes, a printer firmware update, an AI that does not answer, and a server disk with less than 10% free.

## If a row stays amber

Fix what the row says, then open the page again. Rows refresh about once a minute.

## Still need help?

If a row is wrong, open an [issue](https://github.com/JesseWebDotCom/paddy/issues) and say what the row said and what was true. Never paste your access code.
