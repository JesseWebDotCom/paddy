---
group: Use Paddy
order: 115
type: explanation
audience: user
---
# What Paddy can do

This is the list of what Paddy does today, with the page that explains each one. Paddy is pre-1.0, and the [release notes](release-notes.md) say what has run on a real printer and what has only run in tests and the demo.

![Web app: light theme, PRINTING at 41 percent with time left and Ready by, a grid of four instruction cells, and Pause, Hold to stop and More](../img/web-home-printing-light.png)

*The same page in the light theme.*

## See the print

- **A front page with four swipe pages:** status, printer, print and camera. One big word names the state: PRINTING, WARMING UP, READY, DONE, FAILED, PAUSED. See [The front page](home-screen.md).
- **Time left and Ready by,** from the printer's own estimate. A correction learned from your prints is off until you turn it on.
- **Live temperatures** for the nozzle, bed and fans, marked cool, warm or hot.
- **The printer's own steps,** such as leveling the bed, while it warms up.
- **The camera** on printers where Paddy supports it, and a picture of the plate.
- **Filaments:** each AMS slot as a spool, with its type, color and how much is left, and a record of each tagged spool. See [Using Paddy](using-paddy.md#filaments).

## Know what to do next

- **Instruction slots** under the card: the door tip for the filament in use, a ventilation tip for ABS, ASA, PC and PA, **Do not touch inside**, and **Wait for plate to cool**.
- **Cool, warm and hot:** under 40°C (104°F), 40 to 45°C (104 to 113°F), and over 45°C (113°F). Lines that tell you to reach in show only when it is cool.
- **A clock screen** that moves its text so no pixel stays lit, and wakes with a touch.
- **Help:** a **?** on every screen opens a short lesson.

## Control it

- **Pause, resume, and Hold to stop** (a real hold, so a tap never stops a print).
- **Temperature presets** for each material, fan, speed, the chamber light, and move or extrude. See [Using Paddy](using-paddy.md#controls).
- **Taps and swipes** that never mix: a swipe never presses the button under it.

When your printer is in cloud mode, Paddy watches it and can switch the chamber light: the print shows large and the other controls are hidden. **Printer control** in the web settings changes that.

## Start prints

- **A library** of sliced files with plate pictures, time and weight. The picture comes from the file, or the model's MakerWorld cover if you allow it, or a drawing Paddy makes. See [Library and timelapse](library-and-timelapse.md).
- **A check before Start** that compares the file with your printer and filament, and **a queue** that asks if the plate is clear.
- **Find something to print:** QR codes for model sites, and a way to send a link or file from a phone. See [Print](printing.md).

![Web app: the Print page on the Library tab, a grid of sliced files with plate pictures, print time and weight](../img/web-screen-library-light.png)

*The Library shows a picture, time and weight for each file.*

## Get warned early

- **AI Watch** sends a camera picture to an AI you choose and warns you after two agreeing looks. It can turn the chamber light on so it can see. It works with [MaiPai Home](https://github.com/getmaipai/home), your own AI at home, or any OpenAI-compatible AI. See [Set up AI Watch](ai-watch.md).
- **Safety watch** needs no AI: two overheat checks, and the printer's own fault codes. See [Safety](safety.md).
- **Health** lists what Paddy checked before and during a print. See [Health](health.md).
- **MCP** lets an AI agent such as Claude look at the printer and camera too.

![Web app: PRINT FAILING in red with Spaghetti detected and Seen twice, a Stop the print row, and a red AI Watch triangle at the top right](../img/web-home-ai-error-light.png)

*AI Watch error on the web.*

## Get alerts

- **A message on your phone** when a print finishes, fails, runs out of filament or the printer goes offline, through ntfy, a web address or your browser. See [Alerts](alerts.md).
- **Tones** on every screen, with quiet hours. See [Status colors, sounds and poses](status-colors-sounds-and-poses.md).
- **Home Assistant** can show the printer through MQTT.

## Keep a record

- **History and statistics:** your last prints, print hours, success rate, and the last 7 and 30 days.
- **Maintenance reminders** by print hours, a **timelapse**, and **photos** at the end of a print. See [Library and timelapse](library-and-timelapse.md).

![Web app: the History page with prints, print time and success rate, and a list of prints marked Done or Stopped](../img/web-screen-history-light.png)

*History keeps your prints and your success rate.*

## Make it yours

- **Themes:** Dark (the default), Light and Auto.
- **Region and units:** temperatures, the clock, dates and currency follow your server's country. See [Region and units](region-and-units.md).
- **Any screen:** an M5Stack Tab5, an old phone or tablet, or a browser. See [Screens](screens.md).

## Still need help?

If something here is missing or does not match what you see, open an [issue](https://github.com/JesseWebDotCom/paddy/issues).
