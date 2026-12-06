# materials.json

Material-aware print tips for Paddy. Every fact comes from a Bambu Lab wiki page
(wiki.bambulab.com). Check the file with `python3 tools/materials_check.py`
(it runs in `make test`).

## Top level

| Field | Meaning |
| --- | --- |
| `version` | Always 1. |
| `fetched` | Date the pages were read (YYYY-MM-DD). |
| `note` | How to pick a material. |
| `order` | Order to test materials in. `cf-gf` comes first so it wins over the base material. |
| `materials` | Object keyed by material id: `pla`, `petg`, `tpu`, `abs`, `asa`, `pc`, `pa`, `cf-gf`, `pva-support`. |

## Picking a material

Lower-case the filament type string and split it on anything that is not a letter or digit.
A word in `match` hits when it equals one of those tokens. Walk `order` and take the
first material with a hit. "PETG-CF" gives `petg`, `cf`, so it lands on `cf-gf`.
Then apply, in this order, `default`, the first `variants` entry whose `match` hits,
and the `models` entry for the printer model code. Later layers replace whole fields.

## Material

| Field | Meaning |
| --- | --- |
| `name` | Name to show. |
| `match` | Lower-case tokens that select this material. |
| `default` | Every advice field (below). Written for an enclosed printer such as the P1S. |
| `models` | Overrides, keyed by `P1S`, `P1P`, `A1`, `A1M`, `X1C`, `X1E`, `H2D`. Only the fields that differ. |
| `variants` | Optional overrides keyed by name, each with its own `match`, for filament types that differ (Silk, Glow, PLA-CF, support types). |
| `source` | Pages used: `url`, `fetched` date, and `covers` (the fields the page backs). |
| `unverified` | Claims not found on a Bambu Lab page, each with `field`, `claim`, `why`, `verified: false`. They are not used in the advice. A field that is `null` in `default` must have an entry here. |
| `maintainer_notes` | Optional. Conflicts between Bambu pages and how they were settled. Not for people to read. |

## Advice fields

| Field | Shape |
| --- | --- |
| `door_lid` | `value`: `open` (door and lid fully open or off), `crack` (open the door a little or take the top lid off), `closed` (keep door and lid on), `off` (the printer has no door or lid), `unspecified`. `text`: one plain sentence. `bed_over_c` (optional): the advice applies when the bed target is above this temperature. |
| `chamber` | One sentence about chamber heat. |
| `ventilation` | `needed` (true or false) and `text`. |
| `plate` | `recommended`: list of plate names. `glue`: `required`, `advised`, `optional`, `not_recommended`, `unspecified`. `text`. |
| `nozzle` | `type`: `stainless` (standard nozzle is fine), `hardened` (hardened steel needed), `unspecified`. `text`. |
| `dry` | `needed`: `yes`, `recommended`, `no`. `temp_c` and `hours` for a convection oven (null when not needed). `hours_max` when Bambu gives a range. `text`. |
| `ams` | `value`: `works`, `not_recommended`, `no`, `unspecified`. `text`. |
| `first_layer_cooling` | One sentence. |
| `cooldown` | One sentence on letting the plate and print cool before removal. |
| `headline` | One line for the screen, at most 40 characters. |
| `details` | 2 or 3 short lines, each at most 70 characters. |

`headline` and `details` are written from the other facts, so they need no source of their own.

## Rules

- Plain words, American spelling, no em dashes, no emoji.
- Every non-null fact needs a source in the same material whose `covers` lists that field.
- A fact that cannot be sourced goes to `unverified`, never into a user-facing field.
