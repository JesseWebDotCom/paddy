---
group: Use the Tab5
order: 150
type: reference
audience: user
---
# Read the Tab5 Home screen

Home tells you what the printer is doing in one look: a big colored word, a picture of the printer, the button you most likely want, and one card at the bottom. This page names each part and each state. The pictures use the Pro theme in the Dark appearance.

![Tab5: Pro dark Home saying Printing in green, the part growing in the printer picture, Pause and Stop buttons, and a 42 percent progress card.](../img/tab5-v7-home-printing.png)

*Home during a print: the progress bar fills the bottom card, with the layer, the finish time and the time left.*

## The parts of Home

- **Left rail.** Home, Controls, Filament, Settings and Messages. The light and the camera are at the bottom. A red number on Messages counts the notices waiting.
- **Right column.** Nozzle, Heatbed, Humidity, Wi-Fi and Status. Tap a cell to open its page. The dots above Humidity are your filament colors. Status says All good, or Problem.
- **Title.** The state in a word, such as Printing or Paused. Its color follows the state: green is going well, amber needs a look, red needs you, and blue means cooling down. The word always says it too, so you never need the color alone.
- **Printer picture.** The part grows as the print goes. The nozzle tip and the bed take on a heat color as they warm, with a soft glow and short heat lines when they are hot. With Animations on, the tool head moves on the picture.
- **Buttons.** The main button changes with the state: Pause, Resume, Print Files, Cancel or Details.
- **Progress card.** The progress bar is the card. It fills as the print goes and shows the percent, the layer, when the print will be done, and the time left.

## Open the details sheet

The small **i** next to the title pulses when there is more to read. Tap it to open a sheet that says what is happening right now and what to do next.

![Tab5: the details sheet for Nozzle covered with Right now, What next and Nozzle and bed rows, and Got it and Error details buttons.](../img/tab5-v7-sheet-problem.png)

*Tap the small i next to the title to open the details sheet for a problem.*

1. Tap the **i**.
2. Read **Right now** and **What next**.
3. Swipe sideways for more pages: the print, the details, and the filament or AI Watch page when they apply.
4. Tap **Got it**. On a failure, **Error details** shows the printer's own message.

The sheet closes by itself after 30 seconds.

## The states

| State | What you see | Main button |
|---|---|---|
| Ready | Ready, with the last print at the bottom | Print Files |
| Preparing | A step list: Heatbed, Level, Clean, Nozzle, Print | Cancel |
| Printing | Printing, with the progress card | Pause |
| Paused | Paused in amber, with the card in amber | Resume |
| Problem | The problem in amber, a highlighted picture, and a Try this first row | Details |
| Cooling down | Cooling down, with Safe to touch soon | none |
| Failed | Print failed in red | Details |

Stop is next to Pause. It asks "Stop this print?" and needs you to hold **Hold to stop**, so a brush of the screen cannot end a print.

![Tab5: Pro dark Home saying Nozzle covered in amber with a highlighted printer picture, Details and Live view buttons, and a Clean the nozzle row.](../img/tab5-v7-home-problem.png)

*Home with a problem: the title turns amber or red and a Try this first row says what to do.*

![Tab5: Pro dark Home saying Paused in amber with a half-built part, Resume and Stop buttons, and an amber 42 percent progress card.](../img/tab5-v7-home-paused.png)

*Home when a print is paused: Resume is the main button and the card turns amber.*

A part is safe to touch below 40 °C (104 °F). Until then Home says so and shows how warm the bed still is.

## No build plate

AI Watch can look before a print starts. If it sees the heated bed with no plate on it, Home shows **No build plate** and says to put the plate back. This needs AI Watch to be set up. See [AI Watch](ai-watch.md).

## See also

- [Use Controls on the Tab5](tab5-controls.md)
- [Check filament and humidity](tab5-filament.md)
- [Choose a theme](tab5-themes.md)

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with a photo of the screen and what you expected.
