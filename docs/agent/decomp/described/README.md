# Described functions (batch 23)

One page per code segment (`exe.md`, `game.md`, `frontend.md`, `tracksel.md`, ...): every
function of up to 100 instructions that had no name, with a description generated from its
code by `tools/re/describe.py`. **A description says what the code touches, not why.**

## Two counters

`python3 tools/re/funcs.py status` prints two percentages:

| Counter | Level in `symbols.toml` | Meaning |
|---|---|---|
| `descr%` | `described` or better | the code's effects are written down (generated, spot-checked) |
| `done%` | `understood` or better | the function's role in the game, arguments, effects and data are documented and checked |

On 2026-12-02: 1212 of 1871 functions described (64.8%), 213 understood (11.4%). The
mechanical entries of batch 22 (control-state handlers, object presets, race object types,
constructors, effect timers) were moved from `understood` to `described` so that `done%`
only counts real understanding.

## What a description contains

- size in instructions; the arguments (a0-a3) read before being written;
- calls, with the constant or address arguments seen (`AnimPlay(a1=24,a2=1,a3=25)`,
  `NodeTreeWalk(a1=&0x80027190)`); calls through a pointer; switches through a jump table;
  loops (backward branches or jumps);
- globals read and written (game state offsets shown as `state+0x...`, a few known globals by
  name);
- fields stored through an argument, also through a register copy of it (`a0+0x37C`), with
  the value when it is a constant;
- bits set or cleared on the racer flag words +0x31C, +0x320, +0x324.

Not in a description: conditions (which branch does what), values computed at run time,
fields read, stack arguments. Functions longer than 100 instructions are left for reading by
hand.

## How "real" functions are chosen

`funcs.py` also counts the code right after each return as a start, which often is the
middle of a function. `describe.py` only takes starts that are a call target, a word in a
pointer table (in any segment for the EXE, in the same overlay otherwise) or a stack frame
(`addiu sp,sp,-N`), and whose body ends with a return or a jump. 836 of the remaining
starts passed (up to 100 instructions); the rest stays unnamed.

## Checks done

- Facts of functions already read by hand are found again (`test_disc.test_describe_tool`).
- Two random samples (11 functions) were compared with their disassembly; they led to the
  fixes now in the tool (argument copies, address arguments in delay slots, switches,
  backward jumps). The constant tracking is per function and straight-line: a register set
  on one branch may be reported for a call on another.

## Using it later

- Names are neutral (`E_8002A5A8`, `G_800B1234`, `FE_...`, `TS_...`; tag = segment). When a
  function's role becomes clear, rename it in `symbols.toml`, set `subsystem` and level
  `understood`, and run `python3 tools/sync_symbols.py`.
- `python3 tools/re/describe.py batch --max 100 --apply` regenerates the pages and replaces
  every entry whose subsystem is `described` (renamed functions are kept, since their
  subsystem changes).
- `python3 tools/re/describe.py one GAME.BIN 0x800B17A4` describes any function, named or
  not; `describe.py sample 10` prints random described functions with their code.
- Good starting points to turn descriptions into understanding: functions that store into
  racer fields (`a0+0x...` on a racer), the menu overlays (FRONTEND, TRACKSEL, CHARSEL), and
  everything called by the control-state handlers.
