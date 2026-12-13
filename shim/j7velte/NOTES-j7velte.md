# shim/j7velte

J7 NXT / J7 Neo (SM-J701F, `j7velte`, Exynos 7870) adaptation of `shim/on7xelte`.

## Shared with on7xelte (same SoC, verified against the j7velte device tree)
| Block | Address |
|---|---|
| DECON | `0x14830000` |
| DSIM | `0x14800000` |
| SYSMMU_DISP | `0x14860000` |
| DISP_CMU | `0x148D0000` |
| MIF_CMU | `0x10460000` |
| DISP_POWER | `0x10484020` |
| bootloader FB | `0x67000000` (from `s3cfb.bootloaderfb`) |

## Changed for j7velte
| Item | on7xelte | j7velte |
|---|---|---|
| panel | 1080x1920, stride 4320 | **720x1280, stride 2880** |
| RAM window | `0x80000000..0xa0000000` | **`0x90000000..0xae000000`** |
| depth of carve-outs | — | crypto 8 MiB @ `0x80000000`, video_* to `0x89400000`, modem_if @ `0xb0000000`, MFC @ `0xae600000` |

## Not yet verified
- `LOG_BASE 0x469ff000` is inherited from on7xelte. j7velte's `bootargs` say
  `ess_setup=0x46000000` and `sec_debug.base=0x100000@0x46e8e000`, so the real
  Samsung log page may differ. Worst case: no `/proc/last_kmsg`, display console
  still works.
- Panel power/DSI timing: the shim keeps S-Boot's scanout
  (`ON7_KEEP_SBOOT_SCANOUT=1`), so the panel is expected to stay in the mode the
  bootloader set. If the panel never lights, that assumption is the first suspect.
- Touch (`melfas,mms_ts` @ i2c 0x13840000, irq via pinctrl) and keypad
  (`coreriver,tc300-keypad` @ 0x13850000) need their own HID glue; not in this shim.
