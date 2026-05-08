# round12 patch log

## Model Identification Script

File:

- `model/0423MPC/identify_staticmap_residual_model.py`

Changes:

- Added effective-data config:
  - `valid_time_start_s`
  - `valid_time_end_s`
  - `min_valid_ref_rpm`
- `load_csv_data()` now filters invalid startup/abnormal tail data.
- Output JSON now records the actual data window used for identification.
- If `matplotlib` is not installed, the script now skips PNG generation but still writes CSV/JSON/NPZ outputs.

## Offline MPC Simulation Script

File:

- `model/0423MPC/mpc_finite_set_control_kf_deadzone.py`

Changes:

- Added effective-data config.
- Added `control_period_s`, default `0.10`.
- Added `force_update_on_ref_change`, default `True`.
- Simulation now holds PWM between MPC update instants, matching ECU decimated execution.
- Output CSV now includes `mpc_update`.
- Summary JSON records control period and decimation steps.
- If `matplotlib` is not installed, the script now skips PNG generation but still writes CSV/JSON outputs.

## ECU Control File

File:

- `ECU/ECU_f407_ai/MDK-ARM/run.c`

Changes:

- Replaced fixed `MPC0423_DECIMATE_TICKS` with:
  - `MPC0423_DECIMATE_TICKS_DEFAULT`
  - `MPC0423_DECIMATE_TICKS_MIN`
  - `MPC0423_DECIMATE_TICKS_MAX`
- Added runtime watch variable:
  - `g_mpc0423_decimate_ticks`
- Added debug mirrors:
  - `g_mpc0423_decimate_ticks_dbg`
  - `g_mpc0423_ref_edge_dbg`
- Added internal reference edge state:
  - `g_mpc0423_last_ref_cmd`
- `MPC_0423` now runs immediately on reference change, even in 100 ms mode.

## Encoding Note

`run.c` is not UTF-8. It was edited with local default encoding and ASCII-only replacement to avoid converting existing Chinese comments.
