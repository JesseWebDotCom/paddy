---
group: Use the Tab5
order: 153
type: how-to
audience: user
---
# Choose a theme and appearance

The Tab5 has three themes (Pro, Playful and Detailed) and three appearances (Dark, Light and Auto). Theme changes the layout and the style. Appearance changes the brightness. Pro with Dark is the default.

![Tab5: the Display page with Appearance set to Dark, three Theme choices (Pro, Playful, Detailed), and the clock screen and screen off timers.](../img/tab5-v7-display.png)

*Display: pick Appearance and Theme here, plus when the clock screen starts and the screen turns off.*

## Change them

1. Tap **Settings** on the left rail, then **Display**. You can also tap **Theme** in Settings.
2. In the **Appearance** row, choose Dark, Light or Auto.
3. In the **Theme** row, choose Pro, Playful or Detailed.

The screen changes at once. The choice stays on this Tab5 and is kept when it restarts.

## The three themes

| Theme | What it looks like |
|---|---|
| Pro | Plain black and white with one accent color, like the stock Bambu screen. The default. |
| Playful | Peach and pink, round shapes and a mascot whose face follows what the printer is doing. |
| Detailed | The earlier, denser design: four instruction cells on the first screen and a **Hold to stop** button. |

![Tab5: Playful theme Home on a peach background with a smiling mascot, Pause and Stop buttons in pink, and a 42 percent progress card.](../img/tab5-v7-playful-home-printing.png)

*The Playful theme: the mascot's face follows what the printer is doing.*

![Tab5: Detailed theme Home with PRINTING and 42 percent in blue, the time left, four instruction cells, and Pause, Hold to stop and More buttons.](../img/tab5-v7-detailed-home-printing.png)

*The Detailed theme packs more onto the first screen.*

The **Glow by status** switch appears only with Detailed. **Animations** is in every theme. Turn it off for a still screen.

## Light appearance

![Tab5: Pro light Home saying Printing in green on a white page, the part growing in the printer picture, Pause and Stop, and a 42 percent card.](../img/tab5-v7-light-home-printing.png)

*The Pro theme in the Light appearance.*

## Let the room decide with Auto

<span class="tag untested">Untested</span> With **Appearance** set to **Auto**, the Tab5 goes dark in a dark room and light in a bright one. The Tab5 has no light sensor, so it uses its front camera as one. The rules ran in tests and the screens ran in the simulator. Auto has not been run on a real Tab5, and the brightness levels are guesses that need tuning.

![Tab5: the Display page with Appearance set to Auto, the note Follows the room light, and an Auto settings button.](../img/tab5-v7-display-auto.png)

*With Auto, the Tab5 follows the brightness of the room.*

1. Choose **Auto** in the Appearance row.
2. Tap **Auto settings**.
3. Turn **Auto brightness** on or off, and set the **Dark hours**.

How it works:

- The camera gives one number, how bright its picture is. Nothing else is read, and no picture is kept.
- The last five numbers are averaged, so a shadow or a flickering lamp changes nothing. The screen never switches twice within 2 minutes.
- **Auto brightness** lets the backlight follow the room too, never below 25 percent.
- If the camera cannot be used, Auto follows the clock: dark from 19:00 to 07:00 by your server's time zone. Change those hours under **Dark hours**.

If the page says **Restart the Tab5 to start the camera**, power it off and on. See [Privacy](privacy.md#front-camera) for what the camera does and does not do.

## See also

- [Dim the side columns](tab5-dimming.md)
- [Safe mode](tab5-safe-mode.md)

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) and say which theme and appearance you chose.
