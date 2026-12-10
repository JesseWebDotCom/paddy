---
group: Use Paddy
order: 118
type: explanation
audience: user
---
# The front page

The front page tells you in one look what the printer is doing and what to do next. It works the same on the Tab5 and in the web app, and there are four pages you swipe between.

![Tab5: dark theme, PRINTING in blue, 42 percent, time left and Ready by, a grid of four instruction cells, and Pause, Hold to stop and More buttons](../img/tab5-printing-dark.png)

*The front page during a print, in the dark theme, which is the default.*

## The four pages

Swipe sideways, tap a dot at the top, tap an edge arrow, or press the arrow keys. The dots show where you are.

| Page | What it shows |
|---|---|
| 1. Status | The state, the time left, the percent done and what to do next. |
| 2. Printer | The printer drawn with nozzle and bed temperatures marked cool, warm or hot, the light, the speed, the part fan and the layer. |
| 3. Print | The picture of the plate, the model's name, filament, layers, and when it will be done. |
| 4. Camera | The live camera picture. |

![Tab5: the printer page with a printer drawing, nozzle 215 C and bed 60 C marked hot, Light off, and speed, part fan and layer rows](../img/tab5-page-printer.png)

*Page 2 shows the printer, the live temperatures, the light and the speed.*

![Tab5: the print page with the plate picture of the model, its name, plate, filament, layers, parts and when it will be done](../img/tab5-page-print.png)

*Page 3 shows what is printing and when it will be done.*

Pause, Hold to stop and More stay at the bottom of every page.

## The states

The big word at the top left names the state, and the color of the card matches it. Blue is printing, amber is warming up, paused or a warning, red is a failure, and green is done.

| State | Word | When you see it |
|---|---|---|
| Printing | PRINTING | A print is running. |
| Warming up | WARMING UP | The printer is heating before the first layer. Cancel replaces Pause. |
| Ready | READY | Nothing is printing. |
| Cooling down | READY, Cooling down | Nothing is printing and a part is still warm or hot. |
| Paused | PAUSED | You paused, or the printer did. Resume is the main button. |
| Done | DONE | A print finished. |
| Failed | FAILED | A print stopped with an error. The card shows the printer's own message. |
| Check print | CHECK PRINT | AI Watch has a warning (two agreeing looks). See [AI Watch](ai-watch.md). |
| Print failing | PRINT FAILING | AI Watch has an error (three agreeing looks), or smoke or flame. |
| Check printer | CHECK PRINTER | A [safety check](safety.md) found something, such as a hot nozzle. |
| Filament | FILAMENT RUNOUT, LOW FILAMENT | A spool ran out or is running low. |

![Tab5: dark theme, WARMING UP in amber with the nozzle at 215 C, the printer's own step Leveling the bed, four instruction cells, and Cancel and More](../img/tab5-warming.png)

*Warming up: the page shows the heater that is climbing and the printer's own step.*

![Tab5: READY with the plate at 42 C in amber, Cooling down, a Wait for the plate to cool cell, a Pick a file to print cell, and Library, Filaments and More](../img/tab5-ready-warm.png)

*Warm, 40 to 45 C (104 to 113 F): only the amber wait line shows, and no line tells you to reach in.*

![Tab5: DONE in green at 100 percent, a Remove the part row and a Clear the plate row, and Print again, Library and More buttons](../img/tab5-finished.png)

*A finished print on a cool plate: Paddy asks you to remove the part.*

![Tab5: CHECK PRINT in amber with Possible spaghetti, a Pause and check row, an AI Watch saw a problem row, and an orange Pause button](../img/tab5-warning.png)

*AI Watch warning: two agreeing looks found a possible problem.*

![Tab5: dark theme, FAILED in red at 42 percent with The nozzle is clogged, a Wait for the plate to cool row, and Print again, Library and More buttons](../img/tab5-error.png)

*A print that failed, with the printer's own message.*

## The instruction slots

Under the card is a grid of four text cells, two across and two down. Each cell has an icon, a bold line and a small line. No two cells say the same thing: a repeat is replaced by the filament, the layer, the printer's step or a cooling line. Paddy only says what the printer can report. It does not claim to know the air in the room or whether a door is open.

| Cell | What it holds |
|---|---|
| Top left | The main thing to do: the door tip, **Pause and check**, **Stop the print**, **Remove the part**, **Pick a print**, or **Printing starts soon**. An AI Watch alert replaces only this cell. |
| Top right | A second tip, the printer's own step, an AI Watch notice, or the filament in use. |
| Bottom left | The safety line, **Do not touch inside** with the live temperature, or **Wait for plate to cool**. |
| Bottom right | The AI Watch line, the filament in use, or the layer. |

| Line | When | What it says |
|---|---|---|
| Door tip | Printing PLA or PETG | **Open door a little**, "PLA likes cool air". |
| Door tip | Printing ABS, ASA, PC, PA, or a carbon-fiber PET or nylon | **Keep door closed**, "ABS likes warm air". |
| Ventilation | Printing ABS, ASA, PC or PA | **Ventilate the room**, "ABS gives off fumes". |
| Do not touch | Anything hot | **Do not touch inside**, "Nozzle is 215°C" (or 419°F, in your unit). |
| Wait to cool | After a print, while warm or hot | **Wait for plate to cool**, with the minutes left or "It is still too hot". |
| Reach in | Only when cool | **Remove the part**, **Clear the plate**, **Pick a print**, **Safe to touch**. |
| AI Watch | AI Watch is on | **AI Watch is on**, **AI Watch saw a problem**, **AI sees a failure**, **Can't reach the AI**. |

### Warm, hot and cool

Paddy takes the hotter of the bed and the nozzle. If the printer does not report one of them, Paddy treats it as hot.

| Reading | Name | What you see |
|---|---|---|
| Under 40°C (104°F) | Cool | The reach-in lines. |
| 40 to 45°C (104 to 113°F) | Warm | Only **Wait for plate to cool**, in amber. |
| Over 45°C (113°F) | Hot | **Do not touch inside**, in red. No line tells you to reach in. |

A reading must move 1°C (1.8°F) past an edge before the band changes, so a line never flickers. Both readings must be present and the printer online before Paddy shows any reach-in line.

![Web app: READY with the plate temperature in gray, Cooling down, an amber Wait for plate to cool row, and a Pick a print row](../img/web-home-ready-warm-light.png)

*Warm, 40 to 45 C (104 to 113 F): the page shows only the amber wait line.*

![Tab5: READY with the nozzle at 80 C in red, Ready for your next print, and Wait for the plate to cool and Do not touch inside cells](../img/tab5-ready-hot.png)

*Hot, over 45 C (113 F): the page names the hotter part and asks you to wait.*

### The filament comes from the printer

Paddy reads which spool the printer is using, from the active AMS slot or the external spool, and picks the door tip from its material. If no slot is marked active, it uses the filament list in the job's file, and then the job's own temperatures. When these disagree, the stricter material wins. The tip stays for 60 seconds after the reading changes so it does not jump, and it never disappears when the slot is briefly unknown. **Details** says where the tip came from.

![Web app: PRINTING in ABS with cells for Keep door closed, Ventilate the room, Do not touch inside at 500 F, and ABS in slot 1](../img/web-home-printing-abs-light.png)

*An ABS print: the door tip changes to keep the door closed.*

### The printer's own step

While the printer prepares, the row says its own step, such as **Leveling the bed** or **Cleaning the nozzle**, when the printer names one. A step Paddy has no words for shows as **Working**.

## Buttons and sheets

- **Pause** pauses at once. **Resume** takes its place.
- **Hold to stop** needs a press of about 1.2 seconds, with a ring that fills. A quick tap does nothing.
- **More** opens a sheet with Skip part (when the file has parts), Details, Controls, Filaments and Help.
- Tap the nozzle or bed temperature on the printer page to open the **temperature sheet**: pick a material preset (Off, PLA, PETG, ABS, ASA, TPU, or the print's own job temperature) or step the number, then tap **Set**. The sheet shows the allowed range.

![Tab5: the Nozzle temperature sheet with Off, PLA, PETG, ABS, ASA and TPU presets, a minus and plus stepper at 240 C, and Cancel and Set buttons](../img/tab5-temperature-sheet.png)

*The temperature sheet: tap a material preset or step the number, then tap Set.*

## Taps and swipes

A press that moves less than 10 pixels and lifts within 450 milliseconds is a tap. A press that moves 12 pixels or more is a swipe, and a swipe never presses the button under it. A page turns when you drag a quarter of the screen width, or flick fast enough. Two taps within a quarter of a second count once. The first touch on a dark or sleeping screen only wakes it.

## Themes

Pick **Dark**, **Light** or **Auto** in Menu, Display. Dark is the default. Auto follows the room: on the web app it follows your device's setting, and on the Tab5 it uses the room's brightness seen through the front camera.

![Web app: dark theme, PRINTING at 41 percent with time left and Ready by, a grid of four instruction cells, and Pause, Hold to stop and More](../img/web-home-printing-dark.png)

*The web front page during a print, in the dark theme.*

![Web app: light theme, PRINTING at 41 percent with time left and Ready by, a grid of four instruction cells, and Pause, Hold to stop and More](../img/web-home-printing-light.png)

*The same page in the light theme.*

## The clock screen

After the screen sits untouched, it shows a big clock, the state and the percent done. The block of text moves to a new spot every minute or so, so no pixel stays lit. **Start the clock screen after** takes 1, 2, 5, 10, 15 or 30 minutes, or Never (5 by default), and a running print waits at least 10 minutes. It never starts over the camera, a sheet, a message or an alert. A warning tints it amber and says what to look at. A touch wakes it and presses nothing.

![Tab5: the clock screen, mostly black, with the time, COOLING DOWN in blue, the nozzle temperature and the words Tap to wake in the top left](../img/tab5-saver.png)

*The clock screen keeps the screen quiet and shows the state.*

![Tab5: the same clock screen with its block of text moved toward the middle of the screen, still showing the time and COOLING DOWN](../img/tab5-saver-moved.png)

*The block moves a little every minute so no pixel stays lit.*

## Region and units

Temperatures, the clock and dates follow the country of your server, and you can change each one. See [Region and units](region-and-units.md).

![Tab5: dark theme, PRINTING at 42 percent with Ready by shown on a 24 hour clock and the nozzle at 419 F](../img/tab5-units-f-24h.png)

*Units follow the server's region: this one is set to Fahrenheit and a 24 hour clock.*

## Finish times

The screen shows the printer's own estimate for **Ready by**. A learned correction, from the last 10 finished prints of 20 minutes or more, is off until you turn on **Use my learned finish times** in Menu, Display. It needs at least 5 prints and is never applied in the last 20 minutes.

On a phone, the page is drawn for a wide screen, so hold the phone sideways.

![Paddy's web app on an iPhone held sideways: CHECK PRINT in amber with Possible spaghetti from AI Watch](../img/frame-iphone-ai-warning.svg)

*An AI Watch warning on an iPhone held sideways, drawn from the demo.*

## Still need help?

If a line on the front page looks wrong, open an [issue](https://github.com/JesseWebDotCom/paddy/issues). Say what it said and what the printer was doing.
