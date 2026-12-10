---
group: Use Paddy
order: 120
type: how-to
audience: user
---
# Using Paddy

Every screen has big buttons, and the dangerous ones ask before they act. This page covers the everyday things; [The front page](home-screen.md) explains the main screen in full.

![Web app: dark theme, PRINTING at 41 percent with time left and Ready by, a grid of four instruction cells, and Pause, Hold to stop and More](../img/web-home-printing-dark.png)

*The web front page during a print, in the dark theme.*

## Home

The front page has four pages you swipe between: status, printer, print and camera. The card at the top names the state and the time left, a grid of four instruction cells under it says what to do, and **Pause**, **Hold to stop** and **More** sit at the bottom. The bulb turns the printer's light on or off, and the gear opens the Menu. See [The front page](home-screen.md) for every state, the slots and the touch rules.

## Help for beginners

Paddy shows the next step on the front page. When the printer is ready it says so in one line, and one big button names what to do: pick something to print, add a file, load filament, close the door, or see what to check. Under it a row of checks says whether the printer is connected, which filament is loaded, whether the door is closed and whether a notice is waiting. A check that is not fine says so, and tapping it opens a short moving card that shows how to fix it.

Every screen has a **?** button in the top right corner, and so does every pop-up. It opens a short moving lesson about that screen: what it is, how to read each number and color, and what to do and when. For example, on Filaments it explains what the percent left means and when to change a spool.

While you print, a step bar shows where you are (Pick, Check, Start, Watch, Done, Remove, Clear) with one sentence on what to do and why. A small tip appears when something is new or wrong, for a few seconds, and goes away for good once you have done the thing it teaches. **Menu**, then **Help**, lists every lesson. The first time you open Paddy it offers a two minute tour you can skip.

## Stopping a print

Press and hold **Hold to stop** for about a second, until the ring fills. A quick tap does nothing. Pause acts at once, and **Resume** takes its place.

## Screen colors

The card at the top changes color with the state: blue while printing, amber when warming up, paused or when AI Watch has a warning, red for a failure or an error, and green when done. You can turn animation off in **Menu, Display**. Animation also turns off by itself on devices set to reduce motion. Use that on an old tablet that feels slow.

## Controls

Use **PLA** or **PETG** for quick temperature presets. **Cooldown** turns the heaters off and asks first if a print is running.

## Filaments

![Web app: the Filaments page with four AMS slots drawn as spools in their real colors, with type and percent left, and a Print tips button](../img/web-screen-filaments-light.png)

*Filaments shows each spool.*

Each slot shows its color, type and how much is left. Low spools get a badge. The spool in use is marked **In use**.

Paddy remembers each spool that has an AMS tag. It turns the tag's number into a short private id and keeps a small record on the server: when it first and last saw the spool, which slot it sat in, how many grams are left and how many prints finished on it. A spool seen for the first time in the last week, with no print yet, gets a **New** badge, and a notice says **Spool changed in slot N** when the id in a slot changes. A spool with no tag has no id, so Paddy cannot tell it from another one.

## Printer messages in plain words

When the printer reports a problem, Paddy shows Bambu Lab's own message in plain English with the code underneath, so you can search for it. A runout or a stop shows as a full-screen card with Resume and Cancel. Smaller notices, such as an AMS fan being blocked, show as a yellow **notice** button at the top of the Home screen. Tap it to read them all.

## Heating up

When the plate or the nozzle is heating before a print, the front page says **WARMING UP**, shows the heater that is still climbing with its target, and says when printing starts. When the printer names its own step, such as leveling the bed or cleaning the nozzle, the row says that step. When a heater reaches its target and holds it for two reports, the finished tone plays once (not in quiet hours, and not when Sounds is off).

## Plate cooling and finish times

Paddy takes the hotter of the bed and the nozzle. Under 40°C (104°F) is cool. From 40 to 45°C (104 to 113°F) is warm, and the page shows only **Wait for plate to cool**. Over 45°C (113°F) is hot, and the page shows **Do not touch inside** in red. Lines that tell you to reach in, such as **Remove the part** and **Clear the plate**, show only when it is cool and the printer reports both temperatures. See [Region and units](region-and-units.md).

**Ready by** is the printer's own estimate. A correction learned from your own prints is off until you turn on **Use my learned finish times** in **Menu, Display**. If the printer has not reported for more than 45 seconds during a print, the top of the front page says how long ago it last did.

## Activity and photos

**Menu, Activity** lists who paused, stopped or changed something, by the name of the screen they used. **Photos** shows a picture the camera took when a print finished, failed or ran out of filament (on printers whose camera Paddy supports). It keeps the last 60.

## Clean screen

**Menu, Clean screen** turns touch off for 30 seconds so you can wipe the display without pressing anything.

## Move and extrude

Open **Menu, Move & extrude** (or tap **Move** on the Home screen when idle). Pick a step of 1, 10 or 50 mm, then tap an arrow. The center button homes all axes. **Extrude** and **Retract** move filament by the same step. Moving is only allowed when the printer is idle, and the nozzle must be at least 170 degrees to extrude. Moving down toward the bed and homing both ask first.

## History and maintenance

**Menu, History** lists your last prints with how long they took and whether they finished, plus your total print hours, your success rate, and the prints and hours in the last 7 and 30 days. **Maintenance** counts print hours since you last did each job (cleaning the rods, lubricating the lead screws and so on) and marks what is due. Tap **Done** after you do one. The intervals are suggestions: check Bambu's maintenance guide.

![Web app: the History page with prints, print time and success rate, and a list of prints marked Done or Stopped](../img/web-screen-history-light.png)

*History keeps your prints and your success rate.*

## The clock screen

After the screen sits untouched, Paddy dims it and shows a big clock, the state and, during a print, the percent done and time left. The block of text moves to a new spot every minute or so. **Start the clock screen after** takes 1, 2, 5, 10, 15 or 30 minutes, or Never (5 by default), and a running print waits at least 10 minutes. After the **Screen off after** delay (30 minutes by default, or Never) the screen goes black. A touch wakes the screen and does not press a button.

It never starts over the live camera, a sheet, a message or an alert. A warning or an error tints it and says what to look at.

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

In **Menu, Display**, choose **Dark** (the default), **Light** or **Auto**. Auto follows the room: on the web app it follows your device, and on the Tab5 it uses the room's brightness seen through the front camera.

## What is not here yet

Loading and unloading filament is not built yet. You can start prints from Paddy (see [Print](printing.md)).

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) and say which screen you were on.
