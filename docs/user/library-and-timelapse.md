---
group: Use Paddy
order: 110
type: how-to
audience: user
---
# Library, queue and timelapse

Paddy keeps your sliced files, checks each one before it prints, lines up what comes next, lets you skip a failed object, and records timelapses. Here is what each part does.

![Web app: the Print page on the Library tab, a grid of sliced files with plate pictures, print time and weight](../img/web-screen-library-light.png)

*The Library shows a picture, time and weight for each file.*

## The library

The library holds the `.gcode.3mf` files you uploaded or fetched. They live in the server's data folder. Open **Menu, Print** to see them, upload more, or delete one. Adding a file never starts a print. To add and start one, see [Print](printing.md).

## Plate pictures

Each file gets the first picture it can have, in this order:

1. **The file's own picture.** The slicer saves a picture of the plate, with the model in its filament colors, inside the file. Paddy uses it unless it is blank.
2. **The MakerWorld cover.** If the file came from MakerWorld and has no usable picture, and **Look up pictures on MakerWorld** is on in **Menu, Display**, Paddy asks Bambu's public design service for the model's cover once and keeps it. It is on by default. Turn it off and Paddy never contacts the service.
3. **A drawing Paddy makes.** For a sliced file, Paddy draws the model or the printer's toolpath in the filament's color. A file with none of these has no picture.

The server converts each picture to a small JPEG once and keeps it, so lists load fast. While a print runs, the front page shows the plate picture the printer reports, never the MakerWorld cover, because the cover is the model's showcase and not the plate on the bed. The Tab5 shows the same pictures. See [Settings](settings.md#pictures).

## The start check {#check}

When you tap **Start print**, Paddy checks the file against your printer and says what it found in plain sentences, each with a next step. A **blocker** turns Start off. A **warning** lets you go on after you read it. Paddy checks:

- The printer is online and idle, and the plate you picked is in the file and was sliced.
- The printer model, the plate size and the nozzle size the file was sliced for.
- For each color, that the slot has filament, that the type and color match, and that the spool has enough left. The amount comes from the AMS tag, so it is an estimate.
- A warning for ABS or similar on a printer with no heated chamber, and for TPU through the AMS.

Some blockers, such as the wrong printer model or nozzle or too little filament, can be confirmed past by a person with full control. Others can't. A view-only screen can't start anything.

## Queue

Add a print to the queue from its sheet. When a print ends and files are waiting, Paddy asks **Is the plate clear?** on every screen. **Plate is clear, start it** starts the first waiting file. **Not yet** asks Paddy to stop asking. A waiting print never starts without that tap, unless you scheduled it.

## Schedule

You can set a queued print to start at a time you pick, or to finish by a time you pick. For a finish time, Paddy works back from the file's print time. You must confirm that the plate is clear and that you want it to start by itself. It starts only if the printer is idle at that time. If the printer stays busy for 30 minutes, Paddy skips it and notes that in the activity log. Scheduling is on the web app. The Tab5 can't schedule a queued print yet.

## Skip objects

If one object on a plate fails, open **More** during the print and tap **Skip part**. Tap the failed object on the plate drawing or in the list, then **Skip**. This needs the file in the library, because that is where the object positions come from. You can't skip every object: use Stop for that.

## Timelapse

Paddy has two kinds. They live on one screen, **Menu, Timelapse**, under two tabs.

![Web app: the Timelapse page with Pictures and Printer videos tabs and two recordings of 14 pictures each](../img/web-screen-timelapse-light.png)

*Timelapse lists your recordings.*


### Pictures Paddy takes

Turn on **Timelapse** in **Menu, Costs & timelapse**. During each print Paddy keeps the camera on and saves a picture at every new layer, at most one every 4 seconds and up to 800 per print. It keeps the last 5 recordings and plays them back as a video in the browser. This works on printers whose camera Paddy supports (see [Printers](printers.md)).

### The printer's own videos

Some printers record a video to their SD card when a print ends. The P1S writes an MP4 to a `timelapse` folder on the card. Paddy can download those videos so you can play or save them. Turn on **Download printer videos** in the video settings on the **Printer videos** tab. Paddy then fetches new videos when a print ends and at start-up, and **Fetch now** fetches on demand. You can set how long to keep them (7, 30 or 90 days, or forever; the default is 30) and a size limit (2, 10 or 50 GB, or none; the default is 2 GB). Paddy deletes the printer's own copy only if you turn on **Delete the printer's copy**.

The printer needs an SD card with a timelapse folder, and its own timelapse switched on (in Bambu Studio, or as a print option when you start from Paddy). If there is none, the tab says so in plain words. Each saved video has **Play** and **Save** buttons. The Tab5 lists and deletes picture recordings but can't play videos yet.

## Photos

When a print finishes, fails or runs out of filament, Paddy takes a camera picture on printers with a supported camera. **Menu, Photos** shows the newest ones, and Paddy keeps the last 60.

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with your printer model and what the screen said.
