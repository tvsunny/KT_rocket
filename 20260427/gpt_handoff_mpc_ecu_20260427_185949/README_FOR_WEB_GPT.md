# MPC/ECU Handoff Package

This package is for continuing the miniature turbojet wide-speed MPC/ECU optimization work.

## Goal

The practical problem is low-speed oscillation around 15000 rpm: fuel pump PWM can rise and fall repeatedly, making RPM move in a wave-like way and making the engine sound like it is breathing/surging. The current task is to compare multiple MPC/ECU optimization schemes on the bench.

## What Was Learned

The original MPC training data is `01_original_mpc/engine_data.csv`.

The original model identification does not train a direct controller. It trains an engine prediction model:

1. Extract steady-state `Pump-PWM -> RPM` map from target-speed segments.
2. Train residual dynamics: `e(k) = RPM(k) - RPM_static(PWM(k))`.
3. MPC searches finite fuel increments using that prediction model.

Selected identified model:

- `na = 2`
- `nb = 1`
- One-step test RMSE about `7.9 rpm`
- Free-run test RMSE about `74.6 rpm`

Important steady map points:

- 15000 rpm segment: PWM about `853`, actual steady RPM about `14869`
- 18000 rpm segment: PWM about `1084`, actual steady RPM about `17717`
- 22000 rpm segment: PWM about `1434`, actual steady RPM about `21967`

## Experiment Data Parsing Note

The two bench CSV files in `03_experiment_data` have a header/data alignment issue: every data row has a trailing comma, so direct CSV reading shifts columns.

When parsed correctly:

- Real time is in the CSV index / first raw value.
- Real RPM is under the displayed `time(s)` column.
- Real Pump-PWM is under displayed `Motor-PWM`.
- Real Expectedrpm is under displayed `Value2`.

The useful bench regions were treated as:

- 15000 rpm
- 18000 rpm
- 22000 rpm

Later abnormal/short sections were not treated as steady valid segments.

## Optimization Schemes

The three proposed schemes are in `04_optimization_trials`.

### scheme_A_param_smooth

Lowest-risk baseline. It keeps behavior close to the current MPC but makes the simulation match ECU 5-tick hold behavior.

Main settings:

- `rdu = 5`
- deadzone `100 rpm`
- MPC update every 5 ticks
- candidates per MPC update: `{-5, 0, 5}`

Simulation:

- Overall MPC true RMSE: `736.8 rpm`
- 15000 tail: mean `15074.9`, std `4.3`, PWM std `0.0`
- 18000 tail: mean `18092.1`, std `8.3`, PWM std `0.0`

ECU verification:

- Changed files compiled with ARMCC: 0 errors
- Full link passed
- Hex generated

### scheme_B_lowrpm_hysteresis

Strongest anti-surge scheme for 15000 rpm. It blocks immediate fuel-direction reversal near low-speed target.

Main settings:

- `rdu = 8`
- deadzone `100 rpm`
- candidates per MPC update: `{-4, 0, 4}`
- if `ref <= 16000` and `abs(error) <= 220 rpm`, block reversal against previous nonzero `du`

Simulation:

- Overall MPC true RMSE: `819.9 rpm`
- 15000 tail: mean `15070.8`, std `19.3`, PWM std `2.0`, no direction flips
- 22000 first segment is slower/more conservative

ECU verification:

- Changed files compiled with ARMCC: 0 errors
- Full link passed
- Hex generated

### scheme_C_feedforward_trim

Feedforward-anchor scheme. It finds a reference-based steady PWM, then lets MPC trim only near that value.

Main settings:

- `rdu = 6`
- deadzone `90 rpm`
- candidates per MPC update: `{-5, 0, 5}`
- selected MPC PWM is clamped within `+/-120 PWM` around inverse steady map feedforward

Simulation:

- Overall MPC true RMSE: `743.4 rpm`
- 15000 tail: mean `15074.5`, std `4.8`, PWM std `0.0`
- 18000 tail: mean `18046.8`, std `18.5`, PWM std `2.1`

ECU verification:

- Changed files compiled with ARMCC: 0 errors
- Full link passed
- Hex generated

## Suggested Bench Test Order

1. Test `scheme_A_param_smooth` first. It is closest to the current controller and lowest risk.
2. Test `scheme_C_feedforward_trim` next if A still has unnecessary fuel movement.
3. Test `scheme_B_lowrpm_hysteresis` if the 15000 rpm audible wave/surge remains. Watch whether 22000 rpm transition becomes too slow.

## What To Measure On Bench

For each scheme, log at least:

- RPM mean/std at 15000, 18000, 22000
- Pump-PWM mean/std/min/max
- Number of Pump-PWM direction reversals near 15000
- Subjective sound: whether the low-frequency breathing is reduced
- Whether 22000 transition response becomes too slow

## File Map

- `01_original_mpc`: original MPC training data, identification script, original MPC simulation script, identification outputs.
- `02_original_ecu_key_files`: original ECU files that matter for MPC behavior.
- `03_experiment_data`: two bench CSVs.
- `04_optimization_trials/README_trials.md`: detailed scheme notes from the local Codex session.
- `04_optimization_trials/<scheme>/mpc`: optimized simulation script and simulation outputs.
- `04_optimization_trials/<scheme>/ecu_key_files`: changed ECU files and generated `ECU_f407.hex`.

## Important Caution

The original full Keil GUI command line did not reliably write logs under this Chinese workspace path. Verification was done by directly compiling changed files with ARMCC and then linking with the existing project object set. This produced valid AXF/HEX outputs for all three schemes.
