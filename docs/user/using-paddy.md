---
group: Use Paddy
order: 120
---
# Using Paddy

Every screen has big buttons, and the dangerous ones ask before they act.

<figure class="shot">
<picture>
<source media="(prefers-color-scheme: dark)" srcset="../img/web-printing-dark.png">
<img class="shot" src="../img/web-printing-light.png" alt="Web app: front page during a print, with the progress ring, time left, a picture of the plate and the Pause, Stop and Details buttons">
</picture>
<figcaption>The front page during a print. Swipe the picture for the camera.</figcaption>
</figure>

## Home

- The ring shows how far along the print is. Next to it are the job name and the time left.
- The picture shows the model on its plate. Swipe it sideways for the live camera and the details. The dots under it show which page you are on.
- The bulb turns the printer's light on or off. It is lit when the light is on. The gear opens the Menu.
- **Pause** and **Stop** are on the left. **Details** is on the right, far from Stop.

## Help for beginners

Paddy shows the next step on the front page. When the printer is ready it says so in one line, and one big button names what to do: pick something to print, add a file, load filament, close the door, or see what to check. Under it a row of checks says whether the printer is connected, which filament is loaded, whether the door is closed and whether a notice is waiting. A check that is not fine says so, and tapping it opens a short moving card that shows how to fix it.

Every screen has a **?** button in the top right corner, and so does every pop-up. It opens a short moving lesson about that screen: what it is, how to read each number and color, and what to do and when. For example, on Filaments it explains what the percent left means and when to change a spool.

While you print, a step bar shows where you are (Pick, Check, Start, Watch, Done, Remove, Clear) with one sentence on what to do and why. A small tip appears when something is new or wrong, for a few seconds, and goes away for good once you have done the thing it teaches. **Menu**, then **Help**, lists every lesson. The first time you open Paddy it offers a two minute tour you can skip.

## Stopping a print

Tap **Stop**, then press and hold **Hold to stop** until it fills. A quick tap does nothing. Pause asks you to confirm first.

## Screen colors

A soft glow behind the screen changes with the printer's state: blue while printing, amber when paused or low on filament, red for a runout, green when done. The progress ring slides to each new value and pulses gently while printing. You can turn the glow, or all animation, off in **Menu, Display**. Animation also turns off by itself on devices set to reduce motion. Use that on an old tablet that feels slow.

## Controls

Use **PLA** or **PETG** for quick temperature presets. **Cooldown** turns the heaters off and asks first if a print is running.

## Filaments

<figure class="shot">
<picture>
<img class="shot" src="../img/web-filaments-light.png" alt="Web app: the Filaments screen with each AMS slot as a spool in its real color, with the type and percent left; slot 3 is low">
</picture>
<figcaption>Each slot shows its color, type and how much is left. Low spools get a badge.</figcaption>
</figure>

## Printer messages in plain words

When the printer reports a problem, Paddy shows Bambu Lab's own message in plain English with the code underneath, so you can search for it. A runout or a stop shows as a full-screen card with Resume and Cancel. Smaller notices, such as an AMS fan being blocked, show as a yellow **notice** button at the top of the Home screen. Tap it to read them all.

## Heating up

When the plate or the nozzle is heating before a print, the Home screen says so, for example "Heating the bed 50° of 60°", with a bar that fills as it warms. Both lines show when both are heating. When a heater reaches its target the line turns to "Bed ready" for 5 seconds and the finished tone plays once (not in quiet hours, and not when Sounds is off). The web app does this now; the Tab5 is being given the same.

## Plate cooling and finish times

While the plate or nozzle is above 45° and nothing is heating or printing, the Home screen shows a warning chip such as "Bed hot, 50°" (and "Nozzle hot, 120°"). It stays until the part is under 40°, then reads "Bed cool" for 8 seconds. The web app does this now; the Tab5 is being given the same.

When a print ends, the screen says how long until the plate is cool enough to take it off, and tells you when it is. Paddy learns from your last prints how much longer than the printer's estimate they usually take, and uses that for "Done at" once it has seen 3 prints. If the printer has not reported for more than 45 seconds during a print, the top of the Home screen says how long ago it last did.

## Activity and photos

**Menu, Activity** lists who paused, stopped or changed something, by the name of the screen they used. **Photos** shows a picture the camera took when a print finished, failed or ran out of filament (on printers whose camera Paddy supports). It keeps the last 60.

## Clean screen

**Menu, Clean screen** turns touch off for 30 seconds so you can wipe the display without pressing anything.

## Move and extrude

Open **Menu, Move & extrude** (or tap **Move** on the Home screen when idle). Pick a step of 1, 10 or 50 mm, then tap an arrow. The center button homes all axes. **Extrude** and **Retract** move filament by the same step. Moving is only allowed when the printer is idle, and the nozzle must be at least 170 degrees to extrude. Moving down toward the bed and homing both ask first.

## History and maintenance

**Menu, History** lists your last prints with how long they took and whether they finished, plus your total print hours and success rate. **Maintenance** counts print hours since you last did each job (cleaning the rods, lubricating the lead screws and so on) and marks what is due. Tap **Done** after you do one. The intervals are suggestions: check Bambu's maintenance guide.

## The screen saver

After the screen sits untouched (5 minutes by default) Paddy dims the screen and shows a big clock that moves to a new spot every 30 to 60 seconds, with "Tap to wake" under it. While a print runs, the print's progress shows too. After the **Screen off after** delay (30 minutes by default, or Never) the screen goes black. A touch only wakes the screen. It does not press a button.

The saver starts after the delay in every state: with a notice or a question up, on the done or failed screen, and when the printer is offline. Only the live camera during a print holds it off, because someone is watching. A touch wakes it.

## Notices close themselves

A message that needs no answer closes on its own, and a thin bar along the bottom edge shrinks with "Closes in 20 s" on it. A toast closes after 6 seconds, the "Want alerts about this print?" question after a minute, the done screen after a minute (it goes back to Ready), and the stop and confirm sheets after 30 seconds. A touch starts the count again. The question about the plate, a failed print and a runout wait for you: they never close alone, though the screen may still dim over them.

While a print is running or something needs you, the screen never goes black. A runout, a failed print, an open door or the "is the plate clear?" question wakes it by itself. Set the delays and the saver brightness in **Menu, Display**.

> [!NOTE]
> Why it moves: a screen that shows one picture for hours can keep a faint ghost of it. The Tab5 and most tablets have LCD screens, which recover. An OLED phone can wear for good, so keep the saver on if you leave one on a stand.

## Sounds

Paddy plays a different short tone for each event: a print started, finished, failed, paused, ran out of filament or is running low, the first layer and nearly done, the plate is cool, the printer went offline or came back, the door opened, a question for you, a screen was approved or refused, a wrong PIN, and a new printer firmware. In **Menu, Sounds and units** choose **Off** (mute), **Alerts** or **All taps**, and a volume of Low, Mid or High. Quiet hours keep only the error tones (failed, runout, door, a refused command).

## The light button

The home screen has a **Light** button. One tap turns the printer's chamber light on or off, and it shows which.

## A print that failed

A failed print gets its own screen with the printer's message and code. Tap **Dismiss** and it stays gone until the next print.

## Themes

In **Menu, Display**, choose Light (the default), Dark, or Auto, which follows your device on the web app. On the Tab5, Auto is light from 07:00 to 19:00 on the server's clock.

## What is not here yet

Loading and unloading filament is not built yet. You can start prints from Paddy (see [Print](printing.md)).

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) and say which screen you were on.
