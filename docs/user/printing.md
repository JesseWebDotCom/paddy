---
group: Use Paddy
order: 100
type: how-to
audience: user
---
# Print from Paddy

Add a sliced file, check it against what is loaded in the AMS, and start it from any screen. It takes a few minutes the first time.

> [!WARNING]
> **This is the newest part of Paddy.** It follows the public notes on how Bambu Lab printers accept files and print commands. We built it for the P1S first and haven't tried it on other models. Watch the first layer of your first few prints, and tell us what you see in an [issue](https://github.com/JesseWebDotCom/paddy/issues). Printing with several colors from the AMS is the part we are least sure of.

## What you need

- A sliced file. In Bambu Studio, slice your model and choose **Export plate sliced file**. You get a `.gcode.3mf` file.
- The printer idle, with the plate clear.

## Add a file

1. In Paddy, open **Menu, Print**. On the Tab5, you can also tap **Library** on the front page.
2. Tap **Upload** and choose the file.
3. Paddy reads it and shows a plate picture, the print time, the filament it uses and how many objects are on the plate.

You'll know it worked when the file shows in the library with its picture and time. A file that wasn't sliced shows **Not sliced** and says to export it as `.gcode.3mf`. The limit is 200 MB per file. Files stay on the Paddy server, not on your phone. The Tab5 can't upload, so add the file from a phone or computer and it shows on the Tab5.

## Start a print

1. Tap the file. If it has several plates, pick one.
2. For each color, pick the AMS slot that holds it. Paddy suggests a slot with the same material. A single-color print can use the **Spool holder**.
3. Turn the options on or off: bed leveling, flow calibration, vibration compensation, layer inspection and a timelapse on the printer.
4. Tap **Start print**. Paddy runs the [start check](library-and-timelapse.md#check). Read it, make sure the plate is clear, and confirm. Below the check, a card may give a [print tip](materials.md) for the material, such as "PLA: crack the door open". Tap **Got it**, or **Don't show again for this material**.

Paddy sends the file to the printer if it isn't already there, and tells the printer to start. If something fails you get a plain message and nothing starts. You'll know it worked when the front page shows the print warming up. The cost under the time (filament and power) shows once you enter your prices in **Menu, Costs & timelapse**.

## Find a model, or send a link

Tap **Find something to print**. You see a QR code for MakerWorld, Printables, Thingiverse and Thangs. Scan one with your phone, pick a model and download its file. You can change the list of sites in the settings. Then add the file one of two ways:

- Open Paddy's `/send` page on your phone and choose the file.
- Paste a direct link ending in `.3mf`, `.stl` or `.gcode` under **Paste a link**. Links to model pages don't work, because the sites block downloads from other programs.

Paddy only downloads over https from the sites on your list, never from an address inside your home, and it stops files that are too large or aren't what they claim to be. Downloading never starts a print. An `.stl` is only a shape: slice it in Bambu Studio or Orca before it can print.

## See the model's page on MakerWorld

When a print came from MakerWorld, **Print details** in the web app shows a **View on MakerWorld** link under the print's name. Paddy takes the address from the print file itself: MakerWorld files carry a design id, and the model's author usually links the page in the description. The printer's own report carries no model number, so Paddy asks the printer for nothing more and fetches nothing from MakerWorld. A file with no such link, such as one you sliced yourself or one sent over the LAN from another model, shows no link. The Tab5 shows no link, because it has no browser. <span class="tag untested">Untested</span> Tried on one MakerWorld file from the author's printer, not on other models.

## Print a file already on the printer

Open **Print** and tap **On the printer**. Paddy lists the files it can see. It can't read them, so it can't check filament or show objects. You choose the spool yourself.

## Stop, pause and resume

Tap **Pause** and confirm. To stop, tap **Stop**, then press and hold **Hold to stop** until it fills. A quick tap does nothing.

## What is not here

Loading and unloading filament, a live 3D view of the print and a filament inventory. Electricity cost uses an average wattage you enter, not a measured number.

## Still need help?

If a print won't start, open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with the message Paddy showed and your printer model.
