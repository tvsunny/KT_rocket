# round12 rollback

## Rollback Time

- 2026-04-27, after user clarification.

## Reason

The model-side and ECU-side edits in round12 were based on a misunderstanding of the requested optimization direction.

## Restored From Backup

The following files were restored from `record/20260427/round12_trace_backup/backup`:

- `model/0423MPC/identify_staticmap_residual_model.py`
- `model/0423MPC/mpc_finite_set_control_kf_deadzone.py`
- `ECU/ECU_f407_ai/MDK-ARM/run.c`

## Generated Outputs

The round12-generated closed-loop simulation outputs were removed:

- `model/0423MPC/outputs_mpc_kf_deadzone/mpc_closed_loop_results.csv`
- `model/0423MPC/outputs_mpc_kf_deadzone/mpc_summary.json`

`outputs_identify/identified_model_info.json` was restored to its pre-round12 content from the earlier read record.

## Verification

Checked that the round12 source changes are no longer present:

- `g_mpc0423_decimate_ticks`
- `g_mpc0423_ref_edge_dbg`
- `g_mpc0423_last_ref_cmd`
- `MPC0423_DECIMATE_TICKS_DEFAULT`
- `valid_time_start_s`
- `control_period_s`
- `mpc_update_hist`

No matches were found in the restored source files.

## Note

The dedicated trace/backup directory is kept for accountability and recovery history.

`model/0423MPC/__pycache__` may remain because deletion of that generated cache directory was blocked by the current tool safety policy; it is not source code and is safe to ignore.
