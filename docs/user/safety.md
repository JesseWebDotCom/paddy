---
group: Use Paddy
order: 136
type: explanation
audience: user
---
# Safety

Paddy is not a safety device. It can add one more pair of eyes on your printer, but it cannot replace a smoke alarm or a person nearby.

**Keep a working smoke alarm near the printer, and do not leave a printer running where you cannot reach it.**

## What Paddy watches for

Two kinds of checks run while your printer is on. Neither one sends the printer a command.

**Heat checks (no AI).** Paddy reads the printer's own temperatures every few seconds and raises a red alert when:

- the nozzle or the bed stays more than 15°C (27°F) above its target for 30 seconds;
- a heater is above 60°C (140°F) with its target at 0 and has not been cooling down for 10 minutes;
- a heater has a target and still has not reached it after 10 minutes (nozzle) or 30 minutes (bed);
- the printer itself reports a heater or temperature fault.

The alert says **Check the printer now** and why, for example "Nozzle 545°F is 117°F above target" (or 285°C and 65°C, in your unit). It goes to the same places as your other alerts, and the print screen's top card turns red. Paddy never tells you to cut the power, because it cannot see what state the printer is in. Go and look.

**Smoke and flame (needs AI Watch).** When [AI Watch](ai-watch.md) is on, its AI can answer **smoke** or **flame**. One picture never alerts: two agreeing looks within 30 seconds are needed, and while a print runs Paddy takes a new look every 10 seconds to get them. After the alert Paddy looks every 30 seconds for 5 minutes.

## Mechanical checks

These raise an orange alert. They tell you to look, and they never stop anything.

- **Print looks stuck.** The layer and the percent have not moved for 12 minutes while the printer says it is printing. The first layer gets 25 minutes, because it can sit still for a long time. A pause you chose never counts. A pause the printer made because of an error counts after an hour.
- **Nozzle is cooling.** While printing, the nozzle has been more than 25°C (45°F) below its target for a minute and is not heating back up. The heater may have failed.
- **Printer fault codes.** The printer reports its own codes. Paddy turns the common ones into one plain line: a clogged nozzle, tangled or empty filament, a toolhead or motor problem, a build plate it cannot find, and a failed homing or leveling. A code Paddy has no words for shows **Printer reported a problem** and the raw code, so you can look it up. The wiki page for a code is the source of its wording.
- **What the AI can add.** With AI Watch on, the AI can also say the toolhead is hanging loose or hit the print, the build plate is out of place, or the print was knocked loose.

## What Paddy can and cannot tell

Paddy can tell what the printer reports and what one camera picture shows. It cannot smell anything, it cannot tell whether a door is open or a window is shut, and it cannot measure the air in the room. It cannot tell why something happened either. A stuck print might be a clog, a jam, or a printer that is thinking. A cooling nozzle might be a failed heater or a failed sensor. An alert is a reason to look, never a diagnosis, and a quiet Paddy is not proof that all is well.

## What Paddy cannot do

- **A camera picture every few minutes is far too slow for a fire.** Even the 30 second looks are slow. By the time an alert reaches your phone, a fire can have grown.
- **The AI can miss smoke.** It can also see steam or dust and call it smoke. Treat an alert as a reason to look, not as proof, and treat a quiet Paddy as no promise at all.
- **Paddy cannot know the printer's real condition.** It only sees the numbers the printer reports. A broken sensor can report a normal temperature while the heater runs hot.
- **Paddy cannot turn anything off.** The only command AI Watch can ever send is Pause, and only if you switched that on.
- **The air-quality sensor planned for the Tab5 is not a smoke alarm.** If it ships, it will show air quality in the room. It will not detect a fire.

## What you should do

1. Put a working smoke alarm near the printer, and test it each month.
2. Do not run the printer where you cannot reach it, such as when you are away from home or asleep in a closed-off part of the house.
3. Keep the area around the printer clear of paper, fabric and other things that burn.
4. Check Bambu Lab's recall and safety notices for your model. Some A1 printers were recalled for an electric shock and fire hazard, and the [CPSC notice](https://www.cpsc.gov/Recalls/2024/Bambu-Lab-Recalls-A1-3D-Printers-Due-to-Electric-Shock-and-Fire-Hazards) explains what to do. No P1S recall was found when this page was written, but check again, because notices change.

## Change the limits

The heat limits are the defaults in `safety.Config` in the Paddy source (`internal/safety/safety.go`). They are set to values that a normal printer never reaches. The fault codes Paddy understands are listed in `internal/safety/hms_issues.json`, each with where its wording comes from.

Next: [Health](health.md) lists the everyday checks, [AI Watch](ai-watch.md) explains the AI looks, and [Alerts](alerts.md) says who hears about them.

## Still need help?

If an alert looks wrong, open an [issue](https://github.com/JesseWebDotCom/paddy/issues). Say what the alert said and what the printer was doing. Never paste your access code.
