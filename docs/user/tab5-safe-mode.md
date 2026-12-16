---
group: Use the Tab5
order: 158
type: explanation
audience: user
---
# Safe mode

If the Tab5 stops working and restarts by itself, it starts the next time in safe mode: the plain Pro theme, so a theme problem cannot keep it from starting. Your saved theme is not lost. You can switch back from the Display page.

## When safe mode starts

Safe mode starts after a real failure: the software stopped working, stopped responding, or a watchdog restarted the Tab5. Normal restarts never count. Powering it off and on, plugging in the USB cable, restarting from the screen and installing an update are all normal.

A power dip (a brownout) counts only when it happens three times in a row. A weak cable or a plug pulled by accident gives one now and then, and that should not push you into safe mode.

## What changes in safe mode

- The Tab5 shows the Pro theme for this start. Your saved theme is left alone.
- Nothing beeps for the first two minutes, and no tone plays twice, so a restart loop does not repeat the chime.
- Home never mentions safe mode and shows no extra button or message.

If it fails three starts in a row, the saved theme goes back to Pro for good. You can choose another one again.

## Go back to your theme

1. Tap **Settings**, then **Display**.
2. Tap **Back to** and the name of your theme, such as **Back to Detailed**.

The button shows only while the Tab5 is in safe mode.

![Tab5: the Display page in safe mode, with a Back to Detailed button under the Theme row, which shows Pro selected.](../img/tab5-v7-display-safe-mode.png)

*In safe mode the Display page offers your own theme back.*

If the Tab5 keeps restarting with Pro too, [open an issue](https://github.com/JesseWebDotCom/paddy/issues) and say what you were doing.

## See also

- [Choose a theme and appearance](tab5-themes.md)
- [Troubleshooting](troubleshooting.md)

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with what the Tab5 did before it restarted.
