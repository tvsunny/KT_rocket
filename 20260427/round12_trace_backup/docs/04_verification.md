# round12 verification

## Python Syntax Check

Command:

```powershell
C:\Users\95626\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe -m py_compile `
  .\record\20260427\model\0423MPC\identify_staticmap_residual_model.py `
  .\record\20260427\model\0423MPC\mpc_finite_set_control_kf_deadzone.py
```

Result:

- Passed.

## Model Script Run

Executed:

```powershell
python identify_staticmap_residual_model.py
python mpc_finite_set_control_kf_deadzone.py
```

Result:

- Both scripts completed.
- `matplotlib` is not installed in the bundled Python environment, so PNG generation was skipped by the new fallback path.
- CSV/JSON/NPZ outputs were generated.

Identification output:

- Effective data window: `0.000 ~ 361.300 s`
- Selected model: `na = 2`, `nb = 1`
- One-step RMSE: `7.9132 rpm`
- Free-run RMSE: `74.6436 rpm`

Closed-loop simulation output with `control_period_s = 0.10`:

- Control decimation steps: `5`
- MPC true-vs-reference RMSE: `2788.460 rpm`
- MPC filtered-vs-reference RMSE: `2798.466 rpm`
- PID measured-vs-reference RMSE: `913.509 rpm`

Interpretation:

- This default 100 ms simulation is intentionally aligned with the current ECU decimated mode.
- The result confirms that the 100 ms finite-step setup is much more conservative/slower than the measured PID trace under the current parameters, so 20 ms and 100 ms tests must not be mixed in evaluation.

## ECU Static Check

Checked:

- Old fixed `MPC0423_DECIMATE_TICKS` use was removed.
- New adjustable `g_mpc0423_decimate_ticks` is present.
- New reference-edge path is present.
- `run.c` contains no NUL bytes after local-encoding rewrite.

## Keil Build Attempt

Attempted command:

```powershell
C:\Keil_v5\UV4\UV4.exe -b .\ECU_f407.uvprojx -j0
```

Result:

- Tool returned exit code 0 in this environment.
- No fresh build log was emitted under the record workspace during this attempt.
- Existing copied build log is older and therefore was not used as proof for this round.

Conclusion:

- Python changes are syntax-checked.
- ECU changes are statically checked.
- A real Keil rebuild should still be run from the local Keil project window before flashing.
