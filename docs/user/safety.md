---
group: Use Paddy
order: 136
---
# Safety

Paddy is not a safety device. It can add one more pair of eyes on your printer, but it cannot replace a smoke alarm or a person nearby.

**Keep a working smoke alarm near the printer, and do not leave a printer running where you cannot reach it.**

## What Paddy watches for

Two kinds of checks run while your printer is on. Neither one sends the printer a command.

**Heat checks (no AI).** Paddy reads the printer's own temperatures every few seconds and raises a red alert when:

- the nozzle or the bed stays more than 15 degrees above its target for 30 seconds;
- a heater is above 60 degrees with its target at 0 and has not been cooling down for 10 minutes;
- a heater has a target and still has not reached it after 10 minutes (nozzle) or 30 minutes (bed);
- the printer itself reports a heater or temperature fault.

The alert says **Check the printer now** and why, for example "Nozzle 285° is 65° above target". It goes to the same places as your other alerts, and the print screen's top card turns red. Paddy never tells you to cut the power, because it cannot see what state the printer is in. Go and look.

**Smoke and flame (needs Print watch).** When [Print watch](print-watch.md) is on, its AI can answer **smoke** or **flame**. That answer counts as failing at once, with no second look needed. Paddy then looks again every 30 seconds for 5 minutes.

## What Paddy cannot do

- **A camera picture every few minutes is far too slow for a fire.** Even the 30 second looks are slow. By the time an alert reaches your phone, a fire can have grown.
- **The AI can miss smoke.** It can also see steam or dust and call it smoke. Treat an alert as a reason to look, not as proof, and treat a quiet Paddy as no promise at all.
- **Paddy cannot know the printer's real condition.** It only sees the numbers the printer reports. A broken sensor can report a normal temperature while the heater runs hot.
- **Paddy cannot turn anything off.** The only command Print watch can ever send is Pause, and only if you switched that on.
- **The air-quality sensor planned for the Tab5 is not a smoke alarm.** If it ships, it will show air quality in the room. It will not detect a fire.

## What you should do

1. Put a working smoke alarm near the printer, and test it each month.
2. Do not run the printer where you cannot reach it, such as when you are away from home or asleep in a closed-off part of the house.
3. Keep the area around the printer clear of paper, fabric and other things that burn.
4. Check Bambu Lab's recall and safety notices for your model. Some A1 printers were recalled for an electric shock and fire hazard, and the [CPSC notice](https://www.cpsc.gov/Recalls/2024/Bambu-Lab-Recalls-A1-3D-Printers-Due-to-Electric-Shock-and-Fire-Hazards) explains what to do. No P1S recall was found when this page was written, but check again, because notices change.

## Change the limits

The heat limits are the defaults in `safety.Config` in the Paddy source (`internal/safety/safety.go`). They are set to values that a normal printer never reaches. The fault codes Paddy understands are listed in `internal/safety/hms_issues.json`, each with where its wording comes from.

Next: [Print watch](print-watch.md) and [Alerts](alerts.md).

## Still need help?

If an alert looks wrong, open an [issue](https://github.com/JesseWebDotCom/paddy/issues). Say what the alert said and what the printer was doing. Never paste your access code.
