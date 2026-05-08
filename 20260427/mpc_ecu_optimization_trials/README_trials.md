# MPC/ECU optimization trials - 20260427

Original folders were copied first. The original `record/20260427/model/0423MPC` and `record/20260427/ECU/ECU_f407_ai` were not edited.

## scheme_A_param_smooth
Purpose: conservative parameter smoothing, closest to original MPC behavior while matching ECU 5-tick hold in simulation.

MPC changes:
- Adds no-matplotlib fallback so numeric simulation can run without plotting dependency.
- Adds ECU-like `decimate_ticks = 5` hold behavior.
- Uses `rdu = 5`, `deadzone = 100 rpm`, `du = {-5,0,5}` per 100 ms MPC update.

ECU changes:
- `qy = 0.015`, `rdu = 5`, `deadzone = 100 rpm`.
- `du_min/max = -5/+5`, candidates `{-5,0,5}`.

Simulation:
- Overall MPC true RMSE: 736.8 rpm.
- 15000 tail: mean 15074.9, std 4.3, PWM std 0.0.
- 18000 tail: mean 18092.1, std 8.3, PWM std 0.0.
- 22000 tail: RMSE about 82.4 / 77.4 for the two valid 22000 segments.

ECU build verification:
- ARMCC compile of changed `run.c` and `mpc_ctrl_0423.c`: 0 errors.
- Full link with existing project objects: passed, hex generated.

## scheme_B_lowrpm_hysteresis
Purpose: strongest anti-surge option for 15000 rpm; suppresses low-rpm control direction reversal.

MPC changes:
- Adds no-matplotlib fallback.
- Adds ECU-like `decimate_ticks = 5` hold behavior.
- Uses `rdu = 8`, `deadzone = 100 rpm`, `du = {-4,0,4}`.
- Adds low-rpm reverse guard: when ref <= 16000 and abs(error) <= 220 rpm, block immediate reversal of the previous nonzero fuel direction.

ECU changes:
- Same parameter set as MPC.
- Adds `last_nonzero_du` in MPC state.
- Blocks reversal near 15000 rpm inside the guard band.

Simulation:
- Overall MPC true RMSE: 819.9 rpm.
- 15000 tail: mean 15070.8, std 19.3, PWM std 2.0, no direction flips.
- 18000 tail: mean 18065.6, std 13.7, PWM std 1.8.
- 22000 first segment is slower/more conservative: RMSE 146.3.

ECU build verification:
- ARMCC compile of changed `run.c` and `mpc_ctrl_0423.c`: 0 errors.
- Full link with existing project objects: passed, hex generated.

## scheme_C_feedforward_trim
Purpose: feedforward-anchor option. MPC can trim around the steady PWM implied by the target RPM, reducing large exploratory movement.

MPC changes:
- Adds no-matplotlib fallback.
- Adds ECU-like `decimate_ticks = 5` hold behavior.
- Uses `rdu = 6`, `deadzone = 90 rpm`, `du = {-5,0,5}`.
- Adds inverse steady-map feedforward and clamps MPC next PWM within +/-120 PWM around feedforward.

ECU changes:
- Same parameter set as MPC.
- Adds inverse steady map helper.
- Clamps selected MPC output within +/-120 PWM of reference-based feedforward.

Simulation:
- Overall MPC true RMSE: 743.4 rpm.
- 15000 tail: mean 15074.5, std 4.8, PWM std 0.0.
- 18000 tail: mean 18046.8, std 18.5, PWM std 2.1.
- 22000 tail: RMSE about 80.8 / 75.6 for the two valid 22000 segments.

ECU build verification:
- ARMCC compile of changed `run.c` and `mpc_ctrl_0423.c`: 0 errors.
- Full link with existing project objects: passed, hex generated.

## Suggested test order
1. scheme_A_param_smooth: lowest risk baseline, should behave closest to current MPC but smoother and ECU-timing-consistent.
2. scheme_C_feedforward_trim: if A still has unnecessary fuel movement, test feedforward anchoring.
3. scheme_B_lowrpm_hysteresis: if 15000 rpm still audibly surges, test this strongest anti-reversal guard, watching 22000 transient speed.

Primary on-bench metrics to log:
- RPM mean/std around 15000, 18000, 22000 steady portions.
- Pump-PWM std and min/max.
- Count of PWM direction changes near 15000.
- Subjective engine sound: whether the low-frequency 'breathing' is reduced.
