---
group: Hardware and screens
order: 200
type: reference
audience: user
---
# Printers

Paddy was built on a Bambu Lab P1S and is tested on one. Other Bambu Lab models are in its table, but we haven't tried them.

| Printer | `PADDY_MODEL` | Status | Camera | Chamber sensor and door sensor |
|---|---|---|---|---|
| P1S | `P1S` | Tested | Yes | No, no. One light. |
| P1P | `P1P` | Untested | Yes | No, no. |
| A1 | `A1` | Untested | Yes | No, no. |
| A1 mini | `A1M` | Untested | Yes | No, no. |
| X1 Carbon | `X1C` | Untested | Not yet | Yes, yes. |
| X1E | `X1E` | Untested | Not yet | Yes, yes. |
| H2D | `H2D` | Untested | Not yet | Yes, yes. Two lights. Two nozzles aren't shown yet. |

## What the columns mean

- **Tested** means the author runs it on this model. **Untested** means the model is in Paddy's table, with what we know of it from the code, but nobody has run Paddy on it. It may work, partly work or not connect.
- **Camera: Yes** means Paddy can show the camera. The X1 and H2 cameras use a different method that Paddy doesn't support yet, so those screens say the camera isn't available.
- The screens hide what a model doesn't have. A P1S has no chamber sensor or door sensor, so Paddy doesn't show a chamber temperature or a door chip for it.

Other makers' printers, and Bambu Lab models not listed here, are not supported.

## Set your model

Set `PADDY_MODEL` (or `--model`) to the value in the table. The default is `P1S`. Files sliced for a different model are flagged by the [start check](library-and-timelapse.md#check).

## Tell us it works

Does your printer work? Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with the model, the firmware version and what you saw, so we can move it out of Untested. Please leave out your access code.

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with your model and firmware version.
