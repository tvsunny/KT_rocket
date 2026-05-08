# round12 strategy notes

## Observed Problems

1. The experiment CSV contains a later abnormal section. That section should be kept as a record but excluded from model fitting and controller scoring.
2. The two tests do not share the same effective control period. Treating both as 20 ms data will overestimate the 100 ms controller's responsiveness.
3. In the ECU, `MPC_0423` was called from a 20 ms task but only computed every five calls. That is a valid 100 ms mode, but a reference step could wait until the next decimated slot.

## Model-Side Optimization

- Add `valid_time_start_s`, `valid_time_end_s`, and `min_valid_ref_rpm`.
- Use only the effective control segment for identification and evaluation.
- Record the effective time span and reference range into JSON outputs.
- Add `control_period_s` to closed-loop MPC simulation.
- Add `mpc_update` output to result CSV so 20 ms and 100 ms simulations can be inspected directly.

Recommended use:

- For the 20 ms test, set `control_period_s = 0.02`.
- For the 100 ms test, set `control_period_s = 0.10`.
- Set `valid_time_end_s` to the end of the reliable front section before rerunning identification/evaluation.

## ECU-Side Optimization

- Keep the 20 ms base task unchanged.
- Make `MPC_0423` decimation adjustable with `g_mpc0423_decimate_ticks`.
- Clamp the decimation value to `1..10` to avoid invalid watch edits.
- Keep default at `5`, preserving the current 100 ms behavior.
- Force one MPC update when `Expected_RPM` changes so a step command is not delayed by the decimation counter.

Watch variables:

- `g_mpc0423_decimate_ticks`
- `g_mpc0423_decimate_ticks_dbg`
- `g_mpc0423_ref_edge_dbg`
- `g_mpc0423_run_pulse_dbg`
- `g_mpc0423_decim_counter_dbg`
- `g_mpc0423_hold_pwm_dbg`

