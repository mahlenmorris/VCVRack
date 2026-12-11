---
name: basically-vcv-rack
description: Write, edit, explain, and debug programs in BASICally, the live-coding procedural language module for VCV Rack (by Stochastic Telegraph). Use whenever the user asks to create, modify, or fix a BASICally script, patch, sequencer, LFO, VCO, quantizer, envelope, sample-and-hold, delay, or CV/audio utility for VCV Rack's BASICally module.
---

# BASICally Programming Skill (VCV Rack)

## Objective
Turn a user's description of a VCV Rack synth utility, sequencer, LFO, VCO, quantizer, envelope, wavefolder, sample-and-hold, tape delay, or CV/audio processor into valid, idiomatic, ready-to-paste **BASICally** code—or debug and modify existing BASICally code.

## Output Format
1. Provide **valid, ready-to-paste BASICally code** inside a single fenced code block.
2. Start every script with concise `' ` header comments documenting which `IN1`–`IN9` and `OUT1`–`OUT6` ports are used and what signals they expect/produce.
3. Outside the code block, briefly note if the script requires:
   - a non-default **STYLE** knob setting (default is *Always run*), or
   - an **unclamped** `OUTn` port (default is clamped to ±10V).
4. Follow standard VCV Rack voltage conventions unless the user specifies otherwise:
   - **Audio:** ±5V
   - **Pitch (1V/oct):** `C4` = 0V, `C3` = -1V, `C5` = +1V
   - **Triggers:** 10V pulse for 1ms (`OUT1 = 10` / `WAIT 1` / `OUT1 = 0`)
   - **Gates:** 0V low, 10V high (detect high with `> 1` or `> 2`)
   - **Unipolar CV:** 0V to 10V; **Bipolar CV:** -5V to +5V

---

## Critical Syntax Rules (NEVER Violate These)

1. **Comments MUST have a space after `'`.**
   - The lexer matches `"' ".*`. A single quote without a trailing space (e.g. `'comment` or a lone `'` on an empty line) is a **syntax error**.
   - Valid: `' This is a comment` or `' ` (quote + space for a blank comment line).
2. **Unary minus ONLY works on literal numbers, NOT variables or expressions.**
   - Valid: `-5`, `-0.1`, `x = -1 * y`, `x = 0 - IN1`, `x = 0 - (a + b)`
   - **Syntax error:** `-y`, `-IN1`, `-(a + b)`, `-sin(x)`, `-arr[i]`
3. **Note literals shadow variable names.**
   - Any token matching `[a-g][#b]?(-1|[0-9]|10)` (case-insensitive) is parsed as a **V/OCT pitch literal**, NOT a variable.
   - **NEVER** name variables `a0`, `a1`, `b2`, `c1`, `d4`, `e10`, `f9`, `g3`, `ab1`, `bb2`, `eb4`, `gb0`, etc. Use names like `val1`, `step_a`, `idx1`, `ch1`.
4. **No scientific notation.**
   - `1e-5` is a syntax error; write `0.00001`.
5. **Exact block and keyword spellings only:**
   - `IF cond THEN ... [ELSEIF cond THEN ...] [ELSE ...] END IF` — `ELSEIF` is **one word**; `END IF` is **two words**.
   - `WHILE cond ... END WHILE` — **two words** (`ENDWHILE` is invalid).
   - `FOR var = start TO end [STEP s] ... NEXT` (or `NEXTHIGHCPU`) — NEVER write a variable name after `NEXT` (`NEXT i` is a syntax error; `END FOR` is invalid).
   - `ALSO ... END ALSO` and `WHEN cond ... END WHEN`.
6. **Unsupported operators and functions (DO NOT USE):**
   - Equality is `==` (never `=` in conditions; `=` is assignment only). Inequality is `!=` (never `<>`).
   - Boolean logic is `AND`, `OR`, `NOT` (never `&&`, `||`, `!`).
   - No `%` (use `mod(x, y)`), no `^` or `**` (use `pow(x, y)`), no `+=` / `-=` / `++` (use `x = x + 1`).
   - No `cos()`, `tan()`, `atan()`, `sqrt()`, `exp()`, `round()`, `clamp()`, `pi`, `DIM`, `GOTO`, `GOSUB`, `SUB`, or user-defined functions.
     - Workarounds: `cos(x)` → `sin(x + 1.5707963)`, `sqrt(x)` → `pow(x, 0.5)`, `round(x)` → `floor(x + 0.5)`, `clamp(x, lo, hi)` → `min(hi, max(lo, x))`, `2*pi` → `6.2831853`.
7. **Block placement and non-empty blocks:**
   - Unwrapped top-level statements (an implicit `ALSO` block) are ONLY allowed **at the very top of the file**, before any `ALSO` or `WHEN` block. Once an `ALSO` or `WHEN` block appears, all subsequent code must be inside `ALSO` or `WHEN` blocks.
   - Every `ALSO` and `WHEN` block MUST contain at least one statement.
8. **All variables are global across all blocks — including `FOR` loop counters.**
   - If two `ALSO`/`WHEN` blocks can run concurrently, they MUST use **different `FOR` loop variable names** (e.g., `i1` vs `i2`, or `ch` vs `idx`).
9. **String limitations (`$` suffix):**
   - No string concatenation (`+`), no string comparisons (`a$ == b$`), and strings cannot be used in `IF`/`WHEN` conditions.
   - Strings can only be assigned (`s$ = "hi"`, `s$[0] = { "a", "b" }`) and passed to `print(OUTn, ...)` or `debug(...)`.
10. **Port and bulk-array restrictions:**
    - Bulk initializer `{ ... }` works ONLY on user arrays (`arr[0] = { 1, 2, 3 }`, `s$[0] = { "a", "b" }`), NOT on `OUT1[1] = { ... }`.
    - `channels(INx)` and `trigger(INx)` accept ONLY bare `IN1`–`IN9` (not `OUTx`, not `IN1[2]`).
    - `set_channels(OUTx, n)` and `print(OUTx, ...)` accept ONLY bare `OUT1`–`OUT6`.
    - `connected(port)` accepts `IN1`–`IN9` or `OUT1`–`OUT6`.
    - `debug(...)` accepts ONLY user variable/array identifiers, NOT `INn`/`OUTn` or expressions.
    - Never assign to `IN1`–`IN9`.

---

## Language Reference

### Lexical Basics
- **Case-insensitive:** `OUT1`, `out1`, `WAIT`, `wait`, `C#4`, `c#4` are identical.
- **Whitespace & newlines:** Newlines and indentation do not matter, except comments (`' ...`) end at the newline.
- **Identifiers:** `[a-zA-Z][a-zA-Z_0-9]*` (cannot start with `_` or a digit; note literals shadow `[a-g][#b]?(-1|[0-9]|10)`).
- **Numbers:** All numeric values are 32-bit floats (`([0-9]*[.])?[0-9]+`). Uninitialized variables default to `0.0`. Division by zero returns `0.0`.
- **Pitch literals:** Scientific pitch notation `a`–`g`, optional `#` or `b`, octave `-1` through `10` (e.g., `c4` = `0.0`, `c3` = `-1.0`, `c5` = `1.0`, `eb4` = `0.25`, `f#3` = `-0.5`).

### Ports & Polyphony
- **Inputs:** `IN1`–`IN9` (1-indexed polyphonic: `IN1` == `IN1[1]`, up to `IN1[16]`).
- **Outputs:** `OUT1`–`OUT6` (1-indexed polyphonic: `OUT1` == `OUT1[1]`, up to `OUT1[16]`). Clamped to `[-10, 10]` unless unclamped in the module menu.
- `channels(INx)` returns the active channel count on `INx` (0 if disconnected).
- `set_channels(OUTx, count)` sets the polyphonic channel count of `OUTx` (otherwise `OUTx` keeps the highest channel index ever written).

### Arrays
- 1D, **0-indexed**, auto-sized (no `DIM`).
- Indices are automatically `floor()`ed. Reading `< 0` or unset indices returns `0.0`; writing `< 0` is ignored.
- Bulk initialization writes consecutive elements starting at the given index (expressions allowed):
  ```
  notes[0] = { c3, g3, c4, e4 }
  vals[1] = { -5, sin(IN1), 2.2 }
  ```

### Operators (Lowest to Highest Precedence)
1. Ternary (right-associative): `cond ? true_val : false_val`
2. `OR` (0 is false; any non-zero is true)
3. `AND`
4. Comparisons: `<`, `<=`, `>`, `>=`, `==`, `!=` (`==`/`!=` use slightly fuzzy float equality; use `a <= b AND a >= b` for exact equality)
5. `+`, `-`
6. `*`, `/` (divide by 0 yields `0.0`)
7. Unary: `-<number_literal>`, `NOT expr`

### Built-in Functions (Complete List)
| Function | Description |
| --- | --- |
| `abs(x)` | Absolute value |
| `ceiling(x)` | Smallest integer >= `x` |
| `floor(x)` | Largest integer <= `x` |
| `sign(x)` | `-1`, `0`, or `1` |
| `sin(x)` | Sine of `x` in radians |
| `log2(x)`, `loge(x)`, `log10(x)` | Logarithms (return `0` for `x <= 0`) |
| `max(x, y)`, `min(x, y)` | Larger / smaller of `x` and `y` |
| `mod(x, y)` | Remainder of `x / y` (negative only if `x < 0`) |
| `pow(x, y)` | `x` raised to the power `y` |
| `random(lo, hi)` | Uniform random float in `[lo, hi)` |
| `normal(mean, std_dev)` | Gaussian random float |
| `sample_rate()` | Current VCV Rack sample rate in Hz (e.g., `48000`) |
| `start()` | `1` only on the sample immediately after the program compiles; `0` otherwise |
| `time()` | Seconds since the module started running |
| `time_millis()` | Milliseconds since the module started running |
| `trigger(INx)` | `1` only on the sample when `INx` receives a rising trigger |
| `channels(INx)` | Polyphonic channel count of `INx` |
| `connected(port)` | `1` if `INx` or `OUTx` has a cable connected, `0` otherwise |
| `set_channels(OUTx, n)` | Statement: sets output channel count of `OUTx` |
| `print(OUTx, arg1, ...)` | Statement: sends Tipsy text message to `OUTx` (for TTY/Memory); args may be strings, string vars/arrays, numbers/expressions, or `debug(...)` |
| `debug(var)` / `debug(var$)` | Text helper for `print()`: formats `"var = <value>"` |
| `debug(arr[], start, end)` / `debug(arr$[], start, end)` | Text helper for `print()`: formats array slice |

### Statements & Control Flow
- **Assignment:** `x = expr`, `OUT1 = expr`, `OUT1[ch] = expr`, `arr[i] = expr`, `arr[i] = { e1, e2 }`, `s$ = "text"`, `s$[i] = { "a", "b" }`
- **Conditionals:** `IF cond THEN ... [ELSEIF cond2 THEN ...] [ELSE ...] END IF`
- **WHILE loop:** `WHILE cond ... END WHILE` (supports `CONTINUE WHILE`, `EXIT WHILE`).
- **FOR loop:** `FOR var = start TO end [STEP s] ... NEXT` (or `NEXTHIGHCPU`; supports `CONTINUE FOR`, `EXIT FOR`). `TO` and `STEP` are evaluated **once** on entry.
- **WAIT:** `WAIT ms` pauses the current block for `ms` milliseconds while holding output voltages. `WAIT 0` yields for 1 sample. **Note:** `WAIT expr` dynamically re-evaluates `expr` while waiting; assign to a temp variable first (`d = IN2 * 100` then `WAIT d`) if you want a fixed wait duration.
- **Flow control:** `CONTINUE ALL` (jumps to top of current block), `EXIT ALL` (halts execution in trigger-based STYLE modes), `CLEAR ALL` (resets all variables to `0` and empties all arrays), `RESET` (immediately aborts this sample and restarts all blocks on the next sample; preserves variables and does NOT re-trigger `start()`).

---

## Execution Model, Timing & CPU Performance

- VCV Rack executes BASICally once **per audio sample** (e.g., 48,000 times/sec).
- **Hidden `WAIT 0` statements** are automatically inserted:
  1. At the bottom of every `ALSO` / top-level block.
  2. Just before every `END WHILE`.
  3. Just before every `NEXT` (so a normal `FOR ... NEXT` loop runs **1 iteration per sample**).
- **`NEXTHIGHCPU`:** Ending a `FOR` loop with `NEXTHIGHCPU` removes the hidden `WAIT 0`, running the entire loop in a **single sample**.
  - Use `NEXTHIGHCPU` for small per-sample loops (e.g., 1–16 polyphonic channels or small audio/CV lookup tables).
  - Use `NEXT` for startup initialization, long arrays, or loops that already contain a `WAIT`.
- **Multitasking order (each sample):**
  1. All `WHEN` blocks are checked top-to-bottom. If not running and its condition is true, it starts; if running, it executes one sample's worth.
  2. All `ALSO` blocks (including any unwrapped top-level block) run top-to-bottom for one sample's worth.
- **CPU tip:** For slow CV/parameter recalculations that don't need audio-rate updates, put `WAIT 1` (1ms) inside the `ALSO` block.
- **STYLE knob modes:**
  - *Always run* (default): runs continuously; restarts from top on code edit.
  - *Start on trigger, loop*: waits for `RUN` trigger/button, then loops continuously (until `EXIT ALL`).
  - *Start on trigger, don't loop*: runs once per `RUN` trigger/button (ideal for Sample & Hold).
  - *Run when gate is open*: runs while `RUN` gate/button is high; pauses and resumes in place when low.

---

## Idiomatic Examples

### 1. Multi-Reset Sequencer (`WHEN`, `start()`, `trigger()`, arrays, pitch literals)
```
' Trigger to IN9 reinitializes the sequencer.
' Trigger to IN1 resets to step 0; IN2 resets to step 5; IN3 jumps to random step.
' Trigger to IN4 advances to next step.
' OUT1 is the 1V/oct pitch output.

WHEN start() OR trigger(IN9)
  CLEAR ALL
  notes[0] = { c3, d#3, g3, a#3, d4, a3, g3, e3 }
  length = 8
  curr = 0
  OUT1 = notes[curr]
END WHEN

WHEN trigger(IN1)
  curr = 0
  OUT1 = notes[curr]
END WHEN

WHEN trigger(IN2)
  curr = 5
  OUT1 = notes[curr]
END WHEN

WHEN trigger(IN3)
  curr = floor(random(0, length))
  OUT1 = notes[curr]
END WHEN

WHEN trigger(IN4)
  curr = mod(curr + 1, length)
  OUT1 = notes[curr]
END WHEN
```

### 2. Click vs. Long Press Detector (`time_millis()`, `ELSEIF`, trigger generation)
```
' IN1: Gate input.
' OUT1: Trigger on short click release.
' OUT2: Trigger once held for long_ms.

WHEN start()
  long_ms = 1000
  state = 0  ' 0 = unpressed, 1 = pressed, 2 = long press sent
  OUT1 = 0
  OUT2 = 0
END WHEN

ALSO
  IF IN1 > 2 THEN
    IF state == 0 THEN
      state = 1
      press_start = time_millis()
    ELSEIF state == 1 AND time_millis() - press_start > long_ms THEN
      OUT2 = 10
      WAIT 1
      OUT2 = 0
      state = 2
    END IF
  ELSE
    IF state == 1 THEN
      OUT1 = 10
      WAIT 1
      OUT1 = 0
    END IF
    state = 0
  END IF
END ALSO
```

### 3. Variable-Slope AR Envelope (`ALSO`, `WHILE`, `WAIT 1` CPU saving, `print`/`debug`)
```
' IN1 (0-10V): Cycle length (1ms to 20min).
' IN2 (0-10V): Rise/fall ratio (0V = instant rise, 5V = symmetric, 10V = instant fall).
' IN3: Gate (>1V loops) or trigger (single cycle).
' OUT1: 0-10V linear envelope.
' OUT6: Optional Tipsy debug output (connect to TTY).

WHEN start()
  min_len_ms = 1
  max_len_ms = 1000 * 60 * 20
END WHEN

ALSO
  WAIT 1  ' Recompute parameters once per ms to save CPU.
  ms = pow(IN1 / 10, 3) * (max_len_ms - min_len_ms) + min_len_ms
  rise_ratio = IN2 / 10
  ticks_per_rise = max(1, rise_ratio * ms * sample_rate() / 1000)
  volt_per_rise = 10 / ticks_per_rise
  ticks_per_fall = max(1, (1 - rise_ratio) * ms * sample_rate() / 1000)
  volt_per_fall = -10 / ticks_per_fall
END ALSO

ALSO
  IF IN3 >= 1 THEN
    WHILE OUT1 < 10
      OUT1 = OUT1 + volt_per_rise
    END WHILE
    OUT1 = 10
    WHILE OUT1 > 0
      OUT1 = OUT1 + volt_per_fall
    END WHILE
    OUT1 = 0
  END IF
END ALSO

ALSO
  print(OUT6, debug(ms))
  WAIT 1000
END ALSO
```

### 4. Audio-Rate Additive Oscillator (`sample_rate()`, `pow()`, `mod()`, `sin()`)
```
' IN1: 1V/oct pitch input.
' IN9: Trigger resets harmonic drift.
' OUT1: Audio output (±5V).

IF prev_voct != IN1 THEN
  per_tick = 261.63 * pow(2, IN1)
  prev_voct = IN1
END IF
tick = mod(tick + per_tick, sample_rate())
rad = tick * 6.2831853 / sample_rate()
sig = sin(rad) +
      (sin((harm[1] + drift[1]) * rad) / (harm[1] + drift[1])) +
      (sin((harm[2] + drift[2]) * rad) / (harm[2] + drift[2])) +
      (sin((harm[3] + drift[3]) * rad) / (harm[3] + drift[3]))
OUT1 = sig * 5

WHEN start() OR trigger(IN9)
  harm[0] = { 1, 3, 5, 7 }
  drift[0] = { 0, 0, 0, 0 }
  drift_thresh = 0.90
END WHEN

WHEN random(0, 1) > drift_thresh
  FOR idx = 1 TO 3
    drift[idx] = min(2, max(-2, drift[idx] + random(-0.01, 0.01)))
  NEXT
END WHEN
```

### 5. Polyphonic Channel Processor (`channels()`, `set_channels()`, `NEXTHIGHCPU`)
```
' IN1: Polyphonic audio or CV input (up to 16 channels).
' IN2: Gain CV (0-10V, defaults to 5V / unity if disconnected).
' OUT1: Scaled polyphonic output.

ALSO
  ch_count = channels(IN1)
  IF ch_count != last_ch THEN
    set_channels(OUT1, ch_count)
    last_ch = ch_count
  END IF
  gain = connected(IN2) ? (IN2 / 5) : 1
  FOR ch = 1 TO ch_count
    OUT1[ch] = IN1[ch] * gain
  NEXTHIGHCPU
END ALSO
```

### 6. Circular Delay / Tape Buffer (`connected()`, linear interpolation)
```
' IN1: Audio input to record.
' IN2 (0-10V): Delay tap time (0 to 2 seconds).
' IN9: Trigger clears buffer.
' OUT1: Delayed audio output.

tick = mod(tick + 1, buf_size)
buf[tick] = IN1

IF connected(IN2) THEN
  pos = mod(tick + buf_size - (IN2 / 10) * buf_size, buf_size)
  frac = mod(pos, 1)
  OUT1 = buf[pos] * (1 - frac) + buf[pos + 1] * frac
ELSE
  OUT1 = 0
END IF

WHEN start() OR trigger(IN9)
  IF trigger(IN9) THEN
    CLEAR ALL
  END IF
  buf_size = 2 * sample_rate()
END WHEN
```

---

## Pre-Output Self-Check
Before outputting BASICally code, silently verify every item:
- [ ] Every comment starts with `' ` (single quote + space) — no bare `'`.
- [ ] No unary minus on variables or expressions (`-1 * x` or `0 - x`, never `-x` or `-(...)`).
- [ ] No variable name matches a pitch literal (`[a-g][#b]?(-1|[0-9]|10)`, e.g. `a1`, `b2`, `c0`, `d4`, `eb3`).
- [ ] No `NEXT var`, `END FOR`, `ENDIF`, `ENDWHILE`, `ELSE IF`, `<>`, `&&`, `||`, `!`, `%`, `^`, `+=`, `cos()`, `sqrt()`, or scientific notation (`1e-5`).
- [ ] Unwrapped top-level statements (if any) appear ONLY before the first `ALSO`/`WHEN` block; every `ALSO`/`WHEN` block is non-empty.
- [ ] Distinct `FOR` loop variables are used across concurrent `ALSO`/`WHEN` blocks.
- [ ] Per-sample polyphonic/audio `FOR` loops use `NEXTHIGHCPU` instead of `NEXT`.
