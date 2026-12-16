---
group: Use the Tab5
order: 155
type: how-to
audience: user
---
# Camera and wake when someone is near

The Camera page shows the printer's live picture, with a full screen view and a button for the chamber light. Separately, the Tab5 can use its own front camera to wake the screen when someone walks up. That one is off until you turn it on.

![Tab5: the Live view page with the camera picture and a LIVE tag, and Snapshot, Timelapse, Light and Full screen buttons.](../img/tab5-v7-camera.png)

*Live view: the camera picture is a sample image in this screenshot, not a real printer.*

## Watch the printer camera

1. Tap the camera icon at the bottom of the left rail.
2. Look at the picture. A red **LIVE** tag shows it is current.
3. Tap **Full screen** for a larger picture. A ring shows the percent done, with the nozzle and bed temperatures beside it.
4. Tap the icon at the top left to go back.

![Tab5: full screen camera with a progress ring at 42 percent, nozzle 215 C and bed 60 C beside it, and a pause button in the bottom bar.](../img/tab5-v7-camera-full.png)

*Full screen camera: tap the corner icon at the top left to go back.*

The picture in these screenshots is a sample image from the simulator, not a real printer.

The other buttons: **Light** turns the chamber light on and turns yellow while it is on. **Timelapse** opens the timelapse list. **Snapshot** is dimmed and view only for now.

## Wake the screen when someone is near {#wake-near}

<span class="tag untested">Untested</span> This has not been run on a real Tab5. The motion rules ran in tests on made-up pictures, and the screens ran in the simulator.

1. Tap **Settings**, then scroll to **More** and tap **Wake when near**.
2. Turn on **Wake when someone is near**.
3. Choose **Low**, **Medium** or **High** for the sensitivity.

The page says: "Uses the Tab5's front camera on the Tab5 only. Pictures are never saved or sent."

Once it is on:

- While the screen is off or on the clock screen, the Tab5 looks through the front camera about twice a second and works out how much of the view changed. Nothing else is read.
- A little motion lifts a dark screen to a dim glow, about 15 percent of full brightness.
- A touch lights the screen fully. So does a lot of motion at once, or motion that keeps going for about 4 seconds.
- With no motion for the **Start the clock screen after** time, a glowing screen goes dark again.
- A finished print, a failure, a runout and an open door still wake the screen.
- While the screen is on, the camera is off.

Low needs a big change in front of the Tab5. High notices a wave of the hand. Pick Low if a TV or a pet keeps waking the screen. **Test it** opens a live bar so you can walk in front of the Tab5 and watch it move. It shows no picture.

If the Tab5 says **Restart the Tab5 to start the camera**, power it off and on. If the camera cannot start at all, the **Wake when near** row is hidden. See [Privacy](privacy.md#front-camera) for exactly what the camera does and does not do.

## See also

- [Choose a theme and appearance](tab5-themes.md)
- [Dim the side columns](tab5-dimming.md)

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with what the screen did and what you expected.
