---
group: Use Paddy
order: 140
type: how-to
audience: user
---
# Region and units

Paddy shows temperatures in the unit people in your country use, and it picks that unit by itself. You can change each setting. It takes a minute.

## What Paddy picks for you

The server looks at its own time zone and finds the country. If it has no time zone setting, it uses the time zone of the machine it runs on, and then the language of that machine. Settings, Display shows the result, for example "Region: United States (detected from your time zone)".

From the country Paddy sets four things:

| Setting | United States | Germany | India |
|---|---|---|---|
| Temperature | °F | °C | °C |
| Clock | 12 hour | 24 hour | 12 hour |
| Date order | Month first | Day first | Day first |
| Cost currency | $ | € | ₹ |

Fahrenheit is also the default in Puerto Rico, Guam, the US Virgin Islands, the Bahamas, Belize, the Cayman Islands, Palau and Liberia. Everywhere else it is Celsius.

Lengths stay in millimeters and filament stays in grams. That is how printers and slicers talk. If you like ounces, turn on **Show weights in ounces**.

## Change it

1. Open the web app and choose Menu, **Display**.
2. Find **Region**. Pick your country from the list, or leave it on **Detect from the server**.
3. Under it, change **Temperature unit**, **Clock** or **Date order**. **Auto** means follow the region.

You'll know it worked when the numbers on the home screen change right away, on the web and on the Tab5.

The server decides. The Tab5 always uses the server's choice, so its Temperature and Clock rows say "from the server". A web browser follows the server too. If you pick a unit under **Sounds & units** on one device, only that device changes.

## Every number has its unit

Paddy writes the unit next to every temperature, such as 72°C or 162°F. All the limits are kept in degrees Celsius and are converted only to show them. A target you set in Fahrenheit goes to the printer in Celsius: 140°F becomes 60°C.

## When it is safe to reach in

Paddy treats under 40°C (104°F) as safe to reach in. It uses the hotter of the nozzle and the bed. If the printer does not report a temperature, Paddy acts as if it were hot.

| Temperature | What Paddy says |
|---|---|
| Under 40°C (104°F) | Remove the part, then clear the plate. |
| 40 to 45°C (104 to 113°F) | Wait for the plate to cool. |
| Over 45°C (113°F) | Do not touch inside, in red. |

The numbers move by 1°C before they change, so a line does not flicker at the edge.

## If the region is wrong

The server may sit in a data center or have no time zone set. Pick your country by hand in Settings, Display, **Region**. It takes effect at once.

## Still need help?

See [Settings](settings.md) for every option, or open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with your country and what Paddy showed.
