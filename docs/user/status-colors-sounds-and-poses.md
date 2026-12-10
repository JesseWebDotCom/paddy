---
group: Hardware and screens
order: 220
type: reference
audience: user
---
# Status colors, sounds and poses

This page lists every color, sound and mascot pose Paddy uses to tell you what the printer is doing, on the web app and on the M5Stack Tab5. Both show the same states, with the same words. Read it when a color or a beep puzzles you.

We built this page from the code, not from a long run on a printer. Entries tagged <span class="tag untested">Untested</span> come from reading the code and we haven't watched them happen on a real device. The Tab5 screens in our pictures were drawn by the firmware's own simulator, not photographed. See [Screens](screens.md) for what we have run.

## Status colors

Paddy uses three signal colors and two accent colors. The exact value depends on the theme you picked in [Settings](settings.md).

| Color | Dark theme | Light theme | Used for |
|---|---|---|---|
| Green | #2FD27A | #17A65A | Good: online, ready, done, safe to touch |
| Amber | #F6B73C | #C47F00 | Care: paused, low filament, warm, a connection that is not fully healthy |
| Red | #FF5D52 | #D92D20 | Problem: offline, failed, a runout, too hot to touch, no Wi-Fi or no server |
| Orange (heat) | #FF8A1F | #E06A00 | A part that is heating up, and the "Busy" dot on the web app |
| Blue (cool) | #4AA8FF | #1A73D9 | A part that is hot but no longer being heated |
| Accent | #00AE42 (green) | #0A7AFF (blue) | The Printing pill and selected buttons |

### The Wi-Fi icon <span class="tag untested">Untested</span>

The Tab5 shows four small bars at the top left of the home screen. The number of bars is the signal strength. The color is the health of the whole chain: Wi-Fi, the Paddy server and the printer.

| Color | Where | What it means | What to do |
|---|---|---|---|
| Green | Tab5 home screen, top left | Everything is connected. | Nothing. |
| Amber | Tab5 home screen, top left | Something is partly working: the screen is reconnecting to the server, it needs to sign in, or the printer is not answering. | Wait a minute. If it stays amber, see [Troubleshooting](troubleshooting.md). |
| Red | Tab5 home screen, top left | There is no Wi-Fi, or the server can't be reached. | Check your Wi-Fi and that the server is running. See [Troubleshooting](troubleshooting.md). |
| Gray bars | Tab5 home screen, top left | The bars that are off. They show how much signal is missing. | Move the Tab5 closer to the router if only one or two bars are lit. |

Bars lit: 4 at a signal of -55 or stronger, 3 down to -67, 2 down to -78, 1 below that. Before the Tab5 has measured the signal, it shows 3. Tap the icon to open the Wi-Fi and server screen.

The web app shows a Wi-Fi icon at the top left in the same colors.

### The state word and the card color

The big word at the top left of the front page names the state, and the card takes its color. The words are the same on the web app and the Tab5. See [The front page](home-screen.md#the-states).

| Word | Color | What it means | What to do |
|---|---|---|---|
| PRINTING | Blue | A print is running. | Nothing. |
| WARMING UP | Amber | The printer is heating before the first layer. | Nothing, or Cancel. |
| READY | Gray | Nothing is printing. If a part is warm or hot, the card says Cooling down and the temperature. | Pick a print, or wait for the plate to cool. |
| PAUSED | Amber | The print is paused. | Tap **Resume**, or fix the problem the screen names. |
| DONE | Green | The print finished. | Take it off when the page says the plate is cool. |
| FAILED | Red | The print stopped with an error. The card shows the printer's own message. | Check the plate and nozzle, then print again. |
| CHECK PRINT | Amber | AI Watch has a warning: two agreeing looks. | Look at the print. |
| PRINT FAILING | Red | AI Watch has an error, or smoke or flame. | Go and look at the printer. |
| CHECK PRINTER | Red | A safety check found a heat problem or a printer fault. | Go and look at the printer. |
| FILAMENT RUNOUT, LOW FILAMENT | Red, amber | A spool ran out or is running low. | Load filament, then resume. |

The small icon at the top right is AI Watch. Green is watching and all is well, orange with a mark is a possible problem, a red triangle is a failing print, and gray with a slash means the AI did not answer. See [Set up AI Watch](ai-watch.md#what-each-icon-color-means).

### The status icon on the home screen

The big status word on the home screen has a small icon beside it. While a print runs, it is a printer with a nozzle that slides left and right. A flame means warming up, a check mark means done, a pause symbol means paused, and a dot means ready. The nozzle stops sliding if you turn **Animations** off in Settings, Display, or if your device asks for less motion.

### The instruction slots

The old safety bar is gone. The front page now has instruction slots under the card that say **Do not touch inside**, **Wait for plate to cool** and the reach-in lines, using three bands: cool under 40°C (104°F), warm 40 to 45°C (104 to 113°F), and hot over 45°C (113°F). Paddy takes the hotter of the nozzle and the bed, and treats a missing reading as hot. See [The front page](home-screen.md#warm-hot-and-cool).

## Sounds

Paddy plays a short tone for each event. Both the web app and the Tab5 use the same notes. We list the pitch of each note in hertz (Hz): a higher number is a higher note. Notes in a tone can overlap a little.

### Tones

| Sound | Where | What it means | What to do |
|---|---|---|---|
| Success: 659, 784, 988 Hz, about 0.5 seconds, rising | Web app, Tab5 | A print finished. Also a sample when you change Sounds or Volume, and the server's "test the speaker" button. | Take the print off when it is safe. |
| Warning: two 587 Hz beeps | Web app, Tab5 | Filament is running low, or you held **Stop** long enough to stop the print. | Check your spool. |
| Error: 330 Hz sliding to 247 Hz, falling | Web app, Tab5 | A command was refused or never arrived, or a wrong sign-in. | Read the message on screen and try again. |
| Tap: one 1200 Hz tick, very quiet | Web app, Tab5 | A button press. Plays only on **All taps**. | Nothing. |
| Started: 523, 659, 784 Hz, rising | Web app, Tab5 | A print started. | Nothing. |
| Paused: 698 Hz then 523 Hz, falling | Web app, Tab5 | The print paused with no error. | Resume when you are ready. |
| Failed: 392, 330, 262 Hz, falling in three steps | Web app, Tab5 | The print failed. | Check the plate and nozzle. |
| Runout: two 294 Hz beeps then a low 220 Hz | Web app, Tab5 | The filament ran out, or another error paused the print. | Load filament or fix the error, then resume. |
| First layer: 784 Hz then 988 Hz | Web app, Tab5 | The first layer is done (layer 2 reached). | Nothing. |
| Nearly done: two 880 Hz beeps then 1047 Hz | Web app, Tab5 | The print is at 95 percent, or at 50 percent or more with 5 minutes or less left. | Get ready to collect it. |
| Cooled: a six-note jingle, 784 up to 1568 Hz | Web app, Tab5 | The plate cooled to 40 degrees C or less after a finished print (never after a failed one). | Take the print off. |
| Offline: 440 Hz then 330 Hz, falling | Web app, Tab5 | The printer went offline. | See [Troubleshooting](troubleshooting.md). |
| Online: 330 Hz then 440 Hz, rising | Web app, Tab5 | The printer is back, or the Tab5 got events again after an outage. | Nothing. |
| Door: three 466 Hz beeps | Web app, Tab5 | The door was opened. | Close it if the printer is busy. |
| Ask: 659, 784, then 659 Hz | Web app, Tab5 | A question for you: "Is the plate clear?" before a queued print, or another screen wants to join. | Answer the question on screen. |
| Pair OK: 784, 988, 1175 Hz, rising | Web app, Tab5 | This screen was approved to join. | Nothing. |
| Pair refused: 392 Hz then 294 Hz, falling | Web app, Tab5 | This screen was refused or the request timed out. | Ask for a new code. |
| Wrong PIN: two 277 Hz beeps, low | Web app, Tab5 | The PIN you typed was wrong. | Try again. |
| Update: 880 and 1175 Hz, two times | Web app, Tab5 | A newer printer firmware is available. | Open the notices screen. |

On the web app a sound plays only after you have touched the page once, because browsers block sound before that. We haven't confirmed every tone on a real Tab5 speaker. We did run the sounds on the author's unit (see [Screens](screens.md)).

### Mute, volume and quiet hours

Open **Settings**, then **Sounds & units**. This is the same screen on the web app and the Tab5. See [Settings](settings.md) and [the Tab5 guide](tab5-guide.md).

| Setting | Choices | What it does |
|---|---|---|
| Sounds | Off, Alerts, All taps | Off is mute. Alerts plays every printer event. All taps adds a tick on every button. The default is Alerts. |
| Volume | Low, Mid, High | Plays at 35, 65 or 100 percent. On the Tab5, the speaker's own level also steps up. Changing it plays a sample. The default is Mid. |
| Quiet hours | On or off, From and To hours | Inside the window only the error tones play: Error, Failed, Runout and Door. Everything else is silent. The window can cross midnight, and the default is 22:00 to 07:00. |

The Tab5 can't tell if it is in quiet hours until it has heard the time from the server. Until then, the sounds play as usual.

## Poses

The mascot, Paddy, appears in a pose that matches the screen. We keep twelve poses in `brand/poses`. The Tab5 asks the server for a pose by name. <span class="tag untested">Untested</span>

| Pose | When it shows |
|---|---|
| Ready | The printer is idle: a wave. |
| Printing | A print is running. We drew it, but the printing screen does not show it yet. |
| Finished | A print is done: a cheer. |
| Failed | A print failed: worried, hands at its cheeks. |
| Hot | The printer is hot. Not used on a screen yet. |
| Offline | The printer or the server is offline: a pulled plug. |
| Connecting | The screen is looking for the server. |
| Updating | An update is installing. |
| Camera | The camera screen. |
| Filaments | The filaments screen. |
| Sleeping | The screen saver, including the dim glow Wake when someone is near gives a dark screen. |
| Empty library | The library has no files yet. |

There is no pose for Paused. The paused screen keeps the built-in mascot. The mascot poses are new, and we are still placing them on screens, so a screen may not match this table yet.

## Still need help?

If a color or a sound doesn't match this page, open an [issue](https://github.com/JesseWebDotCom/paddy/issues) and say which screen, what you saw or heard, and what the printer was doing.
