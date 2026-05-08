# Round 03 Patch Log

## 本轮目标

- 只修复 `uvprojx` 中 `PID.c` 与 `max6675.c` 的本地挂接路径

## 修改前

- `max6675.c`
  - 旧路径：`..\..\..\ECU各个版本（早期）\ECU_temp_1120（25）\ECU_temp_1122\MDK-ARM\max6675.c`
- `PID.c`
  - 旧路径：`..\..\..\ECU各个版本（早期）\ECU_temp_1120（25）\ECU_temp_1122\MDK-ARM\PID.c`

## 修改策略

- 直接替换 `FilePath`
- 不移除旧条目，不重建 group
- 保持这两个文件仍挂在原来的用户代码 group 下

## 修改后

- `max6675.c`
  - 新路径：`.\max6675.c`
- `PID.c`
  - 新路径：`.\PID.c`

## 对业务源码和默认行为的影响

- 无
- 本轮只改工程文件路径
