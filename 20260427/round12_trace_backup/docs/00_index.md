# 20260427 round12 index

## Goal

This round addresses the issues exposed by the current test data:

- The latter abnormal part of the experiment record must not be used for model identification or control-effect evaluation.
- One test used a 20 ms control period, while another used an effective 100 ms MPC update period.
- ECU-side 100 ms holding can delay response at reference steps.

## Backup Area

Dedicated backup and trace folder:

- `record/20260427/round12_trace_backup/backup`
- `record/20260427/round12_trace_backup/docs`

Backed up before editing:

- `identify_staticmap_residual_model.py`
- `mpc_finite_set_control_kf_deadzone.py`
- `run.c`
- `mpc_ctrl_0423.c`
- `mpc_ctrl_0423.h`

## Changed Files

- `record/20260427/model/0423MPC/identify_staticmap_residual_model.py`
- `record/20260427/model/0423MPC/mpc_finite_set_control_kf_deadzone.py`
- `record/20260427/ECU/ECU_f407_ai/MDK-ARM/run.c`

## Current Result

- Model scripts now support effective control-window filtering.
- Offline MPC simulation now has an explicit control period, defaulting to 0.10 s to match the current ECU 100 ms MPC update behavior.
- ECU `MPC_0423` update period is now adjustable by `g_mpc0423_decimate_ticks`:
  - `1` means 20 ms.
  - `5` means 100 ms.
- ECU now forces an MPC update when `Expected_RPM` changes, reducing reference-step waiting time under the 100 ms setting.

